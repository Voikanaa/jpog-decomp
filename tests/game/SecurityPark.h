#pragma once

// A park with a building that has a security camera or a turret, for dinosaurs around it.

#include "game/ASecurityCameraComponent.h"
#include "game/ASecurityManager.h"
#include "game/AWallManager.h"
#include "game/BuildingFixture.h"
#include "game/TestDinosaur.h"
#include "game/TestParkManagers.h"
#include "game/TestTerrain.h"
#include "game/TestVisibleUnit.h"
#include "game/TestVisitors.h"
#include "game/UnitFiles.h"
#include "game/WallPark.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

namespace jpog::test
{

struct SecurityPark : DinosaurPark, VisitorTypes
{
	// Of the class of a component, and with its settings in the building's file.
	SecurityPark(const std::string& component, const std::string& settings) : VisitorTypes(folder), terrain(8)
	{
		AddConstants("VisNearCameraCheckPeriod = 5; VisSecBoostNearCamera = 0.125; TurretBaseFireBurstTime = 1; "
		             "TurretBaseSilenceTime = 1; TurretTurnRate = 1; TurretRange = 20; TurretMaxBullets = 2; "
		             "TurretMagazineRefilTime = 5; TurretBasePitchLevel = 3; TurretMinPitchLevel = 0.5; "
		             "TurretMaxPitchLevel = 4; TurretScalePitch = 1; ",
		             "");
		AUnitComponent::InitialiseAllToshiStatics();
		AnimatedBuilding::m_sClass.InitialiseStatic();
		TestVisibleUnit::m_sClass.InitialiseStatic();
		SkeletonOptions skeleton;
		skeleton.boneNames[1] = "D";
		skeleton.moreSequences = {"turret_up", "turret_dn", "turret_1", "turret_2"};
		folder.Write("Data/Models/tower.tmd", MakeModel(MakeSkeleton(skeleton)));
		WriteUnit(folder, "tower.ini",
		          "Unit { TClass = AnimatedBuilding; FootprintX = 4; FootprintY = 2; }\n"
		          "Animations { Model = tower; }\n"
		          "Building { NumComponents = 1; Component[0] { Type = " +
		              component + "; " + settings + "} }\n");
		for (const char* unit : {"camera", "turretg", "gunfire", "ainvbeac"})
			WriteUnit(folder, (std::string(unit) + ".ini").c_str(),
			          "Unit { TClass = TestVisibleUnit; }\nAnimations { Model = tower; }\n");
		ParkManagerAccess::SetTerrain(&terrain.Get());
		ParkManagerAccess::SetSecurityManager(&security);
		WriteWallUnits(folder);
		walls = std::make_unique<AWallManager>();
		ParkManagerAccess::SetWallManager(walls.get());
	}
	~SecurityPark()
	{
		units->DestroyAllUnits();
		ParkManagerAccess::SetWallManager(nullptr);
		walls.reset();
		ParkManagerAccess::SetSecurityManager(nullptr);
		ParkManagerAccess::SetTerrain(nullptr);
	}

	// At (64, 64), facing along z.
	void CreateTower()
	{
		building = static_cast<AnimatedBuilding*>(
		    units->CreateUnit("tower", Toshi::TVector3(64.0f, 0.0f, 64.0f), Toshi::TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(building != nullptr);
		building->SetVar(0, 1.0f); // health
	}
	void BreakTower() { building->HurtUnit(-1.0f, static_cast<AUnit::UnitHurtType>(0), nullptr); }

	TestTerrain terrain;
	ASecurityManager security;
	std::unique_ptr<AWallManager> walls; // without any walls
	AnimatedBuilding* building = nullptr;
};

} // namespace jpog::test
