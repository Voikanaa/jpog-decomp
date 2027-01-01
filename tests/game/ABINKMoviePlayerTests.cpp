// The movie player on a Bink library that only counts its calls. Expected values are worked out by hand.

#include "game/ABINKMoviePlayer.h"
#include "game/BinkApi.h"
#include "game/GuiSystem.h"
#include "render/FakeRenderer.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/TSpriteShader.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <doctest/doctest.h>
#include <sstream>
#include <string>
#include <vector>

using Toshi::ABINKMoviePlayer;
using Toshi::TRenderInterface;

namespace
{

// What the player asked the library for.
struct Library
{
	BINK movie = {640, 448, 3};
	std::string calls;
	std::vector<std::array<unsigned int, 6>> parts; // x, y, width and height in the movie, height of the buffer, flags
	bool isEarly = false;
	bool isMissing = false;
	int soundDevices = 0;
	void*(TSTDCALL* allocate)(unsigned long) = nullptr;
	void(TSTDCALL* free)(void*) = nullptr;

	std::string Take()
	{
		std::string result;
		std::swap(result, calls);
		return result;
	}
};
Library g_oLibrary;

} // namespace

BINK* TSTDCALL BinkOpen(const char* file, unsigned int flags)
{
	g_oLibrary.calls += "open " + std::string(file) + " " + std::to_string(flags) + ";";
	return g_oLibrary.isMissing ? nullptr : &g_oLibrary.movie;
}
void TSTDCALL BinkClose(BINK*)
{
	g_oLibrary.calls += "close;";
}
void TSTDCALL BinkService(BINK*)
{
	g_oLibrary.calls += "service;";
}
int TSTDCALL BinkWait(BINK*)
{
	return g_oLibrary.isEarly;
}
int TSTDCALL BinkDoFrame(BINK*)
{
	g_oLibrary.calls += "frame;";
	return 0;
}
void TSTDCALL BinkNextFrame(BINK*)
{
	g_oLibrary.calls += "next;";
}
int TSTDCALL BinkCopyToBuffer(BINK*, void*, int, unsigned int height, unsigned int, unsigned int, unsigned int flags)
{
	g_oLibrary.calls += "copy " + std::to_string(height) + " " + std::to_string(flags) + ";";
	return 0;
}
int TSTDCALL BinkCopyToBufferRect(BINK*, void*, int, unsigned int bufferHeight, unsigned int, unsigned int,
                                  unsigned int sourceX, unsigned int sourceY, unsigned int width, unsigned int height,
                                  unsigned int flags)
{
	g_oLibrary.parts.push_back({sourceX, sourceY, width, height, bufferHeight, flags});
	return 0;
}
void TSTDCALL BinkSetSoundTrack(unsigned int count, unsigned int*)
{
	g_oLibrary.calls += "tracks " + std::to_string(count) + ";";
}
int TSTDCALL BinkSetSoundOnOff(BINK*, int on)
{
	g_oLibrary.calls += "sound " + std::to_string(on) + ";";
	return 0;
}
void TSTDCALL RADSetMemory(void*(TSTDCALL* allocate)(unsigned long), void(TSTDCALL* free)(void*))
{
	g_oLibrary.allocate = allocate;
	g_oLibrary.free = free;
}
void* jpog::OpenMovieSound()
{
	++g_oLibrary.soundDevices;
	return &g_oLibrary;
}
void jpog::CloseMovieSound(void* device)
{
	CHECK(device == &g_oLibrary);
	--g_oLibrary.soundDevices;
}

namespace
{

// Writes down the rectangles that are drawn.
class MovieShader : public jpog::test::FakeSpriteShader
{
public:
	void SetMaterial(Toshi::TSpriteMaterial*) override {}
	void SetColour(const Toshi::TGUIColour&) override {}
	void RenderTexturedRectangle(float x0, float y0, float x1, float y1, float, float u0, float v0, float u1,
	                             float v1) override
	{
		std::ostringstream line;
		line << x0 << " " << y0 << " " << x1 << " " << y1 << " " << u0 << " " << v0 << " " << u1 << " " << v1;
		s_aDrawn.push_back(line.str());
	}
	static inline std::vector<std::string> s_aDrawn;
};

class MovieRenderer : public jpog::test::FakeRenderer
{
public:
	MovieRenderer()
	{
		IncRefCount(nullptr); // so that nothing deletes it
		REQUIRE(CreateSystemResources());
		static jpog::test::FakeClass<MovieShader> s_oClass("TMovieShader", Toshi::TShader::m_sClass);
		CreateResource(&s_oClass, "SHSPRITE", GetSystemResource(SYSRESOURCE_SHADERS));
	}
};

struct Fixture
{
	Fixture()
	{
		MovieShader::s_aDrawn.clear();
		jpog::test::g_oStates.renderer = &renderer;
		gui.m_pAccess->CreateTextures(renderer);
	}
	~Fixture() { g_oLibrary = {}; }
	bool Start(bool isLooping = false)
	{
		char name[] = "Intro";
		const bool isStarted = player.StartMovie(name, isLooping, nullptr, false);
		// Gives all textures a pixel, so that the player can lock them.
		Toshi::TResource* first =
		    renderer.GetSystemResource(static_cast<TRenderInterface::SYSRESOURCES>(0x12))->Child();
		Toshi::TResource* texture = first;
		while (texture != nullptr)
		{
			static_cast<jpog::test::FakeTexture*>(texture)->m_aPixels.resize(4);
			texture = texture->Next() != first ? texture->Next() : nullptr;
		}
		return isStarted;
	}

	MovieRenderer renderer;
	jpog::test::GuiSystem gui;
	ABINKMoviePlayer player;
};

} // namespace

TEST_SUITE("ABINKMoviePlayer")
{
	TEST_CASE_FIXTURE(Fixture, "plays a movie to its end")
	{
		CHECK_FALSE(player.IsMoviePlaying());
		CHECK(player.Update(0.0f));
		CHECK(Start());
		CHECK(player.IsMoviePlaying());
		CHECK(g_oLibrary.Take() == "open Data\\Movies\\Intro.bik 0;");
		CHECK(g_oLibrary.soundDevices == 1);
		CHECK_FALSE(player.Render()); // there is no frame yet

		CHECK(player.Update(0.0f));
		CHECK(g_oLibrary.Take() == "service;frame;next;");
		CHECK(player.FrameReady());
		const std::vector<std::array<unsigned int, 6>> parts = {
		    {0, 0, 256, 256, 256, 3},   {256, 0, 256, 256, 256, 3},   {512, 0, 128, 256, 256, 3},
		    {0, 256, 256, 192, 256, 3}, {256, 256, 256, 192, 256, 3}, {512, 256, 128, 192, 256, 3}};
		REQUIRE(g_oLibrary.parts.size() == parts.size());
		for (std::size_t i = 0; i < parts.size(); ++i)
			CHECK(std::equal(parts[i].begin(), parts[i].end() - 1, g_oLibrary.parts[i].begin()));

		g_oLibrary.isEarly = true;
		CHECK_FALSE(player.Update(0.0f));
		CHECK(g_oLibrary.Take() == "service;");
		g_oLibrary.isEarly = false;
		CHECK(player.Update(0.0f));
		g_oLibrary.Take();
		CHECK(player.Update(0.0f)); // the last frame isn't shown
		CHECK(g_oLibrary.Take() == "service;frame;close;");
		CHECK_FALSE(player.IsMoviePlaying());
		CHECK_FALSE(player.FrameReady());

		player.ShutdownMoviePlayer();
		CHECK(g_oLibrary.soundDevices == 0);
	}

	TEST_CASE_FIXTURE(Fixture, "loops, without sound")
	{
		player.SetDoAudio(false);
		CHECK(Start(true));
		CHECK(g_oLibrary.Take() == "tracks 0;open Data\\Movies\\Intro.bik 16384;sound 0;");
		for (int i = 0; i < 10; ++i)
			player.Update(0.0f);
		CHECK(player.IsMoviePlaying());
		player.StopMovie();
		player.StopMovie();
		CHECK(g_oLibrary.Take().find("close;close;") == std::string::npos);
		CHECK_FALSE(player.IsMoviePlaying());
	}

	TEST_CASE_FIXTURE(Fixture, "a movie that isn't there")
	{
		g_oLibrary.isMissing = true;
		CHECK_FALSE(Start());
		CHECK_FALSE(player.IsMoviePlaying());
	}

	TEST_CASE_FIXTURE(Fixture, "six pictures over the whole screen")
	{
		Start();
		player.Update(0.0f);
		CHECK(player.Render());
		const auto& drawn = MovieShader::s_aDrawn;
		REQUIRE(drawn.size() == 6);
		const Toshi::TGUIScreen& screen = *gui.GetSystem().GetScreen();
		std::ostringstream last;
		last << 512.0f * (static_cast<float>(screen.GetWidth()) / 640.0f) << " "
		     << 256.0f * (static_cast<float>(screen.GetHeight()) / 448.0f) << " " << screen.GetWidth() << " "
		     << screen.GetHeight() << " 0 0 0.5 0.75";
		CHECK(drawn[5] == last.str());
		CHECK(drawn[0].substr(0, 4) == "0 0 ");
		player.RenderMovie(false);
		CHECK_FALSE(player.Render());
	}

	TEST_CASE_FIXTURE(Fixture, "one texture for the whole frame")
	{
		CHECK(player.GetTexture() == nullptr);
		Start();
		jpog::test::FakeTexture texture;
		texture.m_aPixels.resize(16);
		g_oLibrary.Take();
		player.RenderToTexture(nullptr);
		CHECK(g_oLibrary.Take().empty());
		player.RenderToTexture(&texture);
		CHECK(g_oLibrary.Take() == "frame;copy 448 3;next;");
		CHECK(player.GetTexture() != nullptr);
		CHECK(player.GetFrameBufferWidth() == 1024);
		CHECK(player.GetFrameBufferHeight() == 512);
		Toshi::TVector2 topLeft(1.0f, 1.0f);
		Toshi::TVector2 bottomRight;
		player.GetTextureUVs(topLeft, bottomRight);
		CHECK(topLeft.x == 0.0f);
		CHECK(bottomRight.x == 0.625f);
		CHECK(bottomRight.y == 0.875f);
		CHECK_FALSE(player.IsInitialized());
	}

	TEST_CASE_FIXTURE(Fixture, "a buffer with opaque pixels")
	{
		Start();
		std::vector<unsigned char> buffer(4 * 4 * 4);
		player.RenderToFrameBuffer(buffer.data(), 3, 2, 16, 0, 0, 0, 0); // too low
		CHECK(g_oLibrary.parts.empty());
		player.RenderToFrameBuffer(buffer.data(), 2, 4, 16, 1, 0, 8, 9);
		REQUIRE(g_oLibrary.parts.size() == 1);
		CHECK(g_oLibrary.parts[0] == std::array<unsigned int, 6>{8, 9, 640, 448, 2, 0x80080005});
		std::string opaque;
		for (std::size_t i = 3; i < buffer.size(); i += 4)
			opaque += buffer[i] == 0xFF ? 'x' : '.';
		CHECK(opaque == ".xx..xx.........");
	}

	TEST_CASE_FIXTURE(Fixture, "the library uses the memory of the kernel")
	{
		void* memory = g_oLibrary.allocate(100);
		CHECK(memory != nullptr);
		std::memset(memory, 1, 100);
		g_oLibrary.free(memory);
	}
}
