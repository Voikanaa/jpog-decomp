// The movie player on a CRI library that only writes its calls down. Expected values are worked out by hand.

#include "game/ACRIMoviePlayer.h"
#include "game/CriLibrary.h"
#include "game/GuiSystem.h"
#include "render/FakeRenderer.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TSpriteShader.h"

#include <doctest/doctest.h>
#include <sstream>
#include <string>
#include <vector>

using Toshi::ACRIMoviePlayer;
using Toshi::TRenderInterface;

namespace
{

class Library : public jpog::CriLibrary
{
public:
	void AddDirectory(const char* path) override { calls += "add " + std::string(path) + ";"; }
	int OpenDirectory(const char*) override { return 7; }
	void UseDirectory(int directory) override { calls += "use " + std::to_string(directory) + ";"; }
	void* OpenSound() override
	{
		++sounds;
		return this;
	}
	void CloseSound(void*) override { --sounds; }
	void SetSound(void* device) override { calls += device != nullptr ? "sound;" : "silence;"; }
	void Start(const Settings& settings) override { rate = settings.fRate; }
	void CloseDirectory(int directory) override { calls += "close " + std::to_string(directory) + ";"; }
	void Work() override
	{
		calls += "work;";
		if (status == STATUS_PREPARING)
			status = STATUS_PLAYING;
	}
	int GetWorkSize(const MovieSettings& settings) override { return settings.iWidth; }
	void* CreateMovie(const MovieSettings& settings) override
	{
		workSize = settings.iWorkSize;
		return &status;
	}
	void DestroyMovie(void*) override { calls += "destroy;"; }
	void StartFile(void*, const char* path) override { Begin("file ", path); }
	void StartLoop(void*, const char* path) override { Begin("loop ", path); }
	void EndLoop(void*) override { calls += "end loop;"; }
	void Stop(void*) override { calls += "stop;"; }
	Status GetStatus(void*) override { return status; }
	void GetFrame(void*, Frame& frame) override
	{
		frame = {};
		frame.pPixels = hasFrame ? &status : nullptr;
		frame.iWidth = 640;
		frame.iHeight = 448;
	}
	void SetOutput(void*, int, int height) override { calls += "output " + std::to_string(height) + ";"; }
	void ConvertFrame(void*, const Frame&, void*) override { calls += "convert;"; }
	void ReleaseFrame(void*) override { calls += "release;"; }

	void Begin(const char* kind, const char* path)
	{
		calls += std::string(kind) + path + ";";
		status = STATUS_PREPARING;
	}
	std::string Take()
	{
		std::string result;
		std::swap(result, calls);
		return result;
	}

	std::string calls;
	Status status = STATUS_STOPPED;
	float rate = 0.0f;
	int sounds = 0;
	int workSize = 0;
	bool hasFrame = true;
};

// What the game has. It keeps the memory that the player loses (quirk `cri-no-movie`).
class NoLibrary : public jpog::CriLibrary
{
public:
	~NoLibrary() override { tfree(lost); }
	void* CreateMovie(const MovieSettings& settings) override
	{
		lost = settings.pWork;
		return CriLibrary::CreateMovie(settings);
	}

	void* lost = nullptr;
};

// Writes down the rectangles that are drawn.
class CriShader : public jpog::test::FakeSpriteShader
{
public:
	void SetMaterial(Toshi::TSpriteMaterial*) override {}
	void SetColour(const Toshi::TGUIColour&) override {}
	void RenderTexturedRectangle(float x0, float y0, float, float, float z, float u0, float v0, float u1,
	                             float v1) override
	{
		std::ostringstream line;
		line << x0 << " " << y0 << " " << z << " " << u0 << " " << v0 << " " << u1 << " " << v1;
		s_aDrawn.push_back(line.str());
	}
	static inline std::vector<std::string> s_aDrawn;
};

class CriRenderer : public jpog::test::FakeRenderer
{
public:
	CriRenderer()
	{
		IncRefCount(nullptr); // so that nothing deletes it
		REQUIRE(CreateSystemResources());
		static jpog::test::FakeClass<CriShader> s_oClass("TCriShader", Toshi::TShader::m_sClass);
		CreateResource(&s_oClass, "SHSPRITE", GetSystemResource(SYSRESOURCE_SHADERS));
	}
};

struct Fixture
{
	Fixture()
	{
		CriShader::s_aDrawn.clear();
		jpog::g_pCriLibrary = &library;
		jpog::test::g_oStates.renderer = &renderer;
		gui.m_pAccess->CreateTextures(renderer);
	}
	~Fixture() { jpog::g_pCriLibrary = &jpog::g_oNoCriLibrary; }
	void Start(bool isLooping = false, bool isLocalised = false)
	{
		char name[] = "Intro";
		char sound[] = "Voice";
		CHECK_FALSE(player.StartMovie(name, isLooping, sound, isLocalised));
		if (player.GetTexture() != nullptr)
			static_cast<jpog::test::FakeTexture*>(player.GetTexture())->m_aPixels.resize(4); // so that it can be locked
	}

	Library library;
	CriRenderer renderer;
	jpog::test::GuiSystem gui;
	ACRIMoviePlayer player;
};

} // namespace

TEST_SUITE("ACRIMoviePlayer")
{
	TEST_CASE_FIXTURE(Fixture, "plays a movie to its end")
	{
		CHECK_FALSE(player.IsMoviePlaying());
		CHECK_FALSE(player.Update(0.0f));
		CHECK_FALSE(player.Render());
		Start();
		CHECK(library.Take() ==
		      "add Data\\Movies\\;add \\Data\\Movies\\;use 7;sound;file Data\\Movies\\Intro.sfd;work;");
		CHECK(library.rate == 60.0f);
		CHECK(library.workSize == 640);
		CHECK(library.sounds == 1);
		CHECK(player.IsMoviePlaying());
		CHECK_FALSE(player.FrameReady());

		CHECK(player.Update(0.0f));
		CHECK(library.Take() == "work;output 448;convert;release;");
		CHECK(player.FrameReady());
		CHECK(player.Render());
		REQUIRE(CriShader::s_aDrawn.size() == 1);
		CHECK(CriShader::s_aDrawn[0] == "-0 -0 -10 0 0 0.625 0.875");
		Toshi::TVector2 topLeft;
		Toshi::TVector2 bottomRight;
		player.GetTextureUVs(topLeft, bottomRight);
		CHECK(topLeft.x == 0.0f);
		CHECK(bottomRight.x == 0.625f);
		CHECK(bottomRight.y == 0.875f);

		library.hasFrame = false;
		library.status = Library::STATUS_ENDED;
		CHECK_FALSE(player.Update(0.0f));
		CHECK_FALSE(player.IsMoviePlaying());
		CHECK(player.Render()); // the last frame stays

		library.Take();
		player.ShutdownMoviePlayer();
		player.ShutdownMoviePlayer();
		CHECK(library.Take() == "destroy;close 7;");
		CHECK(library.sounds == 0);
		CHECK(player.GetTexture() == nullptr);
	}

	TEST_CASE_FIXTURE(Fixture, "loops, without the extension from the second time on")
	{
		player.SetDoAudio(false);
		Start(true);
		const std::string calls = library.Take();
		CHECK(calls.find("silence;sound;") != std::string::npos); // it uses the sound all the same
		CHECK(calls.find("loop Data\\Movies\\Intro.sfd;") != std::string::npos);
		library.hasFrame = false;
		library.status = Library::STATUS_ENDED;
		CHECK_FALSE(player.Update(0.0f));
		CHECK(library.Take() == "work;loop Data\\Movies\\Intro;");
		CHECK(player.IsMoviePlaying());
		player.StopMovie();
		player.StopMovie();
		CHECK(library.Take() == "end loop;stop;");
		player.ShutdownMoviePlayer();
	}

	TEST_CASE_FIXTURE(Fixture, "the paths")
	{
		Start(false, true);
		CHECK(library.Take().find("file Data\\Movies\\Intro.sfd;") != std::string::npos);
		char path[0x110];
		player.SetLocaleInfoAIX(path);
		CHECK(std::string(path) == "Data\\Movies\\Voice.aix");
		player.StopMovie();
		CHECK_FALSE(player.LoadMovie(nullptr)); // always the same one
		CHECK(library.Take() == "stop;file \\Projects\\SimJP\\CD\\Win\\Data\\Movies\\Intro.sfd;");
		CHECK(player.IsMoviePlaying());
		player.StopMovie();
		player.ShutdownMoviePlayer();
	}

	TEST_CASE_FIXTURE(Fixture, "no library, which is what the game has")
	{
		NoLibrary noLibrary;
		jpog::g_pCriLibrary = &noLibrary;
		player.InitializeMoviePlayer();
		CHECK(player.GetFrameBufferWidth() == 1024);
		CHECK(player.GetFrameBufferHeight() == 512);
		CHECK(player.GetFrameBufferBits() == nullptr);
		CHECK_FALSE(player.InitializeDolby());
		player.ShutdownMoviePlayer(); // it isn't initialised
		CHECK(player.GetTexture() != nullptr);
		player.FreeVideoResource();
	}
}
