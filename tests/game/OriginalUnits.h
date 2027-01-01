#pragma once

// A flat park of 128x128 with the unit files, models and constants of the game. Use it only if the game is there.

#include "game/ADNAManager.h"
#include "game/AFossilHuntManager.h"
#include "game/AMaterialLibraryFiles.h"
#include "game/ARoadNetwork.h"
#include "game/ASecurityManager.h"
#include "game/ParticlePark.h"
#include "game/TestVisitors.h"

#include <filesystem>
#include <memory>

namespace jpog::test
{

struct OriginalUnits : ParticlePark
{
	OriginalUnits() : types(folder)
	{
		CreateSystem();
		DestroyWalls();
		manager.reset();

		SetGameFolder(GetFolder());
		AConstants::Initialise();
		constexpr int TEST_LIBRARY = 8;
		GameAnimations::system->DestroyAllModels(); // they refer to the library
		GameAnimations::system->UnLoadKeyFrameLibrary(TEST_LIBRARY);
		for (int i = 0; i < AMaterialLibraryFiles::COUNT; ++i)
			GameAnimations::system->LoadKeyFrameLibrary(i);
		manager = std::make_unique<AUnitManager>();
		UnitManagerAccess::CreateManagers(*manager);
		UnitManagerAccess::CreateDiseaseManager(*manager);
		dna = std::make_unique<ADNAManager>();
		ParkManagerAccess::SetDNAManager(dna.get());
		fossilHunt = std::make_unique<AFossilHuntManager>();
		ParkManagerAccess::SetFossilHuntManager(fossilHunt.get());
		ParkManagerAccess::SetSecurityManager(&security);
		walls = std::make_unique<AWallManager>();
		ParkManagerAccess::SetWallManager(walls.get());
		REQUIRE(walls->Create());
		network = std::make_unique<ARoadNetwork>();
		ParkManagerAccess::SetRoadNetwork(network.get());
		REQUIRE(network->Create());
		steers.UpdatePathfinding(0, 0, 128, 128, false);
	}
	~OriginalUnits()
	{
		walls->DestroyAllUnits();
		manager->DestroyAllUnits();
		ParkManagerAccess::ForgetUnits();
		ParkManagerAccess::SetSecurityManager(nullptr);
		network.reset();
		ParkManagerAccess::SetRoadNetwork(&park.roads);
		fossilHunt.reset();
		dna.reset();
		SetGameFolder(folder.Get());
	}

	static std::filesystem::path GetFolder() { return JPOG_ORIGINAL_DIR; }
	static bool IsAvailable() { return std::filesystem::exists(GetFolder() / "Data/DinoList.ini"); }

	template <class T>
	T& Create(const char* type, const Toshi::TVector3& position,
	          const Toshi::TVector3& facing = Toshi::TVector3(1.0f, 0.0f, 0.0f))
	{
		auto* unit = dynamic_cast<T*>(manager->CreateUnit(type, position, facing));
		REQUIRE(unit != nullptr);
		return *unit;
	}
	void Update(float seconds)
	{
		constexpr float STEP = 0.05f;
		for (float time = 0.0f; time < seconds; time += STEP)
			UnitManagerAccess::Update(*manager, STEP);
	}

	VisitorTypes types;
	ASecurityManager security;
	std::unique_ptr<ADNAManager> dna;
	std::unique_ptr<AFossilHuntManager> fossilHunt;
	std::unique_ptr<ARoadNetwork> network;

private:
	void DestroyWalls()
	{
		walls->DestroyAllUnits();
		walls->Destroy();
		walls.reset();
		manager->DestroyAllUnits();
	}
};

} // namespace jpog::test
