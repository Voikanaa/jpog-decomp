#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/AFSM.h"
#include "game/AStationarySteer.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitBehaviourMgr.h"
#include "game/AUnitManager.h"
#include "game/TestVisibleUnit.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <string>
#include <utility>
#include <vector>

using namespace jpog::test;
using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

// Notes what its state machines do.
class ScriptedUnit : public AActiveUnit
{
public:
	TClass& GetClass() const override;
	TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }

	AParam Note(const AParams& arguments)
	{
		m_sNotes += arguments.GetParam(0).GetString().GetString(0);
		return {};
	}
	AParam IsReady(const AParams&) { return m_bReady; }

	// What happened since the last call.
	std::string Take() { return std::exchange(m_sNotes, {}); }

	static TClass m_sClass;
	bool m_bReady = false;

protected:
	void LoadINX() override { LoadSoundBreakPointsFromINX(); } // without particles

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	std::string m_sNotes;
};

JPOG_DEFINE_CLASS(ScriptedUnit, AActiveUnit)

namespace
{

AFnPtrWrapper Wrap(AParam (ScriptedUnit::*function)(const AParams&))
{
	AFnPtrWrapper wrapper;
	wrapper.m_pFunction = static_cast<AFnPtrWrapper::Function>(function);
	return wrapper;
}

// A raptor with machines for the behaviours 1 and 2 (3 has none) and one to call.
struct Fixture : VisiblePark
{
	Fixture()
	    : VisiblePark("Unit { TClass = ScriptedUnit; } Flags { UnitFlags = 2097152; } Animations { Model = raptor; }\n")
	{
		AUnitBehaviourMgr& machines = *manager->GetBehaviourManager();
		machines.RegisterBehaviourFn("Note", Wrap(&ScriptedUnit::Note), nullptr);
		machines.RegisterBehaviourFn("IsReady", Wrap(&ScriptedUnit::IsReady), nullptr);
		Load("Called", R"(machine Called {
			default state Begin { action Note("c") transition IsReady() == true { goto End } }
			exitstart state Stop { action Note("s") transition { goto End } }
			exitend state End { }
		})");
		Load("Look", R"(machine Look { default state Begin { action Note("l") } })", 4);
		Load("Eat", R"(machine Eat {
			default state Begin { action Note("e") transition IsReady() == true { call Called After } }
			state After { action Note("a") }
			exitstart state Stop { action Note("x") transition { goto End } }
			exitend state End { action Note("y") }
		})",
		     1);
		Load("Rest", R"(machine Rest { default state Begin { action Note("r") } })", 2);
		AUnit* created = manager->CreateUnit("raptor", TVector3(0.0f, 0.0f, 0.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(created != nullptr);
		unit = static_cast<ScriptedUnit*>(created);
		behaviour.Create(unit);
	}

	void Load(const char* name, const std::string& text, unsigned int behaviourId = 0)
	{
		folder.Write("test.fsm", Bytes(text.begin(), text.end()));
		if (behaviourId)
			manager->GetBehaviourManager()->LoadBehaviour("raptor", "test.fsm", name, behaviourId);
		else
			manager->GetBehaviourManager()->LoadBehaviourCallable("test.fsm", name);
	}

	std::string Update()
	{
		behaviour.Update();
		return unit->Take();
	}

	ScriptedUnit* unit = nullptr;
	AUnitBehaviour behaviour;
};

} // namespace

TEST_CASE("AUnitBehaviour: changes the machine after its exit")
{
	Fixture test;
	AUnitBehaviour& behaviour = test.behaviour;
	CHECK(test.Update().empty());
	CHECK(behaviour.GetRunningMachine() == nullptr);

	CHECK(behaviour.SetBehaviour(1));
	CHECK(behaviour.GetPrevBehaviour() == 0);
	CHECK(behaviour.GetRunningMachine() == test.manager->GetBehaviourManager()->GetFSM("Eat"));
	CHECK(test.unit->Take().empty());
	CHECK(test.Update() == "e");

	CHECK_FALSE(behaviour.SetBehaviour(2));
	CHECK(test.unit->Take() == "x");
	CHECK(behaviour.SetBehaviour(2));
	CHECK(test.unit->Take() == "y");
	CHECK(behaviour.GetPrevBehaviour() == 1);
	CHECK(test.Update() == "r");

	// Without an exit it changes at once. A behaviour without a machine does nothing.
	CHECK(behaviour.SetBehaviour(3));
	CHECK(test.Update().empty());

	behaviour.ForceBehaviour(1);
	CHECK(test.Update() == "e");
	behaviour.ForceBehaviour(2);
	CHECK(test.unit->Take() == "y");
	behaviour.RunMachine(test.manager->GetBehaviourManager()->GetFSM("Called"));
	CHECK(test.Update() == "c");
	CHECK(behaviour.GetPrevBehaviour() == 2);

	behaviour.ResetBehaviours();
	CHECK(test.Update().empty());
	CHECK(behaviour.GetPrevBehaviour() == 0);
}

TEST_CASE("AUnitBehaviour: machines call others")
{
	Fixture test;
	AUnitBehaviour& behaviour = test.behaviour;
	AUnitBehaviourMgr& machines = *test.manager->GetBehaviourManager();
	behaviour.SetBehaviour(1);
	test.unit->m_bReady = true;
	CHECK(test.Update() == "e");
	CHECK_FALSE(behaviour.IsCallStackEmpty());
	CHECK(behaviour.GetRunningMachine() == machines.GetFSM("Called"));
	test.unit->m_bReady = false;
	CHECK(test.Update() == "c");
	CHECK(test.Update() == "c");
	test.unit->m_bReady = true;
	CHECK(test.Update() == "c");
	CHECK(test.Update().empty()); // the exit returns
	CHECK(behaviour.IsCallStackEmpty());
	CHECK(test.Update() == "a");

	// The called machine ends before the one that called it.
	behaviour.ForceBehaviour(1);
	test.unit->Take();
	test.Update();
	test.unit->m_bReady = false;
	CHECK(test.Update() == "c");
	std::string notes;
	int count = 1;
	for (; !behaviour.SetBehaviour(2) && count < 10; ++count)
		notes += test.unit->Take();
	CHECK(notes + test.unit->Take() == "sxy");
	CHECK(count == 4); // two for each exit
	CHECK(test.Update() == "r");

	AFSM* called = machines.GetFSM("Called");
	std::vector<AFSMState> states(16);
	for (AFSMState& state : states)
		behaviour.PushCall(called, &state);
	for (auto state = states.rbegin(); state != states.rend(); ++state)
		CHECK(behaviour.PopCall() == &*state);
	CHECK(behaviour.PopCall() == nullptr);
}

TEST_CASE("AUnitBehaviour: the look machine only runs for units that are drawn")
{
	Fixture test;
	CHECK_FALSE(test.behaviour.SetLookFSM("Unknown"));
	CHECK(test.behaviour.SetLookFSM("Look"));
	test.unit->GetAnimatableObject()->SetRender(true, true);
	CHECK(test.Update().empty()); // it needs another one
	test.behaviour.SetBehaviour(2);
	CHECK(test.Update() == "rl");
	test.unit->GetAnimatableObject()->SetRender(false, false);
	CHECK(test.Update() == "r");
	test.unit->GetAnimatableObject()->SetRender(true, true);
	test.behaviour.ClearLookFSM();
	CHECK(test.Update() == "r");
}
