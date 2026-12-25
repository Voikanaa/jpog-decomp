#include "game/AActualStaffController.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AStationarySteer.h"
#include "game/AUnitHelicopterCommon.h"
#include "game/AUnitProxy.h"
#include "game/BuildingFixture.h"
#include "game/OriginalSaves.h"
#include "game/TestParkState.h"
#include "game/TestTerrain.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <doctest/doctest.h>
#include <vector>

using jpog::test::g_oCleaners;
using jpog::test::g_oRangers;
using jpog::test::g_oVets;
using jpog::test::ParkManagerAccess;
using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

// Remembers what it is told. As a helicopter it can do for all kinds of staff.
class TestStaff : public AUnitHelicopterCommon
{
public:
	TestStaff() { m_uiFlags |= FLAG_HELICOPTER | FLAG_SELECTABLE; }

	TClass& GetClass() const override;
	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}
	const AServiceTarget* GetCurrentServiceTarget() override { return m_pTarget; }
	void OrdersBroken() override
	{
		m_pTarget = nullptr;
		++m_iBrokenOrders;
	}
	bool AssignTask(const AServiceTarget* target) override
	{
		m_pTarget = target;
		return target != nullptr;
	}
	bool IsIdle() const override { return m_pTarget == nullptr; }
	void CmdReturnToDepot(bool) override { ++m_iReturns; }
	bool TransferControlJumpToUnit() override
	{
		++m_iJumps;
		return true;
	}
	void SetArrived(bool hasArrived) { m_bArrived = hasArrived; }
	using AUnitStaff::GetSceneGraphType;

	static TClass m_sClass;
	const AServiceTarget* m_pTarget = nullptr;
	int m_iBrokenOrders = 0;
	int m_iReturns = 0;
	int m_iJumps = 0;

	// It can't fly.
	void InitialiseUnit(const TVector3& position, const TVector3& facing) override
	{
		AUnit::InitialiseUnit(position, facing);
	}

protected:
	bool OnCreate() override { return AVisibleUnit::OnCreate(); }
	TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }
	void LoadINX() override {}

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(TestStaff, AUnitStaff)

namespace
{

struct Depots : jpog::test::BuildingFixture
{
	Depots() : BuildingFixture("jpog_staff_tests")
	{
		for (const char* name : {"cleaner.ini", "rgrcopt.ini", "vetcopt.ini"})
			jpog::test::WriteUnit(folder, name,
			                      "Unit { TClass = TestStaff; }\nAnimations { Model = tower; }\n"
			                      "Traits { Mass = 60.0; Radius = 1.0; Speed = 3.0; }\n");
	}

	// The controller of a new depot. `kind` is the number of the list of its staff.
	AActualStaffController& Build(int kind, float x = 10.0f, const char* more = "")
	{
		// Each depot has a type of its own, so all have the same one.
		if (!m_pType)
		{
			AnimatedBuilding& first = CreateBuilding("Building { Capacity = 3; NumComponents = 1;\n"
			                                         "Component[0] { Type = AActualStaffController; MinStaff = 1; "
			                                         "MaxStaff = 5; Wages = 150.5; ControllerType = " +
			                                             std::to_string(kind) + "; " + more + " } }\n",
			                                         TVector3(0.0f, 0.0f, 1.0f), TVector3(x, 0.0f, 20.0f));
			m_pType = "tower";
			return GetController(first);
		}
		AUnit* unit = manager->CreateUnit(m_pType, TVector3(x, 0.0f, 20.0f), TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(unit);
		return GetController(static_cast<AnimatedBuilding&>(*unit));
	}
	static AActualStaffController& GetController(AnimatedBuilding& building)
	{
		AUnitComponent* component = building.GetComponent(AActualStaffController::m_sClass);
		REQUIRE(component);
		return static_cast<AActualStaffController&>(*component);
	}
	static ACommonBuildingComponent& GetCommon(AActualStaffController& controller)
	{
		return *static_cast<AUnitBuilding*>(controller.GetOwner())->GetCommonBuildingComponent();
	}
	static TestStaff& Staff(AActualStaffController& controller, int index)
	{
		AUnitStaff* staff = controller.GetStaff(index);
		REQUIRE(staff);
		return static_cast<TestStaff&>(*staff);
	}
	float GetStaffCount()
	{
		return park.statistics.GetStatistic(AParkStatistics::STATISTIC_STAFF_POPULATION).GetTotal();
	}

private:
	const char* m_pType = nullptr;
};

int g_iOperations = 0;
bool TSTDCALL IsSecond(AUnitStaff*)
{
	return ++g_iOperations == 2;
}

} // namespace

TEST_SUITE("AStaffController")
{
	TEST_CASE("hiring and firing")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(0);
		CHECK(depot.GetMinStaff() == 1);
		CHECK(depot.GetMaxStaff() == 5);
		CHECK(depot.GetNumStaff() == 1);
		CHECK(g_oCleaners.GetNumControllers() == 1);
		CHECK(g_oCleaners.GetTotalNumStaff() == 1);
		CHECK(Depots::Staff(depot, 0).GetDepot() == depot.GetOwner());
		CHECK(depots.GetStaffCount() == 1.0f);
		CHECK(depot.CanHireStaff());
		CHECK_FALSE(depot.CanFireStaff());
		depot.StaffFire();
		CHECK(depot.GetNumStaff() == 1);

		depot.StaffHire();
		depot.StaffHire();
		CHECK(depot.GetWagesPerMonth() == 451); // 3 * 150.5
		TestStaff& first = Depots::Staff(depot, 0);
		TestStaff& last = Depots::Staff(depot, 2);

		// The last one takes the place of the one that goes.
		CHECK(depot.StaffFireRef(&first));
		CHECK(first.IsDying());
		CHECK(depot.GetNumStaff() == 2);
		CHECK(depot.GetStaff(0) == &last);
		CHECK_FALSE(depot.GetStaff(2));
		CHECK(g_oCleaners.GetTotalNumStaff() == 2);
		CHECK_FALSE(depot.StaffFireRef(&first));

		// As in the original, the list still counts one that dies.
		depot.StaffDestroyed(&last);
		CHECK(depot.GetNumStaff() == 1);
		CHECK(depot.GetStaff(0) != &last);
		CHECK(g_oCleaners.GetTotalNumStaff() == 2);

		depot.DebugCreateAllSlaveUnits();
		CHECK(depot.GetNumStaff() == 5);
		CHECK_FALSE(depot.CanHireStaff());
		depot.StaffHire();
		CHECK(depot.GetNumStaff() == 5);
	}

	TEST_CASE("a depot that goes fires all")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(1);
		depot.StaffHire();
		const Toshi::TManagedPtr<AUnitProxy> staff = jpog::GetUnitProxy(Depots::Staff(depot, 1));
		CHECK(g_oRangers.GetTotalNumStaff() == 2);
		depots.manager->DestroyUnit(depot.GetOwner());
		depots.manager->DestroyAllUnits();
		CHECK_FALSE(staff->GetUnit());
		CHECK(g_oRangers.GetNumControllers() == 0);
		CHECK(g_oRangers.GetTotalNumStaff() == 0);
		CHECK(depots.GetStaffCount() == 0.0f);
	}

	TEST_CASE("wages and damage")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(0, 10.0f, "FireStaffOnDamage = 1;");
		depot.DebugCreateAllSlaveUnits();
		depots.park.player.SetInitialMoney(10000);
		depot.UpdateControl(0.1f);
		CHECK(depots.park.player.GetPlayerMoney() == 10000);
		while (!depots.park.time.IsNewMonth())
			depots.park.time.IncrementTime(1.0f, true);
		depot.UpdateControl(0.1f);
		CHECK(depots.park.player.GetPlayerMoney() == 10000 - 752); // 5 * 150.5
		while (depots.park.time.IsNewMonth())
			depots.park.time.IncrementTime(0.1f, true);

		// Half of those above the minimum go in each update.
		ACommonBuildingComponent& building = Depots::GetCommon(depot);
		building.SetHealth(0);
		CHECK(depot.GetNumStaff() == 5);
		depot.UpdateControl(0.1f);
		CHECK(depot.GetNumStaff() == 3);
		depot.UpdateControl(0.1f);
		CHECK(depot.GetNumStaff() == 2);
		depot.UpdateControl(0.1f);
		depot.UpdateControl(0.1f);
		CHECK(depot.GetNumStaff() == 1);
	}

	TEST_CASE("what the dialog shows")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(0);
		if (!depot.GetAccessorTable()->FindAccessor(jpog::test::Pooled("NumStaff")))
			AUnitComponent::InitialiseAllToshiStatics();
		AAccessorTable& accessors = *depot.GetAccessorTable();
		const auto get = [&](const char* name)
		{
			PPropertyValue value(0);
			ABaseAccessor* accessor = accessors.FindAccessor(jpog::test::Pooled(name));
			REQUIRE(accessor);
			CHECK(accessor->CallAccessGet(&depot, value));
			return value.GetInteger();
		};
		CHECK(get("NumStaff") == 1);
		CHECK(get("MinStaff") == 1);
		CHECK(get("MaxStaff") == 5);
		CHECK(get("MonthlyCost") == 150);
		CHECK(get("TotalCost") == 0);

		const auto canPress = [&](const char* name)
		{
			bool canDecrease = false;
			bool canIncrease = false;
			accessors.FindAccessor(jpog::test::Pooled(name))->CallAccessCanModify(&depot, canDecrease, canIncrease);
			CHECK(canDecrease == canIncrease);
			return canDecrease;
		};
		CHECK(canPress("HireStaff"));
		CHECK_FALSE(canPress("FireStaff"));
		CHECK(canPress("JumpToUnit"));
		accessors.FindAccessor(jpog::test::Pooled("HireStaff"))->CallAccessModify(&depot, PPropertyValue(1));
		CHECK(depot.GetNumStaff() == 2);
		CHECK(canPress("FireStaff"));
		accessors.FindAccessor(jpog::test::Pooled("JumpToUnit"))->CallAccessModify(&depot, PPropertyValue(1));
		CHECK(Depots::Staff(depot, 0).m_iJumps == 1);
	}

	TEST_CASE("saving")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(0);
		depot.StaffHire();
		AUnitStaff* staff = depot.GetStaff(1);
		const std::string text = SaveText(depots.folder, [&](ASaveData& data) { depot.Serialise(data); });
		depot.StaffHire();
		const int count = g_oCleaners.GetTotalNumStaff();
		LoadText(depots.folder, [&](ASaveData& data) { depot.Deserialise(data); });
		CHECK(depot.GetNumStaff() == 2);
		CHECK(depot.GetStaff(1) == staff);
		CHECK(g_oCleaners.GetTotalNumStaff() == count + 2); // all are added
		CHECK(SaveText(depots.folder, [&](ASaveData& data) { depot.Serialise(data); }) == text);
	}

	TEST_CASE("the original's saves")
	{
		if (!std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands"))
			return;
		Depots depots;
		AActualStaffController& depot = depots.Build(0);
		CHECK(jpog::test::CheckOriginalSaves(
		          "AActualStaffController", [&](ASaveData& data) { depot.Deserialise(data); },
		          [&](ASaveData& data) { depot.Serialise(data); }, "UnitPtr") > 0);
		ARangerControllerList rangers;
		CHECK(jpog::test::CheckOriginalSaves(
		          "ARangerControllerList", [&](ASaveData& data) { rangers.Deserialise(data); },
		          [&](ASaveData& data) { rangers.Serialise(data); }, "UnitPtr", "HaveUpgradeCount = [0-8];") > 0);
		CHECK(rangers.HaveUpgrade(ARangerControllerList::UPGRADE_HEAL));
	}
}

TEST_SUITE("AActualStaffControllerList")
{
	TEST_CASE("targets")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(2);
		AUnit& unit = *depot.GetOwner();
		AUnit& other = Depots::Staff(depot, 0);
		AServiceTarget* target = g_oVets.UpdateServiceTarget(&unit, AServiceTarget::TARGET_CLEAN);
		CHECK(target->GetBasePriority() == 100);
		CHECK(g_oVets.UpdateServiceTarget(&unit, AServiceTarget::TARGET_VACCINATE) == target);
		CHECK(target->GetType() == AServiceTarget::TARGET_VACCINATE);

		// One that is equal is deleted.
		g_oVets.AddServiceTarget(new AServiceTarget(&unit, AServiceTarget::TARGET_VACCINATE, 1, 0));
		CHECK(g_oVets.NumTargetsRemaining() == 1);
		auto* second = new AServiceTarget(&other, AServiceTarget::TARGET_VACCINATE, 1, 0);
		g_oVets.AddServiceTarget(second);
		CHECK(second->GetBasePriority() == 100);
		CHECK(g_oVets.NumTargetsRemaining() == 2);
		CHECK(g_oVets.FindServiceTarget(&other) == second);
		CHECK(g_oVets.GetSerialisationReference(second) == 1);
		CHECK(g_oVets.GetSerialisationReference(nullptr) == -1);
		CHECK(g_oVets.DeserialiseLinkReference(1) == second);
		CHECK_FALSE(g_oVets.DeserialiseLinkReference(2));
		CHECK_FALSE(g_oVets.DeserialiseLinkReference(-1));

		second->Claim();
		CHECK(g_oVets.NumUnclaimedTargets() == 1);
		g_oVets.UnclaimServiceTarget(&other);
		CHECK(g_oVets.NumUnclaimedTargets() == 2);

		g_oVets.RemoveServiceTarget(second);
		CHECK_FALSE(g_oVets.FindServiceTarget(&other));
		g_oVets.RemoveServiceTarget(&unit);
		CHECK(g_oVets.NumTargetsRemaining() == 0);
	}

	TEST_CASE("asking for something to do")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(2);
		depot.StaffHire();
		TestStaff& first = Depots::Staff(depot, 0);
		TestStaff& second = Depots::Staff(depot, 1);
		CHECK_FALSE(depot.StaffRequestTask(first));

		AServiceTarget* low = g_oVets.UpdateServiceTarget(&second, AServiceTarget::TARGET_VACCINATE);
		AServiceTarget* high = g_oVets.UpdateServiceTarget(depot.GetOwner(), AServiceTarget::TARGET_VACCINATE);
		high->SetBasePriority(150);
		CHECK(depot.StaffRequestTask(first));
		CHECK(first.m_pTarget == high);
		CHECK(high->IsClaimed());
		CHECK(depot.StaffRequestTask(second));
		CHECK(second.m_pTarget == low);
		CHECK_FALSE(depot.StaffRequestTask(second));

		// Only the one that was on the way to it learns that it is gone.
		g_oVets.RemoveServiceTarget(depot.GetOwner());
		CHECK(first.m_iBrokenOrders == 1);
		CHECK(second.m_iBrokenOrders == 0);

		// One without a unit is dropped.
		g_oVets.AddServiceTarget(new AServiceTarget(nullptr, AServiceTarget::TARGET_VACCINATE, 1, 0));
		CHECK_FALSE(depot.StaffRequestTask(first));
		CHECK(g_oVets.NumTargetsRemaining() == 1);

		g_iOperations = 0;
		CHECK(g_oVets.OperateOnStaff(IsSecond));
		CHECK(g_iOperations == 2);
	}

	TEST_CASE("cleaners")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(0);
		AActualStaffController& far = depots.Build(0, 60.0f);
		ACommonBuildingComponent& building = Depots::GetCommon(depot);
		const AServiceTarget* target = g_oCleaners.UpdateServiceTarget(depot.GetOwner(), AServiceTarget::TARGET_CLEAN);
		CHECK(target->GetBasePriority() == 0);
		building.AddDirtiness(0.25f);
		building.SetCleanPriority(0.5f);
		g_oCleaners.UpdateServiceTarget(depot.GetOwner(), AServiceTarget::TARGET_CLEAN);
		CHECK(target->GetBasePriority() == 75);
		building.SetCleanNowRequest(true);
		g_oCleaners.UpdateServiceTarget(depot.GetOwner(), AServiceTarget::TARGET_CLEAN);
		CHECK(target->GetBasePriority() == 275);

		// As in the original, how far away the depot is makes no difference.
		auto* mutableTarget = const_cast<AServiceTarget*>(target);
		CHECK(mutableTarget->GetModifiedPriority(0) == 275.0f);
		CHECK(mutableTarget->GetModifiedPriority(1) == 275.0f);
		CHECK(far.GetOwner() != depot.GetOwner());

		// This one can't walk.
		CHECK_FALSE(depot.StaffRequestTask(Depots::Staff(depot, 0)));
		CHECK_FALSE(target->IsClaimed());
	}

	TEST_CASE("rangers")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(1);
		AActualStaffController& far = depots.Build(1, 60.0f);
		TestStaff& near = Depots::Staff(depot, 0);
		TestStaff& other = Depots::Staff(far, 0);
		CHECK(near.m_iReturns == 1);
		AServiceTarget* target = g_oRangers.UpdateServiceTarget(depot.GetOwner(), AServiceTarget::TARGET_VACCINATE);

		// Left to the nearer one, unless that is busy.
		CHECK_FALSE(far.StaffRequestTask(other));
		near.SetArrived(false);
		CHECK_FALSE(depot.StaffRequestTask(near));
		near.SetArrived(true);
		CHECK(depot.StaffRequestTask(near));
		CHECK(near.m_pTarget == target);
		target->Unclaim();
		CHECK(far.StaffRequestTask(other));
		CHECK(other.m_pTarget == target);
	}

	TEST_CASE("lures need a ranger")
	{
		Depots depots;
		ARangerControllerList rangers;
		const Toshi::TPCString lure = jpog::test::Pooled("lurecrn");
		rangers.StaffAdded();
		CHECK(jpog::test::g_oFeatures.IsFeatureAvailable(lure));
		rangers.StaffAdded();
		rangers.StaffRemoved();
		CHECK(jpog::test::g_oFeatures.IsFeatureAvailable(lure));
		rangers.StaffRemoved();
		CHECK_FALSE(jpog::test::g_oFeatures.IsFeatureAvailable(lure));
		jpog::test::g_oFeatures.SetFeatureAvailable(lure, true);
		jpog::test::g_oFeatures.SetFeatureAvailable(jpog::test::Pooled("lurehrb"), true);
	}

	TEST_CASE("the weather for flying")
	{
		Depots depots;
		ARangerControllerList rangers;
		CHECK_FALSE(rangers.IsBadWeather());
		jpog::test::g_eWeather = AWeatherManager::WEATHER_HEAVY_RAIN;
		CHECK(rangers.IsBadWeather());
		rangers.SetUpgrade(ARangerControllerList::UPGRADE_GYRO_STABILISER, true);
		CHECK_FALSE(rangers.IsBadWeather());
		jpog::test::g_eWeather = AWeatherManager::WEATHER_TORNADO;
		CHECK(rangers.IsBadWeather());

		const std::string text = SaveText(depots.folder, [&](ASaveData& data) { rangers.Serialise(data); });
		ARangerControllerList loaded;
		LoadText(depots.folder, [&](ASaveData& data) { loaded.Deserialise(data); });
		CHECK(loaded.HaveUpgrade(ARangerControllerList::UPGRADE_GYRO_STABILISER));
		CHECK_FALSE(loaded.HaveUpgrade(ARangerControllerList::UPGRADE_AUTO_PILOT));
	}
}

TEST_SUITE("AUnitStaff")
{
	TEST_CASE("the depot")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(0);
		TestStaff& staff = Depots::Staff(depot, 0);
		bool hasShadow = true;
		int kind = 1;
		staff.GetSceneGraphType(hasShadow, kind);
		CHECK_FALSE(hasShadow);
		CHECK(kind == 0);
		CHECK(staff.IsSerialiseable());
		CHECK_FALSE(staff.UserHasControl());

		AUnit* other = depots.manager->CreateUnit("cleaner", TVector3::VEC_ZERO, TVector3::VEC_POSX);
		staff.SetDepot(other);
		CHECK(staff.GetDepot() == other);
		staff.JumpToDepot();
		CHECK(static_cast<TestStaff*>(other)->m_iJumps == 1);
		staff.SetDepot(nullptr);
		CHECK_FALSE(staff.GetDepot());
	}

	TEST_CASE("one that dies leaves its depot")
	{
		Depots depots;
		AActualStaffController& depot = depots.Build(0);
		depot.StaffHire();
		AUnitStaff* staff = depot.GetStaff(0);
		AUnitStaff* other = depot.GetStaff(1);
		depots.manager->DestroyUnit(staff);
		depots.manager->ForceRemoveDyingUnits();
		CHECK(depot.GetNumStaff() == 1);
		CHECK(depot.GetStaff(0) == other);
	}

#if JPOG_TEST_TERRAIN
	TEST_CASE("places on the edge of the map")
	{
		const jpog::test::ParkManagerAccess park;
		jpog::test::TestTerrain terrain(8); // to 127
		ParkManagerAccess::SetTerrain(&terrain.Get());
		const auto closest = [](float x, float z)
		{
			TVector3 place;
			AUnitStaff::FindClosestMapEdge(place, TVector3(x, -5.0f, z), 0.0f);
			return place;
		};
		CHECK(closest(100.0f, 60.0f) == TVector3(127.0f, 0.0f, 60.0f));
		CHECK(closest(20.0f, 60.0f) == TVector3(0.0f, 0.0f, 60.0f));
		CHECK(closest(60.0f, 100.0f) == TVector3(60.0f, 0.0f, 127.0f));
		CHECK(closest(60.0f, 20.0f) == TVector3(60.0f, 0.0f, 0.0f));
		CHECK(closest(127.0f, 127.0f) == TVector3(127.0f, 0.0f, 127.0f));

		// On the edge x = 0, at the distance 50.
		TVector3 place;
		AUnitStaff::FindMapArrivalPos(place, TVector3(30.0f, 0.0f, 60.0f), 50.0f, 0.0f);
		CHECK(place.x == 0.0f);
		CHECK(place.y == 0.0f);
		CHECK(place.z == doctest::Approx(20.0f));
		// The first place would be outside.
		AUnitStaff::FindMapArrivalPos(place, TVector3(30.0f, 0.0f, 20.0f), 50.0f, 0.0f);
		CHECK(place.x == 0.0f);
		CHECK(place.z == doctest::Approx(60.0f));
		// None is that far away.
		AUnitStaff::FindMapArrivalPos(place, TVector3(100.0f, 0.0f, 60.0f), 1000.0f, 0.0f);
		CHECK(place == TVector3(127.0f, 0.0f, 60.0f));
		ParkManagerAccess::SetTerrain(nullptr);
	}
#endif
}
