// The units of Units.dll with the game's own files: each type can be made, lives for a while and goes again.

#include "game/AActualStaffController.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/OriginalUnits.h"
#include "game/units/AUnitBalloon.h"
#include "game/units/AUnitBalloonRide.h"
#include "game/units/AUnitCleaner.h"
#include "game/units/AUnitHatchery.h"
#include "game/units/AUnitInvisBeacon.h"
#include "game/units/AUnitJeep.h"
#include "game/units/AUnitRanger.h"
#include "game/units/AUnitRangerHelicopter.h"
#include "game/units/AUnitTornado.h"
#include "game/units/AUnitWall.h"
#include "game/units/AUnitWaypoint.h"
#include "game/units/Buildings.h"
#include "game/units/Dinosaurs.h"
#include "game/units/Items.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace jpog::test;
using Toshi::TClass;
using Toshi::TVector3;

#if JPOG_TEST_TERRAIN

namespace
{

// The classes are found by their names, so something has to refer to them.
const TClass* const CLASSES[] = {
    &jpog::AUnitTRex::m_sClass,  &jpog::AUnitCleaner::m_sClass, &jpog::AUnitRangerHelicopter::m_sClass,
    &jpog::AUnitWall::m_sClass,  &jpog::AUnitKiosk::m_sClass,   &jpog::AUnitVisitor::m_sClass,
    &AUnitBalloon::m_sClass,     &AUnitBalloonRide::m_sClass,   &AUnitHatchery::m_sClass,
    &AUnitInvisBeacon::m_sClass, &AUnitJeep::m_sClass,          &AUnitRanger::m_sClass,
    &AUnitTornado::m_sClass,     &AUnitWaypoint::m_sClass};

} // namespace

TEST_CASE("Units: each type of the game")
{
	if (!OriginalUnits::IsAvailable())
	{
		MESSAGE("skipped: no original game");
		return;
	}
	for (const TClass* type : CLASSES)
		REQUIRE(type != nullptr);
	OriginalUnits park;
	for (const auto& file : std::filesystem::directory_iterator(OriginalUnits::GetFolder() / "Data/Units"))
	{
		if (file.path().extension() != ".ini")
			continue;
		const std::string name = file.path().stem().string();
		CAPTURE(name);
		AUnitFactoryUnitType* type = park.manager->GetUnitType(name.c_str());
		REQUIRE(type != nullptr);
		// Some files are left over from classes or models that the game doesn't have.
		Toshi::TPCString model;
		if (type->GetTClass() == nullptr ||
		    (type->GetUnitAttribute(model, "Model", "Animations") &&
		     !std::filesystem::exists(OriginalUnits::GetFolder() / "Data/Models" /
		                              (std::string(model.GetCString().GetString(0)) + ".tmd"))))
			continue;
		// The models of these have an older format, which the original can't load either (docs/formats/README.md).
		if (name == "HuntPlat" || name == "STurret")
			continue;
		if (name == "rgrcopt") // needs its depot
			continue;
		AUnit* unit = park.manager->CreateUnit(name.c_str(), TVector3(64.0f, 0.0f, 64.0f), TVector3(1.0f, 0.0f, 0.0f));
		if (!unit)
		{
			FAIL_CHECK("none");
			continue;
		}
		park.Update(5.0f);
		park.manager->DestroyAllUnits();
	}
}

TEST_SUITE("Units of the game")
{
	TEST_CASE("dinosaurs live")
	{
		if (!OriginalUnits::IsAvailable())
			return;
		OriginalUnits park;
		const char* const names[] = {"TRex",    "Raptor", "Spino", "Dilopho", "Acro", "Brach",  "Steg",
		                             "Tricera", "Galli",  "Pachy", "Para",    "Anky", "Homalo", "Goat"};
		std::vector<Toshi::TManagedPtr<AUnitProxy>> units;
		float x = 24.0f;
		for (const char* name : names)
		{
			auto& unit = park.Create<AActiveUnit>(name, TVector3(x, 0.0f, 64.0f));
			CHECK(unit.GetBehaviour() != nullptr);
			units.push_back(jpog::GetUnitProxy(unit));
			x += 6.0f;
		}
		park.Update(120.0f);
		int moved = 0;
		x = 24.0f;
		for (const auto& proxy : units)
		{
			if (AUnit* unit = AUnit::GetUnitFromProxy(proxy))
			{
				const TVector3 position = unit->GetSteerPointer()->GetPosition();
				CHECK(position.x == position.x); // not NaN
				moved += (position - TVector3(x, 0.0f, 64.0f)).Magnitude() > 1.0f;
			}
			x += 6.0f;
		}
		CHECK(moved > 5);
	}

	TEST_CASE("a tornado in a park with a road, people and dinosaurs")
	{
		if (!OriginalUnits::IsAvailable())
			return;
		OriginalUnits park;
		park.network->CreateRoad(Toshi::TVector2(20.0f, 76.0f), Toshi::TVector2(108.0f, 76.0f));
		REQUIRE(park.network->GetRoadPoint(68, 76) != nullptr);
		park.Create<jpog::AUnitKiosk>("Kiosk", TVector3(64.0f, 0.0f, 88.0f));
		for (int i = 0; i < 8; ++i)
			park.Create<AUnit>("Galli", TVector3(40.0f + 6.0f * static_cast<float>(i), 0.0f, 50.0f));
		park.Create<AUnit>("TRex", TVector3(64.0f, 0.0f, 58.0f));
		auto& tornado = park.Create<AUnitTornado>("Tornado", TVector3(64.0f, 0.0f, 40.0f));
		const auto proxy = jpog::GetUnitProxy(tornado);
		park.Update(40.0f);
		REQUIRE(AUnit::GetUnitFromProxy(proxy) != nullptr);
		tornado.HurtUnit(0.0f, static_cast<AUnit::UnitHurtType>(0), nullptr);
		park.Update(20.0f);
		park.manager->DestroyUnit(&tornado);
		park.Update(1.0f);
		CHECK(AUnit::GetUnitFromProxy(proxy) == nullptr);
	}

	TEST_CASE("cleaners")
	{
		if (!OriginalUnits::IsAvailable())
			return;
		OriginalUnits park;
		park.network->CreateRoad(Toshi::TVector2(20.0f, 76.0f), Toshi::TVector2(108.0f, 76.0f));
		SUBCASE("one without a depot walks to the next crossing, asks for a task and dies")
		{
			auto& cleaner = park.Create<jpog::AUnitCleaner>("Cleaner", TVector3(68.0f, 0.0f, 76.0f));
			CHECK_FALSE(cleaner.IsUnitDead());
			park.Update(30.0f);
			CHECK(cleaner.IsUnitDead());
		}
		SUBCASE("one is hired, flees from a dinosaur and is fired")
		{
			auto& depot = park.Create<jpog::AUnitMaintenanceDepot>("MaintDep", TVector3(64.0f, 0.0f, 92.0f));
			auto* staff = static_cast<AActualStaffController*>(depot.GetComponent(AActualStaffController::m_sClass));
			REQUIRE(staff != nullptr);
			while (staff->GetNumStaff() == 0)
				staff->StaffHire();
			auto* cleaner = dynamic_cast<jpog::AUnitCleaner*>(staff->GetStaff(0));
			REQUIRE(cleaner != nullptr);
			park.Update(60.0f);
			REQUIRE(staff->GetStaff(0) == cleaner);
			CHECK_FALSE(cleaner->IsUnitDead());

			park.Create<AActiveUnit>("Raptor", cleaner->GetSteerPointer()->GetPosition() + TVector3(10.0f, 0.0f, 0.0f));
			park.Update(5.0f);
			const int numStaff = staff->GetNumStaff();
			if (numStaff > 0)
			{
				staff->StaffFire(0);
				CHECK(staff->GetNumStaff() == numStaff - 1);
			}
			park.Update(30.0f);
		}
	}

	TEST_CASE("the ranger depot's helicopter and the hatchery's power box")
	{
		if (!OriginalUnits::IsAvailable())
			return;
		OriginalUnits park;
		park.network->CreateRoad(Toshi::TVector2(20.0f, 76.0f), Toshi::TVector2(108.0f, 76.0f));
		park.Create<jpog::AUnitRangerDepot>("rangerdp", TVector3(40.0f, 0.0f, 92.0f));
		park.Create<AUnitHatchery>("Hatchery", TVector3(84.0f, 0.0f, 98.0f));
		CHECK(park.manager->GetNumUnits("hatchpwr") == 1);
		park.Update(60.0f);
		CHECK(park.manager->GetNumUnits("rgrcopt") == 1);
		for (AUnit* unit = park.manager->GetUnitList().Begin(); unit != park.manager->GetUnitList().End();
		     unit = unit->Next())
		{
			if (auto* helicopter = dynamic_cast<jpog::AUnitRangerHelicopter*>(unit))
				helicopter->CmdFlyTo(TVector3(100.0f, 0.0f, 30.0f), 0.0f);
		}
		park.Update(30.0f);
		CHECK(park.manager->GetNumUnits("rgrcopt") == 1);
	}
}

#endif
