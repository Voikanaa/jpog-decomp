#include "game/AFollowCamera.h"
#include "game/AScrollingState.h"
#include "game/CameraFixture.h"
#include "game/StateFixture.h"
#include "game/TestParkState.h"
#include "gui/TestGui.h"
#include "toshi/kernel/time/THPTimer.h"

#include <chrono>
#include <doctest/doctest.h>
#include <sstream>
#include <string>
#include <thread>
#include <utility>

using Commands = AGUICommands;
using jpog::test::g_oStates;
using jpog::test::TestController;
using Toshi::TClass;
using Toshi::TInputInterface;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

constexpr int KEY = 0x20010;
constexpr int STICK = 0x10001;

// Writes down how it is moved: F, B, L and R to the sides, < and > for rotating, + and - for zooming.
template <class Base> class LoggedCamera : public Base
{
public:
	using Base::operator=;

	TClass& GetClass() const override { return m_sClass; }
	static TClass m_sClass;

	void InputPushForwards(float amount) override { Log('F', amount); }
	void InputPushBackwards(float amount) override { Log('B', amount); }
	void InputPushLeft(float amount) override { Log('L', amount); }
	void InputPushRight(float amount) override { Log('R', amount); }
	void InputRotateLeft(float amount) override { Log('<', amount); }
	void InputRotateRight(float amount) override { Log('>', amount); }
	void InputZoomIn(float amount) override { Log('+', amount); }
	void InputZoomOut(float amount) override { Log('-', amount); }

	std::string TakeLog()
	{
		std::string log = m_oLog.str();
		m_oLog.str("");
		return log;
	}

private:
	static TObject* TSTDCALL CreateObject() { return new LoggedCamera(); }
	static TObject* TSTDCALL CreateObjectInPlace(void*) { return nullptr; }
	static void TSTDCALL DoNothing() {}
	void Log(char what, float amount) { m_oLog << what << amount << ' '; }

	std::ostringstream m_oLog;
};
// Classes are the same if their names are.
template <>
TClass LoggedCamera<AWorldCamera>::m_sClass("LoggedWorldCamera", &AWorldCamera::m_sClass, CreateObject,
                                            CreateObjectInPlace, DoNothing, DoNothing, 0x10000);
template <>
TClass LoggedCamera<AFollowCamera>::m_sClass("LoggedFollowCamera", &AFollowCamera::m_sClass, CreateObject,
                                             CreateObjectInPlace, DoNothing, DoNothing, 0x10000);

// A state in front of a park with a camera, in which 0.01 s passed since the last frame.
struct ScrollingFixture : jpog::test::CameraManagerFixture
{
	explicit ScrollingFixture(const char* folderName)
	    : CameraManagerFixture(folderName), m_oGui(folder), m_pState(new AScrollingState),
	      m_pCamera(&UseCamera<AWorldCamera>())
	{
		jpog::test::g_pGuiScreen = m_oGui.m_pScreen;
		GetScheduler().SetDebugSlowTime(true); // at most 0.01 s
		Wait(12);
		m_oStates->TransferControl(m_pState);
		m_oStates.m_oKeys.m_oMap.ClearFlag(AInputMap::FLAG_EDGE_SCROLL); // it is on at first
	}
	~ScrollingFixture() { jpog::test::g_pGuiScreen = nullptr; }

	template <class Base> LoggedCamera<Base>& UseCamera() const
	{
		REQUIRE(cameras->SetCameraType(&LoggedCamera<Base>::m_sClass));
		REQUIRE(cameras->GetActiveCamera()->IsA(Base::m_sClass));
		return static_cast<LoggedCamera<Base>&>(*cameras->GetActiveCamera());
	}
	void Wait(int milliseconds)
	{
		jpog::GetGameKernel()->GetSystemTimer()->Update();
		std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
		jpog::GetGameKernel()->GetSystemTimer()->Update();
		GetScheduler().Update();
	}
	void Map(Commands::eSimJPCommandEnum command, int doodad)
	{
		m_oStates.m_oKeys.m_oMap.AddInputMapping(command, doodad, TInputInterface::EVENT_BUTTON_DOWN);
	}
	// What the camera does for an event; "" if the state doesn't use it.
	std::string Send(const TInputInterface::InputEvent& event)
	{
		const bool isUsed = m_pState->ProcessInput(&event, &m_oStates.m_oKeys.m_oMap);
		const std::string log = m_pCamera->TakeLog();
		CHECK(isUsed == !log.empty());
		return log;
	}

	jpog::test::TestGui m_oGui;
	jpog::test::StateStack m_oStates;
	TestController m_oDevice;
	AScrollingState* m_pState; // the controller owns it
	LoggedCamera<AWorldCamera>* m_pCamera;
};

} // namespace

TEST_SUITE("AScrollingState")
{
#if JPOG_TEST_TERRAIN
	TEST_CASE("the keys")
	{
		ScrollingFixture fixture("jpog_scrolling_keys");
		AScrollingState& state = *fixture.m_pState;
		constexpr struct
		{
			Commands::eSimJPCommandEnum command;
			const char* movement;
		} KEYS[] = {{Commands::COMMAND_UP, "F0.01 "},          {Commands::COMMAND_DOWN, "B0.01 "},
		            {Commands::COMMAND_LEFT, "L0.01 "},        {Commands::COMMAND_RIGHT, "R0.01 "},
		            {Commands::COMMAND_ROTATE_LEFT, "<0.01 "}, {Commands::COMMAND_ROTATE_RIGHT, ">0.01 "},
		            {Commands::COMMAND_ZOOM_IN, "+0.02 "},     {Commands::COMMAND_ZOOM_OUT, "-0.02 "}};
		int doodad = KEY;
		for (const auto& key : KEYS)
		{
			fixture.Map(key.command, ++doodad);
			using Event = TInputInterface::InputEvent;
			CHECK(fixture.Send(Event(&fixture.m_oDevice, doodad, TInputInterface::EVENT_BUTTON_DOWN)) == key.movement);
			CHECK(fixture.Send(Event(&fixture.m_oDevice, doodad, TInputInterface::EVENT_BUTTON_REPEAT)) ==
			      key.movement);
			CHECK(fixture.Send(Event(&fixture.m_oDevice, doodad, TInputInterface::EVENT_BUTTON_UP)).empty());
		}
		CHECK(fixture.m_oDevice.m_iRepeats == 16);

		const auto press = [&](int key)
		{
			return fixture.Send(
			    TInputInterface::InputEvent(&fixture.m_oDevice, KEY + 1 + key, TInputInterface::EVENT_BUTTON_DOWN));
		};
		state.SetAllowTranslate(false);
		CHECK(press(0).empty());
		CHECK_FALSE(press(4).empty());
		state.SetAllowRotate(false);
		CHECK(press(4).empty());
		CHECK_FALSE(press(6).empty());
		state.SetAllowZoom(false);
		CHECK(press(7).empty());

		// A long frame rotates no more than one of 0.075 s.
		state.SetAllowRotate(true);
		state.SetAllowZoom(true);
		fixture.GetScheduler().SetDebugSlowTime(false);
		fixture.Wait(90);
		CHECK(press(5) == ">0.075 ");
	}

	TEST_CASE("the mouse and the sticks")
	{
		ScrollingFixture fixture("jpog_scrolling_mouse");
		AScrollingState& state = *fixture.m_pState;
		fixture.Map(Commands::COMMAND_CAMERA_TRANSLATE, KEY);
		fixture.Map(Commands::COMMAND_CAMERA_ZOOM_ROTATE, STICK);
		const auto mouse = [&](int doodad, int x, int y)
		{
			return fixture.Send(
			    TInputInterface::InputEvent(&fixture.m_oDevice, doodad, TInputInterface::EVENT_AXIS_RELATIVE, x, y));
		};
		const auto stick = [&](int doodad, float x, float y)
		{
			return fixture.Send(
			    TInputInterface::InputEvent(&fixture.m_oDevice, doodad, TInputInterface::EVENT_AXIS_ABSOLUTE, x, y));
		};
		CHECK(mouse(KEY, 15, 30).empty()); // only while a modifier's key is down
		g_oStates.commandDown = Commands::COMMAND_MODIFIER_TRANSLATE;
		CHECK(mouse(KEY, 15, 30) == "F-0.02 R0.01 ");
		CHECK(mouse(KEY, -150, 150) == "F-0.04 R-0.04 "); // the limit
		g_oStates.commandDown = Commands::COMMAND_MODIFIER_ZOOM_ROTATE;
		CHECK(mouse(KEY, 15, 30) == ">0.01 -0.02 ");
		CHECK(mouse(KEY, -150, -150) == ">-0.036 --0.04 ");
		CHECK(mouse(STICK, 0, 1) == "--0.06 "); // the wheel

		CHECK(stick(KEY, 0.5f, 1.0f) == "F-0.01 R0.005 ");
		CHECK(stick(STICK, 0.5f, 1.0f) == ">0.005 -0.01 ");
		CHECK(stick(STICK, 100.0f, 1.0f) == ">0.075 -0.01 ");
		CHECK(stick(STICK, -100.0f, 1.0f) == ">-1 -0.01 "); // no limit to the left
		state.SetAllowZoom(false);
		CHECK(stick(STICK, 0.5f, 1.0f) == ">0.005 ");
		CHECK(mouse(STICK, 0, 1).empty());
		state.SetAllowRotate(false);
		CHECK(stick(STICK, 0.5f, 1.0f).empty());
		state.SetAllowTranslate(false);
		CHECK(stick(KEY, 0.5f, 1.0f).empty());
	}

	TEST_CASE("the edges of the screen")
	{
		ScrollingFixture fixture("jpog_scrolling_edges");
		Toshi::TGUIScreen& screen = *fixture.m_oGui.m_pScreen;
		AScrollingState& state = *fixture.m_pState;
		const int right = screen.GetWidth() - 5;
		const int bottom = screen.GetHeight() - 5;
		const auto update = [&](int x, int y)
		{
			screen.SetPointerPosition(x, y);
			REQUIRE(screen.GetPointerPositionX() == x);
			REQUIRE(screen.GetPointerPositionY() == y);
			CHECK(state.OnUpdate(0.25f));
			return fixture.m_pCamera->TakeLog();
		};
		CHECK(update(5, 100).empty());
		fixture.m_oStates.m_oKeys.m_oMap.SetFlag(AInputMap::FLAG_EDGE_SCROLL);
		CHECK(update(6, 100).empty());
		CHECK(update(5, 100) == "R-0.25 ");
		CHECK(update(right, 100) == "R0.25 ");
		CHECK(update(100, 5) == "F0.5 ");
		CHECK(update(100, bottom) == "F-0.5 ");
		CHECK(update(0, 0) == "<0.075 R-0.25 F0.5 ");
		CHECK(update(0, bottom) == "<0.075 R-0.25 F-0.5 ");
		CHECK(update(right, 0) == ">0.075 R0.25 F0.5 ");
		CHECK(update(right, bottom) == ">0.075 R0.25 F-0.5 ");
		state.SetAllowRotate(false);
		CHECK(update(0, 0).empty()); // nothing at all
		state.SetAllowTranslate(false);
		CHECK(update(5, 100).empty());
		state.SetAllowRotate(true);
		CHECK(update(0, 0) == "<0.075 R-0.25 F0.5 "); // moves too, as in the original
		auto& follower = fixture.UseCamera<AFollowCamera>();
		screen.SetPointerPosition(0, 0);
		CHECK(state.OnUpdate(0.25f));
		CHECK(follower.TakeLog().empty());
	}

	TEST_CASE("locked to a place")
	{
		ScrollingFixture fixture("jpog_scrolling_lock");
		AScrollingState& state = *fixture.m_pState;
		fixture.Map(Commands::COMMAND_UP, KEY);
		fixture.m_pCamera->StopAllInterpolations();
		const TInputInterface::InputEvent up(&fixture.m_oDevice, KEY, TInputInterface::EVENT_BUTTON_DOWN);
		const auto moveFrom = [&](const TVector3& position)
		{
			fixture.m_pCamera->SetFocalPoint(position, false);
			CHECK(fixture.Send(up) == "F0.01 ");
			return std::pair(fixture.m_pCamera->GetFocalPoint().x, fixture.m_pCamera->GetFocalPoint().z);
		};
		CHECK(moveFrom(TVector3(30.0f, 0.0f, 20.0f)) == std::pair(30.0f, 20.0f));
		state.LockToCenter(TVector3(10.0f, 0.0f, 20.0f), 5.0f);
		CHECK(moveFrom(TVector3(14.0f, 0.0f, 20.0f)) == std::pair(14.0f, 20.0f));
		CHECK(moveFrom(TVector3(30.0f, 0.0f, 20.0f)) == std::pair(15.0f, 20.0f));
		state.DisableLockToCenter();
		CHECK(moveFrom(TVector3(30.0f, 0.0f, 20.0f)) == std::pair(30.0f, 20.0f));
	}
#endif
}
