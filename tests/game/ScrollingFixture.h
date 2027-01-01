#pragma once

// A state that can move the camera, in front of a park with cameras that write down how they are moved.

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

namespace jpog::test
{

// Writes down how it is moved: F, B, L and R to the sides, < and > for rotating, + and - for zooming.
template <class Base> class LoggedCamera : public Base
{
public:
	using Base::operator=;

	Toshi::TClass& GetClass() const override { return m_sClass; }
	static Toshi::TClass m_sClass;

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
	static Toshi::TObject* TSTDCALL CreateObject() { return new LoggedCamera(); }
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void*) { return nullptr; }
	static void TSTDCALL DoNothing() {}
	void Log(char what, float amount) { m_oLog << what << amount << ' '; }

	std::ostringstream m_oLog;
};
// Classes are the same if their names are.
template <>
inline Toshi::TClass LoggedCamera<AWorldCamera>::m_sClass("LoggedWorldCamera", &AWorldCamera::m_sClass, CreateObject,
                                                          CreateObjectInPlace, DoNothing, DoNothing, 0x10000);
template <>
inline Toshi::TClass LoggedCamera<AFollowCamera>::m_sClass("LoggedFollowCamera", &AFollowCamera::m_sClass, CreateObject,
                                                           CreateObjectInPlace, DoNothing, DoNothing, 0x10000);

// A state in front of a park with a camera, in which 0.01 s passed since the last frame.
struct ScrollingFixture : CameraManagerFixture
{
	explicit ScrollingFixture(const char* folderName)
	    : CameraManagerFixture(folderName), m_oGui(folder), m_pState(new AScrollingState)
	{
		WriteConstants();
		m_pCamera = &UseCamera<AWorldCamera>();
		g_pGuiScreen = m_oGui.m_pScreen;
		GetScheduler().SetDebugSlowTime(true); // at most 0.01 s
		Wait(12);
		m_oStates->TransferControl(m_pState);
		m_oStates.m_oKeys.m_oMap.ClearFlag(AInputMap::FLAG_EDGE_SCROLL); // it is on at first
	}
	~ScrollingFixture() { g_pGuiScreen = nullptr; }

	template <class Base> LoggedCamera<Base>& UseCamera() const
	{
		REQUIRE(cameras->SetCameraType(&LoggedCamera<Base>::m_sClass));
		REQUIRE(cameras->GetActiveCamera()->IsA(Base::m_sClass));
		return static_cast<LoggedCamera<Base>&>(*cameras->GetActiveCamera());
	}
	void Wait(int milliseconds)
	{
		GetGameKernel()->GetSystemTimer()->Update();
		std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
		GetGameKernel()->GetSystemTimer()->Update();
		GetScheduler().Update();
	}
	void Map(AGUICommands::eSimJPCommandEnum command, int doodad)
	{
		m_oStates.m_oKeys.m_oMap.AddInputMapping(command, doodad, Toshi::TInputInterface::EVENT_BUTTON_DOWN);
	}
	// What the camera does for an event; "" if the state doesn't use it.
	std::string Send(const Toshi::TInputInterface::InputEvent& event)
	{
		const bool isUsed = m_pState->ProcessInput(&event, &m_oStates.m_oKeys.m_oMap);
		const std::string log = m_pCamera->TakeLog();
		CHECK(isUsed == !log.empty());
		return log;
	}

	TestGui m_oGui;
	StateStack m_oStates;
	TestController m_oDevice;
	AScrollingState* m_pState; // the controller owns it
	LoggedCamera<AWorldCamera>* m_pCamera;
};

} // namespace jpog::test
