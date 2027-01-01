// The small units of Units.dll, and the tornado, in a park with made-up files.

#include "game/AAnimatableObject.h"
#include "game/ACommonBuildingComponent.h"
#include "game/ADNAManager.h"
#include "game/AHatcheryComponent.h"
#include "game/AHelipadEntranceComponent.h"
#include "game/AUnitProxy.h"
#include "game/Airfield.h"
#include "game/ParticlePark.h"
#include "game/TestRoads.h"
#include "game/units/AUnitHatchery.h"
#include "game/units/AUnitInvisBeacon.h"
#include "game/units/AUnitTornado.h"
#include "game/units/AUnitWall.h"
#include "game/units/AUnitWaypoint.h"
#include "game/units/Items.h"

#include <algorithm>
#include <cmath>
#include <doctest/doctest.h>
#include <string>
#include <vector>

using namespace jpog::test;
using Toshi::TManagedPtr;
using Toshi::TVector3;

#if JPOG_TEST_TERRAIN

namespace
{

struct Fixture : ParticlePark
{
	Fixture()
	{
		CreateSystem();
		folder.Write("Data/Constant.ini", ToBytes("FloatConstants { DiseasePeriodCheck = 1000000; }\n")); // never
		AConstants::Initialise();
		UnitManagerAccess::CreateDiseaseManager(*manager);
		// The classes are found by their names, so something has to refer to them.
		for (const Toshi::TClass* type :
		     {&jpog::AUnitExcrement::m_sClass, &AUnitInvisBeacon::m_sClass, &AUnitTornado::m_sClass,
		      &AUnitWaypoint::m_sClass, static_cast<Toshi::TClass*>(&jpog::AUnitWall::m_sClass)})
			REQUIRE(type != nullptr);
	}

	~Fixture() { manager->DestroyAllUnits(); }

	template <class T> T& Create(const std::string& type, const std::string& file, const TVector3& position)
	{
		WriteUnit(folder, (type + ".ini").c_str(), "Unit { TClass = " + file);
		auto* unit = dynamic_cast<T*>(manager->CreateUnit(type.c_str(), position, TVector3(1.0f, 0.0f, 0.0f)));
		REQUIRE(unit != nullptr);
		return *unit;
	}
	void Update(float seconds)
	{
		constexpr float STEP = 0.1f;
		for (float time = 0.0f; time < seconds - 0.5f * STEP; time += STEP)
			UnitManagerAccess::Update(*manager, STEP);
	}
	int CountUnits(const char* type) { return static_cast<int>(manager->GetNumUnits(type)); }

	const TVector3 middle{64.0f, 0.0f, 64.0f};
};

bool Exists(const TManagedPtr<AUnitProxy>& unit)
{
	return AUnit::GetUnitFromProxy(unit) != nullptr;
}

const std::string MODEL = " }\nAnimations { Model = tower; }\n";

} // namespace

TEST_CASE_FIXTURE(Fixture, "AUnitInvisBeacon")
{
	auto& beacon = Create<AUnitInvisBeacon>("ainvbeac", "AUnitInvisBeacon; }\nTraits { Health = 1.0; }\n", middle);
	const TManagedPtr<AUnitProxy> proxy = jpog::GetUnitProxy(beacon);
	CHECK(beacon.GetSteerPointer()->GetPosition() == middle);
	CHECK(beacon.GetNNPerception() != nullptr);
	CHECK_FALSE(beacon.IsSerialiseable());
	CHECK_FALSE(beacon.IsUnitDead());
	CHECK(beacon.SetHashException(static_cast<AUnit::AUnitHashException>(0)) == 1);
	CHECK(beacon.SetHashException(static_cast<AUnit::AUnitHashException>(1)) == 0);
	beacon.SetHashTimeStamp(7);
	CHECK(beacon.GetHashTimeStamp() == 7);
	Update(0.9f);
	CHECK(Exists(proxy));
	Update(0.4f);
	CHECK_FALSE(Exists(proxy));
}

TEST_CASE_FIXTURE(Fixture, "AUnitExcrement: shrinks when its time is over")
{
	auto& excrement = Create<jpog::AUnitExcrement>("excrmnt", "AUnitExcrement;" + MODEL, middle);
	const TManagedPtr<AUnitProxy> proxy = jpog::GetUnitProxy(excrement);
	CHECK(g_iExcrements == 1);
	excrement.SetVar(AActiveUnit::VAR_HEALTH, 1.0f);
	const float size = excrement.GetAnimatableObject()->GetModelSize();
	Update(1.0f);
	CHECK(excrement.GetAnimatableObject()->GetModelSize() == size);
	Update(0.3f);
	CHECK(excrement.GetAnimatableObject()->GetModelSize() < size);
	Update(size + 1.0f);
	CHECK_FALSE(Exists(proxy));
	CHECK(g_iExcrements == 0);
}

TEST_CASE_FIXTURE(Fixture, "Food: there are limits")
{
	const std::string traits = "Traits { Health = 100.0; }\n";
	SUBCASE("bales: 25")
	{
		for (int i = 0; i < 27; ++i)
			Create<jpog::AUnitFoodBale>("bale", "AUnitFoodBale;" + MODEL + traits, middle);
		Update(0.2f);
		CHECK(CountUnits("bale") == 25);
	}
	SUBCASE("cows: 15 that live, 20 in all")
	{
		std::vector<jpog::AUnitFoodCow*> cows;
		for (int i = 0; i < 17; ++i)
		{
			cows.push_back(&Create<jpog::AUnitFoodCow>("cow", "AUnitFoodCow;" + MODEL + traits, middle));
			cows.back()->SetVar(AActiveUnit::VAR_HEALTH, 100.0f);
		}
		CHECK(CountUnits("cow") == 17);
		CHECK(cows.back()->GetVar(AActiveUnit::VAR_HEALTH) == 100.0f);
		CHECK(cows[5]->GetVar(AActiveUnit::VAR_HEALTH) == 100.0f);
		cows.back()->HurtUnit(30.0f, static_cast<AUnit::UnitHurtType>(0), nullptr);
		CHECK(cows.back()->GetVar(AActiveUnit::VAR_HEALTH) == 70.0f);
		cows.back()->HurtUnit(-1.0f, static_cast<AUnit::UnitHurtType>(0), nullptr);
		CHECK(cows.back()->GetVar(AActiveUnit::VAR_HEALTH) == 0.0f);
	}
}

TEST_CASE_FIXTURE(Fixture, "AUnitWaypoint: stays where it is")
{
	auto& waypoint = Create<AUnitWaypoint>("waypoint", "AUnitWaypoint;" + MODEL, middle);
	Update(1.0f);
	CHECK(waypoint.GetSteerPointer()->GetPosition() == middle);
}

TEST_SUITE("AUnitTornado")
{
	const std::string TORNADO = "AUnitTornado;" + MODEL + "Flags { UnitFlags = 1048608; }\n";
	const std::string COW = "AUnitFoodCow;" + MODEL + "Flags { UnitFlags = 2097192; }\nTraits { Size = 6.0; }\n";

	TEST_CASE_FIXTURE(Fixture, "goes to a building and damages it")
	{
		AnimatedBuilding& building =
		    CreateBuilding("Flags { UnitFlags = 8224; }\nTraits { Health = 1000.0; }\nBuilding { NumComponents = 1; "
		                   "Component[0] { Type = ACommonBuildingComponent; "
		                   "} }\n",
		                   TVector3(0.0f, 0.0f, 1.0f), TVector3(100.0f, 0.0f, 64.0f));
		const auto getDistance = [&](AUnit& unit)
		{ return (building.GetSteerPointer()->GetPosition() - unit.GetSteerPointer()->GetPosition()).Magnitude(); };
		auto& tornado = Create<AUnitTornado>("tornado", TORNADO, TVector3(20.0f, 0.0f, 20.0f));
		const float distance = getDistance(tornado);
		const TVector3 start = tornado.GetSteerPointer()->GetPosition();
		const int health = building.GetCommonBuildingComponent()->GetHealth();
		Update(1.0f); // the first direction is that of z
		const TVector3 moved = tornado.GetSteerPointer()->GetPosition() - start;
		CHECK(moved.z == doctest::Approx(10.0f).epsilon(0.01));
		CHECK(building.GetCommonBuildingComponent()->GetHealth() == health);
		float closest = distance;
		for (int i = 0; i < 300; ++i)
		{
			Update(0.1f);
			closest = std::min(closest, getDistance(tornado));
			const TVector3 position = tornado.GetSteerPointer()->GetPosition();
			REQUIRE(position.x >= 0.0f);
			REQUIRE(position.x <= 127.0f);
			REQUIRE(position.z >= 0.0f);
			REQUIRE(position.z <= 127.0f);
		}
		CHECK(closest < 30.0f);
		CHECK(building.GetCommonBuildingComponent()->GetHealth() < health);
	}

	TEST_CASE_FIXTURE(Fixture, "picks up a cow, turns it and throws it away")
	{
		auto& cow = Create<jpog::AUnitFoodCow>("cow", COW, TVector3(70.0f, 0.0f, 64.0f));
		cow.SetVar(AActiveUnit::VAR_HEALTH, 100.0f);
		const TManagedPtr<AUnitProxy> proxy = jpog::GetUnitProxy(cow);
		auto& tornado = Create<AUnitTornado>("tornado", TORNADO, middle);
		Update(0.1f);
		CHECK(cow.IsHashExclude());
		CHECK_FALSE(cow.IsHashing());
		Update(5.0f);
		REQUIRE(Exists(proxy));
		const TVector3 offset = cow.GetSteerPointer()->GetPosition() - tornado.GetSteerPointer()->GetPosition();
		CHECK(offset.y < -8.0f); // half of the way up
		const float distance = std::sqrt(offset.x * offset.x + offset.z * offset.z);
		CHECK(distance > 2.0f); // 4 with 1.5 by chance
		CHECK(distance < 6.0f);
		CHECK(cow.GetVar(AActiveUnit::VAR_HEALTH) == 100.0f);
		Update(10.0f); // 9 to 13.5 seconds in all
		CHECK((!Exists(proxy) || cow.GetVar(AActiveUnit::VAR_HEALTH) == 0.0f));
		Update(10.0f);
		if (Exists(proxy))
			CHECK(cow.GetSteerPointer()->GetPosition().y == doctest::Approx(0.0f).epsilon(0.01));
	}

	TEST_CASE_FIXTURE(Fixture, "when it ends it lets go of everything")
	{
		auto& tornado = Create<AUnitTornado>("tornado", TORNADO, middle);
		std::vector<jpog::AUnitFoodCow*> cows;
		for (int i = 0; i < 6; ++i) // more than a layer
		{
			cows.push_back(
			    &Create<jpog::AUnitFoodCow>("cow", COW, TVector3(66.0f + static_cast<float>(i), 0.0f, 64.0f)));
			cows.back()->SetVar(AActiveUnit::VAR_HEALTH, 100.0f);
		}
		Update(2.0f);
		CHECK(cows[0]->GetVar(AActiveUnit::VAR_HEALTH) == 100.0f);
		tornado.HurtUnit(0.0f, static_cast<AUnit::UnitHurtType>(0), nullptr);
		for (const jpog::AUnitFoodCow* cow : cows)
			CHECK(cow->GetVar(AActiveUnit::VAR_HEALTH) == 0.0f);
		// It picks up nothing any more.
		auto& last = Create<jpog::AUnitFoodCow>("cow", COW, tornado.GetSteerPointer()->GetPosition());
		last.SetVar(AActiveUnit::VAR_HEALTH, 100.0f);
		Update(1.0f);
		CHECK_FALSE(last.IsHashExclude());
	}

	TEST_CASE_FIXTURE(Fixture, "breaks fences and roads and removes trees")
	{
		ASimJPTerrain& ground = terrain->Get();
		SUBCASE("a fence")
		{
			REQUIRE(Build(32.0f, 64.0f, 96.0f, 64.0f));
			Create<AUnitTornado>("tornado", TORNADO, TVector3(64.0f, 0.0f, 50.0f));
			Update(3.0f);
			int broken = 0;
			for (const auto& wall : WallManagerAccess::GetWalls(*walls))
				broken += static_cast<TestWall*>(wall->GetWallUnit())->m_iTimesBroken;
			CHECK(broken > 0);
		}
		SUBCASE("a tree")
		{
			for (unsigned int z = 50; z < 90; ++z)
				ground.SetUIFlags(64, z, ASimJPTerrain::s_uiPaleoTree);
			Create<AUnitTornado>("tornado", TORNADO, TVector3(64.0f, 0.0f, 50.0f));
			Update(2.0f);
			CHECK(ground.GetUIFlags(64, 60) == 0);
			CHECK(ground.GetUIFlags(64, 88) == ASimJPTerrain::s_uiPaleoTree);
		}
	}
}

TEST_CASE_FIXTURE(Fixture, "AUnitWall")
{
	const char* const SIZES[] = {"1", "2", "3"};
	for (int i = 0; i < 3 * WALLTYPE_COUNT_PER_SIZE; ++i)
	{
		const std::string name = AWallManager::sm_aszWallNames[i].GetString(0);
		REQUIRE(name.substr(2, 1) == SIZES[i / WALLTYPE_COUNT_PER_SIZE]);
		WriteUnit(folder, (name + ".ini").c_str(),
		          "Unit { Name = " + name +
		              "; TClass = AUnitWall; }\nTraits { Health = 1000.0; BuildCost = 100.0; }\n" +
		              "UnitSpecific { UnitsAllowed = 599; }\nAnimations { Model = " + name + "; }\n");
	}
	// The types were loaded before.
	walls->DestroyAllUnits();
	walls->Destroy();
	walls.reset();
	manager->DestroyAllUnits();
	manager.reset();
	manager = std::make_unique<AUnitManager>();
	UnitManagerAccess::CreateManagers(*manager);
	walls = std::make_unique<AWallManager>();
	ParkManagerAccess::SetWallManager(walls.get());
	REQUIRE(walls->Create());

	REQUIRE(Build(32.0f, 64.0f, 96.0f, 64.0f));
	const auto& sections = WallManagerAccess::GetWalls(*walls);
	const std::size_t count = sections.size();
	REQUIRE(count > 2);
	AWallUnitNode& section = *sections[1];
	auto* wall = dynamic_cast<jpog::AUnitWall*>(section.GetWallUnit());
	REQUIRE(wall != nullptr);
	CHECK(wall->GetVar(0) == 1000.0f);
	CHECK(wall->GetVar(5) == 1000.0f);
	CHECK(wall->GetTrait(TRAIT_HEALTH) == 1000.0f);
	CHECK_FALSE(wall->IsUnitDead());
	CHECK(wall->IsOrderAllowed_TestFence());
	CHECK_FALSE(wall->IsOrderAllowed_Maintenance()); // it is whole
	wall->SetVar(0, 500.0f);
	CHECK(wall->IsOrderAllowed_Maintenance());

	wall->BreakWall(middle, TVector3(0.0f, 0.0f, 1.0f));
	CHECK(sections.size() == count - 1);
}

namespace
{

struct VisitorField : Airfield
{
	VisitorField()
	{
		folder.Write("Data/Constant.ini",
		             ToBytes("FloatConstants { DiseasePeriodCheck = 1000000; VisitorCopterStartPositionDist = 30; "
		                     "VisitorCopterStartRandMargin = 0; }\n"));
		AConstants::Initialise();
		UnitManagerAccess::CreateManagers(*manager);
		UnitManagerAccess::CreateDiseaseManager(*manager);
		REQUIRE(steers.OnCreate());
		ParkManagerAccess::SetSteerManager(&steers);
	}
	~VisitorField()
	{
		manager->DestroyAllUnits();
		ParkManagerAccess::SetSteerManager(nullptr);
	}

	ASteerManager steers;
};

} // namespace

TEST_CASE("AUnitVisitorHelicopter: brings visitors and flies away")
{
	REQUIRE(&jpog::AUnitVisitorHelicopter::m_sClass != nullptr);
	VisitorField field;
	WriteUnit(
	    field.folder, "viscopt.ini",
	    "Unit { TClass = AUnitVisitorHelicopter; }\nAnimations { Model = copter; }\n"
	    "Flags { UnitFlags = 134234336; }\nTraits { Mass = 6000.0; Radius = 12.0; Speed = 30.0; NHRate = 1.5; Arrival "
	    "= 32.0; }\nUnitSpecific { UnitsAllowed = 20; FuelTankSize = 180; MaxPassengers = 2; MaxForceForwards = "
	    "300000; MaxForceRight = 300000; MaxForceUp = 50000; MaxForceDown = 50000; MaxAccelPosRot = 5; MaxAccelNegRot "
	    "= 5; RotationalDamping = 5; ElevateArrivalDistUp = 5; ElevateArrivalDistDown = 6; MaxSpeedUp = 15; "
	    "MaxSpeedDown = 15; CrossSectionalArea_Side = 800; CrossSectionalArea_Front = 150; CrossSectionalArea_Top = "
	    "500; DragCoeff_Side = 1.2; DragCoeff_Front = 0.2; DragCoeff_Top = 0.9; }\n");
	AnimatedBuilding& pad =
	    field.CreateBuilding("Building { Capacity = 3; NumComponents = 1;\nComponent[0] { Type = "
	                         "AHelipadEntranceComponent; MainDoorAnim = 0; }\n"
	                         "NumBuildingAnimations = 1; Anim[0] { Type = ADoorAnimation; Num = 2; } }\n",
	                         TVector3(0.0f, 0.0f, 1.0f), TVector3(64.0f, -4.0f, 64.0f));
	auto* entrance = static_cast<AHelipadEntranceComponent*>(pad.GetComponent(AHelipadEntranceComponent::m_sClass));
	entrance->InitiateArrival(3, 50);
	REQUIRE(field.manager->GetNumUnits("viscopt") == 1);
	jpog::AUnitVisitorHelicopter* helicopter = nullptr;
	for (AUnit* unit = field.manager->GetUnitList().Begin(); unit != field.manager->GetUnitList().End();
	     unit = unit->Next())
		if (auto* found = dynamic_cast<jpog::AUnitVisitorHelicopter*>(unit))
			helicopter = found;
	REQUIRE(helicopter != nullptr);
	const TManagedPtr<AUnitProxy> proxy = jpog::GetUnitProxy(*helicopter);
	const TVector3 target = pad.GetSteerPointer()->GetPosition();
	const auto getDistance = [&]
	{
		const TVector3 way = helicopter->GetSteerPointer()->GetPosition() - target;
		return std::sqrt(way.x * way.x + way.z * way.z);
	};
	CHECK(getDistance() > 20.0f);
	float closest = getDistance();
	for (int i = 0; i < 3000 && Exists(proxy); ++i)
	{
		UnitManagerAccess::Update(*field.manager, 0.1f);
		if (Exists(proxy))
			closest = std::min(closest, getDistance());
	}
	CHECK(closest < 2.0f);
	CHECK_FALSE(Exists(proxy));
}

TEST_CASE_FIXTURE(Fixture, "AUnitHatchery: needs the box with its power")
{
	ADNAManager dna;
	ParkManagerAccess::SetDNAManager(&dna);
	constexpr auto BY_BULLET = static_cast<AUnit::UnitHurtType>(3);
	SkeletonOptions skeleton;
	skeleton.boneNames[1] = "bld_loc4";
	folder.Write("Data/Models/hatchery.tmd", MakeModel(MakeSkeleton(skeleton)));
	WriteUnit(
	    folder, "hatchpwr.ini",
	    "Unit { TClass = AUnitHatcheryPowerBox; FootprintX = 1; FootprintY = 1; }\n"
	    "Animations { Model = tower; }\nTraits { Health = 100.0; }\n"
	    "Building { BuildingType = slave; NumComponents = 1; Component[0] { Type = ACommonBuildingComponent; } }\n");
	auto& hatchery =
	    Create<AUnitHatchery>("hatchery",
	                          "AUnitHatchery; FootprintX = 4; FootprintY = 4; }\nAnimations { Model = hatchery; }\n"
	                          "Traits { Health = 100.0; }\nBuilding { NumComponents = 2; "
	                          "Component[0] { Type = ACommonBuildingComponent; } "
	                          "Component[1] { Type = AHatcheryComponent; } }\n",
	                          middle);
	REQUIRE(CountUnits("hatchpwr") == 1);
	AUnitHatcheryPowerBox* box = nullptr;
	for (AUnit* unit = manager->GetUnitList().Begin(); unit != manager->GetUnitList().End(); unit = unit->Next())
		if (auto* found = dynamic_cast<AUnitHatcheryPowerBox*>(unit))
			box = found;
	REQUIRE(box != nullptr);
	CHECK(box->GetMasterBuilding() == &hatchery);
	AUnit& unit = *box;
	const int health = box->GetCommonBuildingComponent()->GetHealth();
	unit.HurtUnit(1000.0f, static_cast<AUnit::UnitHurtType>(0), nullptr);
	CHECK(box->GetCommonBuildingComponent()->GetHealth() == health);
	unit.HurtUnit(1000.0f, BY_BULLET, nullptr);
	CHECK(box->GetCommonBuildingComponent()->GetHealth() == 0);
	CHECK_FALSE(static_cast<AHatcheryComponent*>(hatchery.GetComponentExactly(AHatcheryComponent::m_sClass))
	                ->IsDinoProductionEnabled());
	manager->DestroyAllUnits();
	ParkManagerAccess::SetDNAManager(nullptr);
}

#endif
