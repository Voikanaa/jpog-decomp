// What ARenderer does without a park: drawing the terrain needs all of TTerrainInterface (#66).

#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/AFreeCamera.h"
#include "game/AGUIRenderObject.h"
#include "game/AMoviePlayer.h"
#include "game/AOptions.h"
#include "game/ARenderer.h"
#include "game/AnimationFixture.h"
#include "game/CameraFixture.h"
#include "game/GuiSystem.h"
#include "game/SwitchShaders.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TRenderCapture.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TScene.h"
#include "toshi/render/TSceneObject.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using doctest::Approx;
using jpog::test::FakeRenderer;
using jpog::test::g_oStates;
using Toshi::TCameraObject;
using Toshi::TMath;
using Toshi::TRenderInterface;
using Toshi::TScene;
using Toshi::TVector2;
using Toshi::TVector3;
using Toshi::TViewport;

namespace
{

using Log = std::vector<std::string>;

// The fakes' scene is an empty resource. The class registered last is the one the renderer finds.
class WholeScene : public TScene
{
};
struct WholeSceneClass
{
	WholeSceneClass() { static jpog::test::FakeClass<WholeScene> s_oClass("TScene", Toshi::TResource::m_sClass); }
};

class TestCapture : public Toshi::TRenderCapture
{
public:
	bool Create(FORMAT, int width, int height) override
	{
		m_aPixels.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0x11223344u);
		return true;
	}
	void Destroy() override { ++m_iDestroyed; }
	bool Request() override
	{
		m_bRequested = true;
		return true;
	}
	bool Wait() override { return true; }
	bool Poll() override { return m_bReady; }
	void* ObtainBuffer() override { return m_aPixels.data(); }
	void ReleaseBuffer() override {}

	std::vector<unsigned int> m_aPixels;
	bool m_bRequested = false;
	bool m_bReady = false;
	int m_iDestroyed = 0;
};

class TestMovie : public Toshi::AMoviePlayer
{
public:
	bool Update(float deltaTime) override
	{
		m_fTime += deltaTime;
		return true;
	}
	bool IsMoviePlaying() override { return m_bPlaying; }
	bool Render_BackBufferBlit() override
	{
		++m_iPictures;
		return true;
	}

	bool m_bPlaying = false;
	float m_fTime = 0.0f;
	int m_iPictures = 0;
};

class LogObject : public AGUIRenderObject
{
public:
	LogObject(const char* name, Log& log) : m_sName(name), m_rLog(log) { SetViewportVisible(true); }
	bool OnUpdate(float) override
	{
		m_rLog.push_back("update " + m_sName);
		return true;
	}
	void OnRender(float) override { m_rLog.push_back("render " + m_sName); }

private:
	std::string m_sName;
	Log& m_rLog;
};

struct RendererFixture : WholeSceneClass, jpog::test::CameraManagerFixture
{
	RendererFixture() : CameraManagerFixture("jpog_renderer"), gui(folder), system(gui)
	{
		WriteConstants();
		jpog::test::SetGameFolder(folder.Get());
		cameras->SetCameraType(&AFreeCamera::m_sClass);
		camera = cameras->GetActiveCamera();
		camera->StopAllInterpolations();
		camera->SetDistance(0.0f, false);
		camera->SetFocalPoint(TVector3(64.0f, -7.0f, 32.0f), false);

		scene = static_cast<TScene*>(renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE));
		display.uiWidth = 640;
		display.uiHeight = 480;
		FakeRenderer::s_pDisplay = &display;
		FakeRenderer::s_pCapture = &capture;
		g_oStates.renderer = &renderer;
		g_oStates.guiSystem = &system.m_oSystem;
		g_oStates.moviePlayer = &movie;
		task = static_cast<ARenderer*>(GetScheduler().CreateTask(ARenderer::m_sClass, nullptr));
		REQUIRE(task->Create());
	}
	~RendererFixture()
	{
		GetScheduler().DestroyTask(*task);
		GetScheduler().Update();
		FakeRenderer::s_pDisplay = nullptr;
		FakeRenderer::s_pCapture = nullptr;
	}

	AOptions options;
	jpog::test::StateStack states;
	jpog::test::TestGui gui;
	jpog::test::GuiSystemAccess system;
	TRenderInterface::DisplayParams display{};
	TestCapture capture;
	TestMovie movie;
	TScene* scene;
	ACamera* camera;
	ARenderer* task;
};

} // namespace

TEST_SUITE("ARenderer" * doctest::skip(JPOG_TEST_TERRAIN == 0)) // for the cameras
{
	TEST_CASE_FIXTURE(RendererFixture, "has a viewport for the sky and one in front of it")
	{
		TViewport& viewport = *task->GetViewport();
		CHECK(viewport.GetWidth() == 640.0f);
		CHECK(viewport.GetHeight() == 480.0f);
		CHECK_FALSE(viewport.IsBackgroundClearAllowed());
		CHECK_FALSE(viewport.IsDepthClearAllowed());
		CHECK(scene->GetDefaultCamera(TScene::DEFCAMERA_USER)->GetViewport() == &viewport);
		CHECK(renderer.GetLightColourMatrix().m[0][1] == 1.0f);
		CHECK(renderer.GetLightDirectionMatrix().m[0][1] == -0.74f);
		CHECK(task->GetWaterShader() == nullptr);

		task->SetBackgroundColour(1, 2, 3);
		unsigned char red, green, blue, alpha;
		viewport.GetBackgroundColour(red, green, blue, alpha);
		CHECK(red == 1);
		CHECK(green == 2);
		CHECK(blue == 3);
		CHECK(alpha == 0xFF);

		CHECK(task->GetFarClip() == 160.0f);
		CHECK(task->SetFarClip(300.0f) == 160.0f);
		CHECK(task->GetFarClip() == 300.0f);
	}

	TEST_CASE_FIXTURE(RendererFixture, "draws with the active camera")
	{
		struct Listener
		{
			static bool TSTDCALL OnPreRender(Listener* listener, ARenderer*, ARenderer::PreRenderEvent*)
			{
				++listener->events;
				return true;
			}
			int events = 0;
		} listener;
		Toshi::TListener<Listener, ARenderer, ARenderer::PreRenderEvent> connection;
		connection.Connect(&task->GetPreRenderEmitter(), &listener, Listener::OnPreRender, 0);
		task->SetFarClip(200.0f);
		const unsigned int stamp = scene->GetSceneStamp();
		CHECK(task->OnUpdate(0.25f));
		connection.Disconnect();

		CHECK(listener.events == 1);
		CHECK(scene->GetSceneStamp() == stamp + 1);
		CHECK(scene->GetDeltaTime() == 0.25f);
		TCameraObject& view = *scene->GetDefaultCamera(TScene::DEFCAMERA_USER);
		CHECK(view.GetFar() == 200.0f);
		CHECK(view.GetFOV() == camera->GetFieldOfView());
		const Toshi::TMatrix44& matrix = view.GetTransformObject()->GetMatrix();
		CHECK(matrix.m[3][0] == 64.0f);
		CHECK(matrix.m[3][1] == -7.0f);
		CHECK(matrix.m[3][2] == 32.0f);
		CHECK(task->GetCurrentRenderTime() >= 0.0f);
		const float time = task->GetCurrentRenderTime();
		task->OnUpdate(0.25f);
		CHECK(task->GetLastRenderTime() == time);
	}

	TEST_CASE_FIXTURE(RendererFixture, "objects on the GUI are drawn in their order")
	{
		Log log;
		LogObject last("last", log);
		LogObject first("first", log);
		LogObject hidden("hidden", log);
		hidden.SetViewportVisible(false);
		task->AddRenderObject(&last, 5);
		task->AddRenderObject(&first, 1);
		task->AddRenderObject(&hidden, 3);
		task->OnUpdate(0.1f);
		CHECK(log == Log{"update first", "render first", "update last", "render last"});
		log.clear();
		task->RemoveRenderObject(&first);
		task->OnUpdate(0.1f);
		CHECK(log == Log{"update last", "render last"});

		// Not while there is a movie.
		log.clear();
		movie.m_bPlaying = true;
		const unsigned int stamp = scene->GetSceneStamp();
		task->OnUpdate(0.1f);
		CHECK(log.empty());
		CHECK(scene->GetSceneStamp() == stamp);
		CHECK(movie.m_fTime == 0.1f);
		CHECK(movie.m_iPictures == 1);
		task->RemoveRenderObject(&last);
		task->RemoveRenderObject(&hidden);
	}

	TEST_CASE_FIXTURE(RendererFixture, "a copy of the picture is without the GUI")
	{
		Log log;
		LogObject object("object", log);
		task->AddRenderObject(&object, 0);
		CHECK(task->GetScreenCaptureBuffer() == nullptr);
		CHECK(task->RequestScreenCapture(4, 2));
		task->OnUpdate(0.1f);
		CHECK(log.empty());
		CHECK(capture.m_bRequested);
		CHECK(capture.m_aPixels.size() == 8);
		task->OnUpdate(0.1f);
		CHECK(log.size() == 2);
		CHECK_FALSE(task->IsScreenCaptureReady());
		capture.m_bReady = true;
		task->OnUpdate(0.1f);
		CHECK(task->IsScreenCaptureReady());
		CHECK_FALSE(task->DidScreenCaptureFail());
		CHECK(capture.m_iDestroyed == 1);
		CHECK(task->GetScreenCaptureBuffer()[0] == 0x44);
		CHECK(task->GetScreenCaptureBuffer()[31] == 0x11);
		task->FreeScreenCaptureBuffer();
		CHECK_FALSE(task->IsScreenCaptureReady());
		CHECK(task->GetScreenCaptureBuffer() == nullptr);

		// A new request drops one that isn't ready.
		capture.m_bReady = false;
		task->RequestScreenCapture(4, 2);
		task->OnUpdate(0.1f);
		task->RequestScreenCapture(8, 8);
		CHECK(capture.m_iDestroyed == 2);
		task->OnUpdate(0.1f);
		CHECK(capture.m_aPixels.size() == 64);
		task->RemoveRenderObject(&object);
	}

	TEST_CASE_FIXTURE(RendererFixture, "from the park to the screen and back")
	{
		static_cast<AFreeCamera*>(camera)->SetFacing(TVector3(0.6f, 0.0f, 0.8f));
		task->OnUpdate(0.1f);
		const TVector3 eye = camera->GetPosition();

		TVector2 pixel;
		CHECK(task->ConvertToScreenCoords(camera, eye + TVector3(6.0f, 0.0f, 8.0f), pixel));
		CHECK(pixel.x == Approx(camera->GetProjectionCentreX() * 640.0f).epsilon(0.001));
		CHECK(pixel.y == Approx(camera->GetProjectionCentreY() * 480.0f).epsilon(0.001));
		CHECK_FALSE(task->ConvertToScreenCoords(camera, eye - TVector3(6.0f, 0.0f, 8.0f), pixel));
		CHECK_FALSE(task->ConvertToScreenCoords(camera, eye + TVector3(600.0f, 0.0f, 800.0f), pixel)); // too far

		// The line of sight through a place's pixel goes to the place.
		const TVector3 way(7.0f, 2.0f, 9.0f);
		CHECK(task->ConvertToScreenCoords(camera, eye + way, pixel));
		TVector3 origin;
		TVector3 direction;
		task->ConvertScreenCoordsToWorldCoords(camera, pixel, origin, direction);
		CHECK(origin.x == Approx(eye.x));
		CHECK(origin.y == Approx(eye.y));
		CHECK(origin.z == Approx(eye.z));
		const float length = way.Magnitude();
		CHECK(direction.x == Approx(way.x / length).epsilon(0.001));
		CHECK(direction.y == Approx(way.y / length).epsilon(0.001));
		CHECK(direction.z == Approx(way.z / length).epsilon(0.001));

		// On the GUI's screen, which can have another size.
		jpog::test::g_pGuiScreen = gui.m_pScreen;
		gui.m_pScreen->SetSize(320, 240);
		TVector3 place = eye + way;
		task->ConvertToScreenCoords(place);
		CHECK(place.x == Approx(pixel.x / 2.0f).epsilon(0.001));
		CHECK(place.y == Approx(pixel.y / 2.0f).epsilon(0.001));
		place = eye - way;
		task->ConvertToScreenCoords(place);
		CHECK(place.x == -100.0f);
		CHECK(place.y == -100.0f);

		float left, top, width, height;
		task->ConvertBBoxToScreenCoords(eye + TVector3(12.0f, 0.0f, 16.0f), 5.0f, left, top, width, height);
		CHECK(width == height);
		CHECK(width > 0.0f);
		CHECK(left + width / 2.0f == Approx(camera->GetProjectionCentreX() * 320.0f).epsilon(0.001));
		CHECK(top + height / 2.0f == Approx(camera->GetProjectionCentreY() * 240.0f).epsilon(0.001));
		const float oldWidth = width;
		task->ConvertBBoxToScreenCoords(eye + TVector3(12.0f, 0.0f, 16.0f), 1.0f, left, top, width,
		                                height); // at least 4
		CHECK(width == Approx(oldWidth * 0.8f).epsilon(0.001));
		jpog::test::g_pGuiScreen = nullptr;
	}

	TEST_CASE_FIXTURE(RendererFixture, "stops with the game")
	{
		const unsigned int stamp = scene->GetSceneStamp();
		jpog::GetGameKernel()->Pause(true);
		CHECK_FALSE(task->OnUpdate(0.1f));
		CHECK(task->OnUpdateKernelPaused());
		CHECK(scene->GetSceneStamp() == stamp);
		jpog::GetGameKernel()->Pause(false);
		task->OnUpdate(0.1f);
		CHECK(scene->GetSceneStamp() == stamp + 1);

		task->InitialiseWindow();
		task->RenderSea(nullptr);
		task->LeaveInGameState();
		CHECK_FALSE(g_oStates.hasQuit);
	}
}
