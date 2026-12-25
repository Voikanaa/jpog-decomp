#include "game/AActualStaffController.h"
#include "game/ALocator.h"
#include "game/AServiceTarget.h"
#include "game/AUnitOrders.h"
#include "game/AUnitProxy.h"
#include "game/Airfield.h"
#include "game/Ground.h"
#include "game/OriginalSaves.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/APerlinNoise.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"

#include <cmath>
#include <doctest/doctest.h>
#include <limits>
#include <string>
#include <vector>

using jpog::test::Airfield;
using jpog::test::CRUISE;
using jpog::test::g_aChannels;
using jpog::test::g_eWeather;
using jpog::test::g_oRangers;
using jpog::test::TestHelicopter;
using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr int USER_CONTROL = 2;
constexpr int RETURNING = 4;
constexpr int AT_DEPOT = 5;
constexpr int READY = 28;

constexpr int SOUND_OUTSIDE = 0x2DA;
constexpr int SOUND_INSIDE = 0x2DB;

struct HelicopterField : Airfield
{
	// One that waits for the player, so that it doesn't need a depot.
	TestHelicopter& CreateControlled(const TVector3& position = TVector3(20.0f, CRUISE, 64.0f))
	{
		TestHelicopter& unit = Create(position);
		unit.SetState(USER_CONTROL);
		unit.SetBusyFlag();
		return unit;
	}

	// The helicopter of a new ranger station.
	TestHelicopter& CreateStation()
	{
		station = &CreateBuilding("Building { Capacity = 3; NumComponents = 1;\n"
		                          "Component[0] { Type = AActualStaffController; MinStaff = 1; MaxStaff = 2; "
		                          "Wages = 1; ControllerType = 1; } }\n",
		                          TVector3(0.0f, 0.0f, 1.0f), TVector3(80.0f, -4.0f, 80.0f));
		station->GetSteer().SetPosition(TVector3(80.0f, -4.0f, 80.0f));
		auto* depot = static_cast<AActualStaffController*>(station->GetComponent(AActualStaffController::m_sClass));
		REQUIRE(depot);
		REQUIRE(depot->GetStaff(0));
		return static_cast<TestHelicopter&>(*depot->GetStaff(0));
	}

	static void SetWeather(AWeatherManager::WEATHERTYPE weather)
	{
		g_eWeather = weather;
		AWeatherManager& manager = *AParkManager::GetWeatherManager();
		AWeatherManager::AWeatherChangedEvent event = {weather, 20.0f};
		manager.GetWeatherChangeEmitter().Throw(&event);
	}

	static int CountSounds(int sound)
	{
		int count = 0;
		for (const auto& [channel, played] : g_aChannels)
			count += played.sound == sound;
		return count;
	}

	AnimatedBuilding* station = nullptr;
};

float GetFuelStatistic(const AUnit& unit)
{
	AUnit::Statistic statistic = static_cast<AUnit::Statistic>(0);
	float value = -1.0f;
	unsigned int count = 0;
	unit.GetStats(&statistic, &value, &count, 1);
	CHECK(static_cast<int>(statistic) == 9);
	return value;
}

TVector3 GetPlace(TestHelicopter& unit)
{
	TVector3 place;
	unit.GetAnimatableObject()->GetTranslateDirect(place);
	return place;
}

Toshi::TQuaternion GetRotation(TestHelicopter& unit)
{
	return unit.GetAnimatableObject()->GetModelInstance()->GetSequence()->GetTransformObject()->GetQuat();
}

TVector3 GetRotor(TestHelicopter& unit)
{
	TVector3 rotor;
	unit.GetAnimatableObject()->GetLocatorSet()->GetLocator("Bone03")->GetTranslate(rotor);
	return rotor;
}

} // namespace

TEST_SUITE("AUnitHelicopter" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("fuel")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateControlled();
		CHECK_FALSE(unit.IsInfiniteFuel());
		CHECK(unit.GetFuelTankSize() == 180.0f);
		CHECK(unit.GetFuelRemaining() == 180.0f);
		CHECK(GetFuelStatistic(unit) == 1.0f);
		unit.Imp_UpdateControl(45.0f);
		CHECK(unit.GetFuelRemaining() == 135.0f);
		CHECK(GetFuelStatistic(unit) == 0.75f);
		field.SetWeather(AWeatherManager::WEATHER_HEAT);
		unit.Imp_UpdateControl(10.0f);
		CHECK(unit.GetFuelRemaining() == 115.0f); // twice as much

		CHECK(unit.RefillTank(25.0f) == 25.0f);
		CHECK(unit.RefillTank(100.0f) == 40.0f); // full
		unit.SetFuel(10.0f);
		CHECK(unit.RefillTank(-1.0f) == 170.0f);

		unit.SetFuel(0.0f);
		CHECK(unit.IsFuelUsedUp());
		CHECK(GetFuelStatistic(unit) == 0.0f);
		unit.SetFuelTankSize(-1.0f);
		CHECK(unit.IsInfiniteFuel());
		CHECK_FALSE(unit.IsFuelUsedUp());
		CHECK(unit.GetFuelTankSize() == std::numeric_limits<float>::max());
		CHECK(GetFuelStatistic(unit) == 1.0f);
		CHECK(unit.RefillTank(-1.0f) == 0.0f);
		unit.SetDefaultFuelTankSize();
		CHECK(unit.GetFuelTankSize() == 180.0f);
		unit.SetUpgradeEnable(ARangerControllerList::UPGRADE_HEAVY_DUTY_BATTERY, true);
		CHECK(unit.GetFuelTankSize() == 270.0f);
		unit.SetUpgradeEnable(ARangerControllerList::UPGRADE_HEAVY_DUTY_BATTERY, false);
		CHECK(unit.GetFuelTankSize() == 180.0f);
		unit.SetFuelTankSize(0.0f);
		CHECK(GetFuelStatistic(unit) == 0.0f);
	}

	TEST_CASE("the height and the kind of unit")
	{
		HelicopterField field;
		TestHelicopter& unit = field.Create(TVector3(20.0f, 0.0f, 64.0f));
		unit.AUnitHelicopter::InitialiseUnit(TVector3(30.0f, 0.0f, 40.0f), TVector3(0.0f, 0.0f, 1.0f));
		CHECK(unit.GetSteer().GetPosition() == TVector3(30.0f, CRUISE, 40.0f));
		CHECK_FALSE(unit.IsUnitDead());
		CHECK(unit.GetMusterRange() == 70.0f);
		CHECK(unit.IsHashing()); // its steering turned it on again
	}

	TEST_CASE("arriving on the island")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateStation();
		CHECK(unit.HasArrivedAtIsland());
		CHECK(field.CountSounds(SOUND_OUTSIDE) == 1);
		unit.CmdIslandArrival(5.0f);
		CHECK_FALSE(unit.HasArrivedAtIsland());
		CHECK_FALSE(unit.IsSelectable());
		CHECK_FALSE(unit.IsAesthetics());
		CHECK_FALSE(unit.GetAnimatableObject()->IsVisible());
		CHECK(field.CountSounds(SOUND_OUTSIDE) == 0);
		CHECK(unit.GetThought() == 20);
		CHECK_FALSE(unit.IsIdle());
		unit.Imp_UpdateControl(3.0f);
		CHECK_FALSE(unit.HasArrivedAtIsland());
		unit.Imp_UpdateControl(3.0f);
		CHECK(unit.HasArrivedAtIsland());
		CHECK(unit.IsSelectable());
		CHECK(unit.IsAesthetics());
		CHECK(unit.GetAnimatableObject()->IsVisible());
		CHECK(field.CountSounds(SOUND_OUTSIDE) == 1);
	}

	TEST_CASE("passengers")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateControlled();
		TestHelicopter& visitor = field.Create(TVector3(40.0f, CRUISE, 40.0f), "viscopt");
		TestHelicopter& cargo = field.Create(TVector3(50.0f, CRUISE, 50.0f), "other");
		TestHelicopter& third = field.Create(TVector3(60.0f, CRUISE, 60.0f), "other");
		visitor.SetVisitor();
		CHECK(unit.GetMaxPassengerCount() == 2);
		CHECK_FALSE(unit.AddPassenger(nullptr));
		CHECK(unit.AddPassenger(jpog::GetUnitProxy(visitor)));
		CHECK(unit.AddPassenger(jpog::GetUnitProxy(cargo)));
		CHECK_FALSE(unit.AddPassenger(jpog::GetUnitProxy(third)));
		CHECK(unit.GetPassengerCount() == 2);
		CHECK_FALSE(visitor.GetAnimatableObject()->IsVisible());
		CHECK_FALSE(visitor.IsMovement());
		CHECK(cargo.IsMovement());

		unit.UpdatePassengers();
		CHECK(visitor.GetSteer().GetPosition() == unit.GetSteer().GetPosition());
		CHECK(cargo.GetSteer().GetPosition().x == 50.0f); // only visitors
		unit.RemovePassenger(jpog::GetUnitProxy(third));  // not in it
		CHECK(unit.GetPassengerCount() == 2);
		unit.RemovePassenger(jpog::GetUnitProxy(visitor));
		REQUIRE(unit.GetPassengerCount() == 1);
		CHECK(AUnit::GetUnitFromProxy(unit.GetPassenger(0)) == &cargo);

		// They leave the park with it.
		field.manager->DestroyUnit(&unit);
		field.manager->ForceRemoveDyingUnits();
		CHECK(field.manager->GetNumUnits("rgrcopt") == 0);
		CHECK(field.manager->GetNumUnits("viscopt") == 1);
		CHECK(field.manager->GetNumUnits("other") == 1); // the cargo is gone
	}

	TEST_CASE("sounds")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateControlled(TVector3(30.0f, CRUISE, 50.0f));
		float unused = 0.0f;
		float rotorSpeed = 0.0f;
		unit.GetCopterSteer().GetAestheticData(unused, unused, unused, rotorSpeed);
		unit.Imp_UpdateAesthetics(0.1f);
		const jpog::test::TestSound& outside = g_aChannels.at(unit.GetOutsideSound());
		CHECK(outside.sound == SOUND_OUTSIDE);
		CHECK(outside.pitch == 0.5f + 0.5f * rotorSpeed);
		CHECK(outside.volume == 0.25f + 0.75f * rotorSpeed);
		CHECK(outside.position == TVector3(30.0f, CRUISE, 50.0f));

		unit.SetInCopterView(true);
		CHECK(unit.GetOutsideSound() == -1);
		CHECK(field.CountSounds(SOUND_OUTSIDE) == 0);
		unit.Imp_UpdateAesthetics(0.1f);
		CHECK(g_aChannels.at(unit.GetInsideSound()).sound == SOUND_INSIDE);
		CHECK(g_aChannels.at(unit.GetInsideSound()).pitch == 0.5f + 0.5f * rotorSpeed);
		unit.SetInCopterView(false);
		CHECK(unit.GetInsideSound() == -1);
		CHECK(field.CountSounds(SOUND_INSIDE) == 0);
		CHECK(field.CountSounds(SOUND_OUTSIDE) == 1);
		field.manager->DestroyUnit(&unit);
		field.manager->ForceRemoveDyingUnits();
		CHECK(field.CountSounds(SOUND_OUTSIDE) == 0);
	}

	TEST_CASE("the model")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateControlled(TVector3(20.0f, CRUISE, 64.0f));
		AHelicopterSteer& steer = unit.GetCopterSteer();
		unit.Imp_UpdateAesthetics(0.1f);
		// Level and without wind the model is where the helicopter is.
		CHECK((GetPlace(unit) - steer.GetPosition()).Magnitude() < 0.001f);
		unit.GetAnimatableObject()->SetRender(true, false);
		const TVector3 rotor = GetRotor(unit) - steer.GetPosition();
		CHECK(rotor.Magnitude() > 0.5f);
		const Toshi::TQuaternion level = GetRotation(unit);

		// When it flies the model tilts, but the rotor stays where it is.
		steer.Command_FlyTo(TVector3(110.0f, 0.0f, 64.0f), 0.0f);
		for (int i = 0; i < 20; ++i)
			steer.Update(0.1f);
		unit.Imp_UpdateAesthetics(0.1f);
		unit.GetAnimatableObject()->SetRender(true, false);
		const Toshi::TQuaternion tilted = GetRotation(unit);
		CHECK(std::abs(tilted.x - level.x) + std::abs(tilted.y - level.y) + std::abs(tilted.z - level.z) +
		          std::abs(tilted.w - level.w) >
		      0.01f);
		CHECK((GetRotor(unit) - steer.GetPosition() - rotor).Magnitude() < 0.05f);
	}

	TEST_CASE("swaying in the wind")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateControlled();
		jpog::test::g_fWind = 0.5f;
		field.SetWeather(AWeatherManager::WEATHER_TORNADO);
		unit.Imp_UpdateAesthetics(0.25f);
		CHECK(unit.m_vNoisePosition == Toshi::TVector2(10.0f, 7.5f));
		APerlinNoise& noise = jpog::GetNoiseTexture();
		const float side = (noise.GetCurSectionTextureValue(10.0f, 0.0f) - 0.5f) * (TMath::PI / 5.0f * 0.5f);
		const float up = (noise.GetCurSectionTextureValue(0.0f, 7.5f) - 0.5f) * 0.5f;
		unit.Imp_UpdateAesthetics(0.25f);
		CHECK(unit.m_vSway == Toshi::TVector2(side, up));
		CHECK(GetPlace(unit).y != unit.GetSteer().GetPosition().y);
	}

	TEST_CASE("the original's saves")
	{
		if (!std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands"))
			return;
		HelicopterField field;
		TestHelicopter& unit = field.Create(TVector3(20.0f, CRUISE, 64.0f));
		Toshi::TPCString name;
		unsigned int id = 0;
		CHECK(jpog::test::CheckOriginalSaves(
		          "Unit",
		          [&](ASaveData& data)
		          {
			          data.GetValue("Name", name);
			          data.GetValue("UnitUID", id);
			          unit.Deserialise(data);
			          unit.ForgetShooter();
		          },
		          [&](ASaveData& data)
		          {
			          data.PutValue("Name", name);
			          data.PutValue("UnitUID", id);
			          unit.Serialise(data);
		          },
		          "UnitPtr|SoundChannel|ServiceTargetId", "$^", "Name = rgrcopt;", "DefaultItemCount") > 0);
		CHECK(unit.GetItemCount(AUnitHelicopterCommon::ITEM_LURE_HERBIVORE) == 5);
	}
}

TEST_SUITE("AUnitHelicopterCommon" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("at the depot")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateStation();
		CHECK(unit.GetDepot() == field.station);
		CHECK(unit.GetState() == RETURNING);
		CHECK(unit.GetThought() == 4);
		CHECK(unit.IsIdle());
		for (int i = 0; i < 600 && unit.GetState() == RETURNING; ++i)
		{
			unit.GetSteer().Update(0.1f);
			unit.Imp_UpdateControl(0.1f);
		}
		REQUIRE(unit.GetState() == AT_DEPOT);

		// Not while it is broken.
		unit.SetFuel(90.0f);
		unit.SetItemCount(AUnitHelicopterCommon::ITEM_LURE_HERBIVORE, 1);
		CHECK(unit.GetThought() == 7);
		unit.SetDepotNeedsMaintenance(true);
		CHECK(unit.GetThought() == 21);
		CHECK_FALSE(unit.IsIdle());
		CHECK_FALSE(unit.IsOrderAllowed_FlyControlOrder());
		unit.Imp_UpdateControl(1.0f);
		CHECK(unit.GetFuelRemaining() == 90.0f);
		unit.SetDepotNeedsMaintenance(false);

		// The tank is full in 5 seconds.
		unit.Imp_UpdateControl(1.0f);
		CHECK(unit.GetFuelRemaining() == 126.0f);
		CHECK(unit.GetItemCount(AUnitHelicopterCommon::ITEM_LURE_HERBIVORE) == 5);
		TestHelicopter& passenger = field.Create(TVector3(40.0f, CRUISE, 40.0f), "viscopt");
		unit.AddPassenger(jpog::GetUnitProxy(passenger));
		unit.SetFuel(180.0f);
		CHECK(unit.GetThought() == 22);
		unit.Imp_UpdateControl(1.0f);
		CHECK(unit.GetPassengerCount() == 0);
		CHECK(passenger.IsDying());
		CHECK(unit.GetState() == READY);
		CHECK(unit.GetThought() == 5);
	}

	TEST_CASE("control by the player")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateStation();
		static std::vector<int> events;
		events.clear();
		Toshi::TListener<TestHelicopter, AUnitHelicopterCommon, AUnitHelicopterCommon::MiniGameEvent> listener;
		listener.Connect(
		    &unit.m_oMiniGameEmitter, &unit,
		    [](TestHelicopter*, AUnitHelicopterCommon*, AUnitHelicopterCommon::MiniGameEvent* event)
		    {
			    events.push_back(event->m_eState);
			    return true;
		    },
		    0);
		CHECK_FALSE(unit.UserHasControl());
		CHECK(unit.CmdRequestUserControl());
		CHECK(unit.UserHasControl());
		CHECK(unit.IsBusy());
		CHECK_FALSE(unit.IsIdle());
		CHECK(unit.CmdRequestUserControl()); // it is already
		unit.Imp_UpdateControl(0.1f);
		CHECK(events.empty());
		unit.SetFuel(0.0f);
		unit.Imp_UpdateControl(0.1f);
		CHECK(events == std::vector<int>{4});
		CHECK_FALSE(unit.UserHasControl());
		CHECK_FALSE(unit.CmdRequestUserControl()); // without fuel

		// The way back, and why.
		unit.Imp_UpdateControl(0.1f);
		CHECK(unit.GetState() == RETURNING);
		CHECK(unit.GetThought() == 2);
		CHECK(unit.IsBusy());
		CHECK(field.CountSounds(0x261) == 1);
		unit.ClearBusyFlag();

		// A mini game tells how it goes on.
		unit.RefillTank(-1.0f);
		events.clear();
		unit.CmdMiniGameLand(*field.station);
		CHECK(unit.GetState() == 26);
		unit.UnclaimTask();
		CHECK(events == std::vector<int>{2});
		unit.UnclaimTask(); // only once
		unit.CmdMiniGameLand(*field.station);
		unit.TaskCompleted();
		unit.CmdMiniGameLand(*field.station);
		unit.TaskInvalid();
		CHECK(events == std::vector<int>{2, 1, 2});
		unit.CmdMiniGameLand(*field.station);
		unit.NotifyMiniGameFinished();
		CHECK(events == std::vector<int>{2, 1, 2, 2});

		while (!unit.GetSteer().HasArrived())
			unit.GetSteer().Update(0.1f);
		unit.SetState(27);
		unit.SetFuel(90.0f);
		unit.Imp_UpdateControl(1.0f);
		CHECK(unit.IsMiniGameRefueling());
		CHECK_FALSE(unit.IsMiniGameRefuelingFinished());
		unit.SetFuel(180.0f);
		unit.Imp_UpdateControl(1.0f);
		CHECK_FALSE(unit.IsMiniGameRefueling());
		CHECK(unit.IsMiniGameRefuelingFinished());
	}

	TEST_CASE("bad weather")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateStation();
		unit.GetSteer().SetPosition(TVector3(20.0f, CRUISE, 20.0f));
		unit.CmdHover();
		unit.UnclaimTask();
		field.SetWeather(AWeatherManager::WEATHER_NORMAL);
		g_aChannels.clear();
		field.SetWeather(AWeatherManager::WEATHER_LIGHT_RAIN);
		CHECK(unit.GetSteer().GetSpeedModifier() == 0.5f);
		CHECK(field.CountSounds(0x262) == 1);
		field.SetWeather(AWeatherManager::WEATHER_LIGHT_RAIN);
		CHECK(field.CountSounds(0x262) == 1); // only once
		CHECK(unit.IsIdle());
		field.SetWeather(AWeatherManager::WEATHER_HEAVY_RAIN);
		CHECK_FALSE(unit.IsIdle());
		unit.Imp_UpdateControl(0.1f);
		CHECK(unit.GetState() == RETURNING);
		CHECK(unit.GetThought() == 3);
		CHECK(field.CountSounds(0x263) == 1);
		unit.ClearBusyFlag();

		// With the upgrade only the worst weather is too bad.
		g_oRangers.SetUpgrade(ARangerControllerList::UPGRADE_GYRO_STABILISER, true);
		CHECK(unit.GetSteer().GetSpeedModifier() == 1.0f);
		CHECK(unit.GetThought() == 4);
		CHECK(unit.IsIdle());
		field.SetWeather(AWeatherManager::WEATHER_TORNADO);
		CHECK(unit.GetSteer().GetSpeedModifier() == 0.5f);
		CHECK_FALSE(unit.IsIdle());
		field.SetWeather(AWeatherManager::WEATHER_NORMAL);
		CHECK(unit.GetSteer().GetSpeedModifier() == 1.0f);
		CHECK(unit.IsIdle());
		g_oRangers.SetUpgrade(ARangerControllerList::UPGRADE_GYRO_STABILISER, false);
	}

	TEST_CASE("tasks")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateStation();
		TestHelicopter& other = field.Create(TVector3(64.0f, CRUISE, 64.0f), "other");
		auto* target = new AServiceTarget(&other, AServiceTarget::TARGET_CLEAN, 1, 1);
		g_oRangers.AddServiceTarget(target);
		target->Claim();
		unit.m_pServiceTarget = target;
		CHECK(unit.GetCurrentServiceTarget() == target);
		unit.SetBusyFlag();
		unit.ClearTask(); // it is busy
		CHECK(unit.GetCurrentServiceTarget() == target);
		unit.ClearBusyFlag();
		unit.ClearTask();
		CHECK(unit.GetCurrentServiceTarget() == nullptr);
		CHECK_FALSE(target->IsClaimed());
		CHECK(unit.GetState() == 0);
		unit.m_pServiceTarget = target;
		unit.TaskCompleted();
		CHECK(g_oRangers.NumTargetsRemaining() == 0);

		// Without anything to do it goes home.
		CHECK_FALSE(unit.AssignTask(nullptr));
		CHECK(unit.GetState() == RETURNING);
		unit.OrdersBroken();
		CHECK(unit.GetState() == 0);

		const int thoughts[] = {0,  20, 0,  1,  4, 5, 8, 9, 10, 11, 12, 12, 12, 13, 14,
		                        15, 16, 17, 18, 0, 0, 0, 0, 19, 0,  0,  0,  0,  5};
		for (int state = 0; state <= READY; ++state)
		{
			CAPTURE(state);
			unit.SetState(state);
			CHECK(unit.GetThought() == thoughts[state]);
		}
	}

	TEST_CASE("the shooter")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateControlled();
		TestHelicopter& shooter = field.Create(TVector3(64.0f, CRUISE, 64.0f), "other");
		unit.AttachShooterUnit(nullptr, "Bone03");
		CHECK(unit.DetachShooterUnit() == nullptr);
		unit.AttachShooterUnit(&shooter, "Bone03");
		unit.Imp_UpdateControl(0.1f);
		CHECK(shooter.GetSteer().GetPosition() == unit.GetSteer().GetPosition());
		// To the side of the helicopter, which looks along x.
		CHECK(std::abs(shooter.GetSteer().GetFacingDir().x) < 0.001f);
		CHECK(std::abs(shooter.GetSteer().GetFacingDir().z) == doctest::Approx(1.0f));
		CHECK(unit.DetachShooterUnit() == &shooter);
		CHECK(shooter.IsHashing());
		unit.AttachShooterUnit(&shooter, "Bone03");
		field.manager->DestroyUnit(&unit);
		field.manager->ForceRemoveDyingUnits();
		CHECK(field.manager->GetNumUnits("other") == 0);
	}

	TEST_CASE("items and orders")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateControlled();
		constexpr auto HERBIVORE = AUnitHelicopterCommon::ITEM_LURE_HERBIVORE;
		constexpr auto CARNIVORE = AUnitHelicopterCommon::ITEM_LURE_CARNIVORE;
		CHECK(unit.GetItemCount(HERBIVORE) == 5);
		CHECK(unit.GetItemCount(CARNIVORE) == 4);
		CHECK(unit.GetItemCount(static_cast<AUnitHelicopterCommon::ItemType>(0)) == -1);
		unit.SetItemCount(HERBIVORE, 2);
		unit.SetDefaultItemCount(HERBIVORE, 5); // no change
		CHECK(unit.GetItemCount(HERBIVORE) == 2);
		unit.SetDefaultItemCount(HERBIVORE, 7);
		CHECK(unit.GetItemCount(HERBIVORE) == 7);
		CHECK(unit.GetDefaultItemCount(HERBIVORE) == 7);

		CHECK(unit.GetOrders() == AUnitHelicopterCommon::StaticGetOrders());
		CHECK(unit.IsOrderAllowed_Info());
		CHECK_FALSE(unit.IsOrderAllowed_JumpToRangerDepot());
		CHECK_FALSE(unit.IsOrderAllowed_JumpToDinoVetDepot());
		CHECK_FALSE(unit.ExecuteOrder_FlyControlOrder());
		CHECK_FALSE(unit.IsOrderAllowed_FlyControlOrder()); // it is busy

		Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
		PPropertyValue value;
		unit.GetHelicopterTask(value);
		CHECK(value.GetTLString() == locale.Get(0x241E));
		unit.SetState(READY);
		unit.GetHelicopterComment(value);
		CHECK(value.GetTLString() == locale.Get(0x2434));
	}

	TEST_CASE("saving")
	{
		HelicopterField field;
		TestHelicopter& unit = field.CreateControlled();
		unit.SetFuel(12.5f);
		unit.SetItemCount(AUnitHelicopterCommon::ITEM_LURE_CARNIVORE, 1);
		TestHelicopter& passenger = field.Create(TVector3(64.0f, CRUISE, 64.0f), "viscopt");
		unit.AddPassenger(jpog::GetUnitProxy(passenger));
		const std::string text = SaveText(field.folder, [&](ASaveData& data) { unit.Serialise(data); });
		CHECK(text.find("FuelRemaining = 12.5f;") != std::string::npos);
		CHECK(text.find("ItemCount = {-1,-1,-1,-1,-1,5,1};") != std::string::npos);
		TestHelicopter& loaded = field.Create(TVector3(20.0f, CRUISE, 20.0f), "other");
		LoadText(field.folder, [&](ASaveData& data) { loaded.Deserialise(data); });
		loaded.PostDeserialiseLink();
		CHECK(loaded.UserHasControl());
		CHECK(loaded.IsBusy());
		CHECK(loaded.GetPassengerCount() == 1);
		CHECK(loaded.GetFuelRemaining() == 12.5f);
		CHECK(field.CountSounds(SOUND_OUTSIDE) == 3);
	}
}
