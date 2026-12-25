#pragma once

// A park with roads, in front of which states with a camera run.

#include "game/ACameraManager.h"
#include "game/ATarget.h"
#include "game/AWorldCamera.h"
#include "game/RoadPark.h"
#include "game/StateFixture.h"
#include "gui/TestGui.h"

#include <memory>

namespace jpog::test
{

struct RoadStatePark : RoadPark
{
	explicit RoadStatePark(const char* folderName) : RoadPark(folderName), gui(folder)
	{
		cameras = static_cast<ACameraManager*>(GetScheduler().CreateTask(ACameraManager::m_sClass, nullptr));
		REQUIRE(cameras->Create());
		REQUIRE(cameras->SetCameraType(&AWorldCamera::m_sClass));
		g_pCameraManager = cameras;
		g_pGuiScreen = gui.m_pScreen;
		g_pTarget = &target;
		states = std::make_unique<StateStack>();
		(*states)->TransferControl(new AScrollingState);
		park.player.SetInitialMoney(10000);
	}
	~RoadStatePark()
	{
		states.reset();
		g_pTarget = nullptr;
		g_pGuiScreen = nullptr;
		g_pCameraManager = nullptr;
		GetScheduler().DestroyTask(*cameras);
		GetScheduler().Update();
	}

	static Toshi::TScheduler& GetScheduler() { return *GetGameKernel()->GetScheduler(); }
	int GetMoney() const { return park.player.GetPlayerMoney(); }
	template <class State> State& Start(State* state)
	{
		(*states)->TransferControl(state);
		return *state;
	}
	void Point(ARootState& state, float x, float z)
	{
		target.SetTargetPoint(Toshi::TVector3(x, 0.0f, z));
		state.OnUpdate(1.0f);
	}
	bool Do(ARootState& state, AGUICommands::eSimJPCommandEnum command)
	{
		return state.ProcessCommand(command, nullptr);
	}
	// Presses a key that is only for this command.
	bool Press(ARootState& state, AGUICommands::eSimJPCommandEnum command,
	           Toshi::TInputInterface::EventType type = Toshi::TInputInterface::EVENT_BUTTON_DOWN)
	{
		const int key = 0x1000 + command;
		AInputMap& map = states->m_oKeys.m_oMap;
		if (!map.IsInput(key, command))
			map.AddInputMapping(command, key, Toshi::TInputInterface::EVENT_BUTTON_DOWN);
		const Toshi::TInputInterface::InputEvent event(&device, key, type);
		return state.ProcessInput(&event, &map);
	}

	TestGui gui;
	ACameraManager* cameras;
	TestController device;
	std::unique_ptr<StateStack> states;
	ATarget target;
};

} // namespace jpog::test
