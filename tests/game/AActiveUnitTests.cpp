// Dinosaurs and people: what their state machines call.

#include "game/AActiveUnit.h"
#include "game/AFSM.h"
#include "game/AStationarySteer.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitTraits.h"
#include "game/TestVisibleUnit.h"
#include "toshi/render/DefineClass.h"

#include <cmath>
#include <doctest/doctest.h>
#include <filesystem>
#include <initializer_list>
#include <string>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

// Stands still where the test puts it.
class StandingUnit : public AActiveUnit
{
public:
	TClass& GetClass() const override;
	TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }

	using AActiveUnit::AcquireTarget;
	using AActiveUnit::m_afDriveRates;
	using AActiveUnit::m_afVars;
	using AActiveUnit::m_fDeltaTime;
	using AActiveUnit::m_iRandom;
	using AActiveUnit::m_pTarget;
	using AActiveUnit::m_uiCurrentDrive;
	using AActiveUnit::m_vTargetPosition;

	static TClass m_sClass;

protected:
	void LoadINX() override { LoadSoundBreakPointsFromINX(); } // without particles

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(StandingUnit, AActiveUnit)

namespace
{

constexpr char RAPTOR[] = R"(Unit { TClass = StandingUnit; }
Flags { UnitFlags = 2097152; }
Animations { Model = raptor; }
Drives { Drive_Hunger = 0.5; Drive_Thirst = 1.0; }
)";

struct Fixture : jpog::test::VisiblePark
{
	Fixture() : VisiblePark(RAPTOR) {}

	StandingUnit& Create(const TVector3& position = TVector3(0.0f, 0.0f, 0.0f),
	                     const TVector3& facing = TVector3(1.0f, 0.0f, 0.0f))
	{
		AUnit* unit = manager->CreateUnit("raptor", position, facing);
		REQUIRE(unit != nullptr);
		unit->SetVar(AActiveUnit::VAR_HEALTH, 1.0f);
		return static_cast<StandingUnit&>(*unit);
	}
};

template <class... Values> AParams Params(const Values&... values)
{
	AParams params(sizeof...(Values));
	int i = 0;
	(params.SetParam(i++, values), ...);
	return params;
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "AActiveUnit: a new one")
{
	StandingUnit& unit = Create();
	CHECK(manager->GetUnitIcons()->FindIcon(unit.GetUID())->m_uiFlags == AUnitIconNode::FLAG_ONLY_IN_INFO_MODE);
	CHECK(unit.IsActiveUnit());
	CHECK_FALSE(unit.IsUnitDead());
	CHECK(unit.GetVisibility() == 1.0f);

	// One half: the need grows from nothing to all in 0.1 hours.
	CHECK(unit.m_afDriveRates[0] == 1.0f / 360.0f);
	CHECK(unit.m_afDriveRates[1] == 1.0f); // only those between 0 and 1 are times
	CHECK(unit.GetDriveRateIndex("thirst") == 1);
	CHECK(unit.GetDriveRateIndex("Flight") == -1);

	CHECK(unit.GetVarIndex(unit.GetVarName(AActiveUnit::VAR_HEALTH)) == AActiveUnit::VAR_HEALTH);
	CHECK(unit.GetVarIndex("Luck") == -1);
	CHECK(unit.m_afVars[AActiveUnit::VAR_FOOD_ENERGY] >= 0.79f);
	CHECK(unit.m_afVars[AActiveUnit::VAR_FOOD_ENERGY] <= 0.99f);
	CHECK(unit.m_afVars[AActiveUnit::VAR_WASTE] <= 0.5f);
	CHECK(unit.m_afVars[AActiveUnit::VAR_AGE] == 0.0f);
}

TEST_CASE_FIXTURE(Fixture, "AActiveUnit: the variables")
{
	StandingUnit& unit = Create();
	const char* stress = unit.GetVarName(AActiveUnit::VAR_STRESS);
	CHECK(unit.SetVariable(Params(stress, 0.5f)).GetBool());
	CHECK_FALSE(unit.SetVariable(Params("Luck", 0.5f)).GetBool());
	CHECK(unit.GetVariable(Params(stress)).GetFloat() == 0.5f);
	unit.m_fDeltaTime = 0.5f;
	unit.UpdateVariable(Params(stress, 0.05f));
	CHECK(unit.GetVar(AActiveUnit::VAR_STRESS) == 0.75f); // five times as much
	unit.UpdateDeltaVariable(Params(stress, -0.05f));
	CHECK(unit.GetVar(AActiveUnit::VAR_STRESS) == 0.625f);
	unit.UpdateVariable(Params(stress, -1000000.0f));
	CHECK(unit.GetVar(AActiveUnit::VAR_STRESS) == 0.0f);
	unit.UpdateVariable(Params(stress, 1000000.0f));
	CHECK(unit.GetVar(AActiveUnit::VAR_STRESS) == 1.0f);
}

TEST_CASE_FIXTURE(Fixture, "AActiveUnit: distances and directions to the target")
{
	StandingUnit& unit = Create();
	StandingUnit& other = Create(TVector3(3.0f, -12.0f, 4.0f));
	CHECK_FALSE(unit.HasTarget());
	CHECK_FALSE(unit.WithinTargetDistance(Params(100.0f, false)).GetBool());
	unit.m_pTarget = jpog::GetUnitProxy(other);
	CHECK(unit.HasTarget());
	CHECK(unit.GetTargetedUnit() == &other);

	// It is 13 away, or 5 without the height.
	CHECK_FALSE(unit.WithinTargetDistance(Params(13.0f, false)).GetBool());
	CHECK(unit.WithinTargetDistance(Params(13.1f, false)).GetBool());
	CHECK_FALSE(unit.WithinTargetDistance(Params(5.0f, true)).GetBool());
	CHECK(unit.WithinTargetDistance(Params(5.1f, true)).GetBool());
	CHECK(unit.InTargetProximity(Params(13.1f)).GetBool());
	CHECK_FALSE(unit.InTargetProximity(Params(5.1f)).GetBool());
	CHECK(unit.InTargetProximity(Params(5.1f, true)).GetBool());

	unit.m_vTargetPosition = TVector3(10.0f, 0.0f, 9.0f); // 42 degrees to a side
	CHECK(unit.IsFacingTarget(Params()).GetBool());
	unit.m_vTargetPosition = TVector3(10.0f, 0.0f, 11.0f);
	CHECK_FALSE(unit.IsFacingTarget(Params()).GetBool());
	CHECK_FALSE(unit.InSetPosProximity(Params()).GetBool()); // 8
	CHECK(unit.InSetPosProximity(Params(15.0f)).GetBool());

	// Forwards is x and up is -y, so z is on the right or on the left.
	const bool isLeft = unit.IsTargetOnLeft(Params()).GetBool();
	StandingUnit& opposite = Create(TVector3(3.0f, 0.0f, -4.0f));
	unit.m_pTarget = jpog::GetUnitProxy(opposite);
	CHECK(unit.IsTargetOnLeft(Params()).GetBool() == !isLeft);

	CHECK(other.SetVisibility(Params(0.25f)).GetBool());
	CHECK(other.GetVisibility() == 0.25f);
	CHECK(unit.SetTargetsTargetToMe(Params()).GetBool());
	CHECK(opposite.GetTargetedUnit() == &unit);
	manager->DestroyUnit(&opposite);
	manager->DestroyAllUnits();
}

TEST_CASE_FIXTURE(Fixture, "AActiveUnit: what a search finds")
{
	StandingUnit& unit = Create();
	StandingUnit& target = Create();
	bool isDone = false;
	CHECK(AActiveUnit::AnyUnitCompare(unit, target, nullptr, isDone));
	CHECK(AActiveUnit::AnyAliveUnitCompare(unit, target, nullptr, isDone));
	CHECK_FALSE(AActiveUnit::IsHumanUnitCompare(unit, target, nullptr, isDone));
	CHECK_FALSE(AActiveUnit::IsPlaymateCompare(unit, target, nullptr, isDone)); // no dinosaur
	CHECK_FALSE(AActiveUnit::EdibleDinosCompare(unit, target, nullptr, isDone));
	CHECK(AActiveUnit::FoodPreferredCompare(unit, target, nullptr, isDone));
	CHECK_FALSE(isDone);
}

TEST_CASE_FIXTURE(Fixture, "AActiveUnit: all state machines of the game find their functions")
{
	const std::filesystem::path original(JPOG_ORIGINAL_DIR);
	if (!std::filesystem::exists(original / "Data/Units/Win"))
		return;
	jpog::test::SetGameFolder(original);
	AActiveUnit::PreCacheGenericBehaviours();
	AActiveUnit::PreCacheSpecificBehaviours();
	AUnitBehaviourMgr& machines = *manager->GetBehaviourManager();
	// One that is called, one for each kind of dinosaur, and those of a species.
	for (const char* name : {"LookProximity", "KnockOver", "CGenHunger", "HGenPlayW", "Muster", "RaptorHunger",
	                         "SpinoAmbush", "PachyTerritory", "TriceraAttackVehicle"})
		CHECK_MESSAGE(machines.GetFSM(name), name);
	jpog::test::SetGameFolder(folder.Get());
}
