#pragma once

#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/GameKernel.h"
#include "game/TestParkState.h"
#include "game/WallPark.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"

#include <doctest/doctest.h>
#include <string>

namespace jpog::test
{

// A park with the cameras of the game.
struct CameraManagerFixture : WallPark
{
	explicit CameraManagerFixture(const char* folderName) : WallPark(folderName)
	{
		cameras = static_cast<ACameraManager*>(GetScheduler().CreateTask(ACameraManager::m_sClass, nullptr));
		REQUIRE(cameras->Create());
		g_pCameraManager = cameras;
	}
	~CameraManagerFixture()
	{
		g_pCameraManager = nullptr;
		GetScheduler().DestroyTask(*cameras);
		GetScheduler().Update();
	}
	// Writes the constants of the game, with those that an AWorldCamera needs for a place. Call it before creating one.
	void WriteConstants(const std::string& more = "")
	{
		const std::string text = "FloatConstants { WorldCamMinPitch = -52; WorldCamMaxPitch = -5; "
		                         "WorldCamMinDistance = 12; WorldCamMaxDistance = 100; }\n" +
		                         more;
		folder.Write("Data/Constant.ini", Bytes(text.begin(), text.end()));
		AConstants::Initialise();
	}
	static Toshi::TScheduler& GetScheduler() { return *jpog::GetGameKernel()->GetScheduler(); }

	ACameraManager* cameras;
};

} // namespace jpog::test
