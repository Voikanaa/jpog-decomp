#pragma once

#include "game/AInputMap.h"
#include "game/AOptions.h"
#include "game/ARootStateController.h"
#include "game/GameKernel.h"
#include "game/TestGameKernel.h"
#include "game/TestParkManagers.h"
#include "game/TestSoundManager.h"
#include "game/TestStates.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"

namespace jpog::test
{

// The commands and keys, without files.
struct Keys
{
	AGUICommands m_oCommands;
	AOptions m_oOptions;
	AInputMap m_oMap;
};

// The controller of the states with an empty stack. The kernel must be there already.
class StateStack
{
public:
	StateStack()
	{
		g_oStates = {};
		m_pController = static_cast<ARootStateController*>(
		    GetGameKernel()->GetScheduler()->CreateTask(ARootStateController::m_sClass, nullptr));
		m_pController->Create();
	}
	~StateStack()
	{
		GetGameKernel()->GetScheduler()->DestroyTask(*m_pController);
		GetGameKernel()->GetScheduler()->Update(); // deletes it, before the park's managers go
		g_oStates = {};
	}
	ARootStateController* operator->() const { return m_pController; }

	Keys m_oKeys;

private:
	ARootStateController* m_pController;
};

struct StatePark
{
	TestGameKernel m_oKernel;
	ParkManagerAccess m_oManagers;
	ASoundManager m_oSounds;
};

// The states in an empty park.
class StateFixture : public StatePark, public StateStack
{
};

// An input device that events can come from.
class TestController : public Toshi::TInputDeviceController
{
public:
	bool Acquire() override { return true; }
	bool Unacquire() override { return true; }
	void Release() override {}
	void Update(float) override {}
	int ProcessEvents(InputEmitter&, float) override { return 0; }
	bool StartRepeat(int, float delay, float interval) override
	{
		m_iRepeats += delay == 0.0f && interval == 0.0f;
		return true;
	}
	int GetButtonCount() override { return 0; }
	int GetAxisCount() override { return 0; }
	int GetAxisInt(int, int) const override { return 0; }
	float GetAxisFloat(int, int) const override { return 0.0f; }

	int m_iRepeats = 0; // that began, without a pause
};

} // namespace jpog::test
