#include "game/AFSMParser.h"
#include "game/AUnitBehaviourMgr.h"
#include "render/GameFiles.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <vector>

using namespace jpog::test;
using Toshi::TCString;

namespace
{

class FirstBase
{
	int m_iFirst = 0;
};

class SecondBase
{
	int m_iSecond = 0;
};

// Stands for the unit: the state machines only call its functions.
class Unit : public FirstBase, public SecondBase
{
public:
	AParam Note(const AParams& arguments)
	{
		m_aNotes.push_back(arguments.GetParam(0).GetInt32());
		return {};
	}
	AParam GetNumber(const AParams&) { return m_iNumber; }

	AActiveUnit* Get() { return reinterpret_cast<AActiveUnit*>(this); }

	std::vector<int> m_aNotes;
	int m_iNumber = 0;
};

AFnPtrWrapper Wrap(AParam (Unit::*function)(const AParams&))
{
	AFnPtrWrapper wrapper;
	wrapper.m_pFunction = reinterpret_cast<AFnPtrWrapper::Function>(function);
	return wrapper;
}

int TSTDCALL GetConstant(const char* name)
{
	return static_cast<int>(name[0]);
}

class MachineTest
{
public:
	MachineTest() : m_oFolder("jpog_fsm_tests"), m_oFiles(m_oFolder.Get())
	{
		m_oBehaviours.RegisterBehaviourFn("Note", Wrap(&Unit::Note), nullptr);
		m_oBehaviours.RegisterBehaviourFn("NoteLetter", Wrap(&Unit::Note), GetConstant);
		m_oBehaviours.RegisterBehaviourFn("GetNumber", Wrap(&Unit::GetNumber), nullptr);
	}

	// Null if the file is wrong.
	AFSM* Load(const std::string& text, bool isCallable = false)
	{
		const std::string name = "Machine" + std::to_string(m_iCount++);
		m_oFolder.Write("test.fsm", Bytes(text.begin(), text.end()));
		if (isCallable)
			m_oBehaviours.LoadBehaviourCallable("local:test.fsm", name.c_str());
		else
			m_oBehaviours.LoadBehaviour("Dino", "local:test.fsm", name.c_str(), 3);
		return m_oBehaviours.GetFSM(name.c_str());
	}

	AUnitBehaviourMgr m_oBehaviours;

private:
	TemporaryFolder m_oFolder;
	LocalFiles m_oFiles;
	int m_iCount = 0;
};

} // namespace

TEST_CASE("AFSMParser: a machine runs its actions and transitions")
{
	MachineTest test;
	const AFSM* machine = test.Load(R"(/* comment */ machine Test {
		state Last { action Note(7) }
		default state First {
			action Note(1)
			transition GetNumber() >= 3 { action Note(2) action noteletter("A") goto last }
			transition GetNumber() == 2 { direct goto Last }
		}
	})");
	REQUIRE(machine);
	CHECK(machine->m_oStates.Count() == 2);
	CHECK(test.m_oBehaviours.GetUnitFSM("dino")->m_apMachines[3] == machine);

	Unit unit;
	AFSMState* first = machine->m_oStates.Begin();
	CHECK(first->Update(unit.Get(), nullptr) == first);
	CHECK(unit.m_aNotes == std::vector<int>{1});

	unit.m_iNumber = 3;
	AFSMState* last = first->Update(unit.Get(), nullptr);
	CHECK(last == first->Next());
	CHECK(unit.m_aNotes == std::vector<int>{1, 1, 2, 'A'});

	unit.m_aNotes.clear();
	unit.m_iNumber = 2;
	CHECK(first->Update(unit.Get(), nullptr) == last);
	CHECK(unit.m_aNotes == std::vector<int>{1, 7});
}

TEST_CASE("AFSMParser: wrong files")
{
	MachineTest test;
	CHECK_FALSE(test.Load("machine Test { }"));
	CHECK_FALSE(test.Load("machine Test { default state A { action Unknown() } }"));
	CHECK_FALSE(test.Load("machine Test { default state A { transition { goto B } } }"));
	CHECK_FALSE(test.Load("machine Test { default state A { transition GetNumber() = 1 { goto A } } }"));
	CHECK_FALSE(test.Load("machine Test { default state A { transition { call Unknown goto A } } }"));
	CHECK_FALSE(test.Load("machine Test { default state A { } exitstart state B { } }"));
	CHECK_FALSE(test.Load("machine Test { default state A { action Note(1 } }"));
	// One that others call needs an exit.
	CHECK_FALSE(test.Load("machine Test { default state A { } }", true));

	const AFSM* machine =
	    test.Load("machine Test { default state A { } exitstart state B { } exitend state C { } }", true);
	REQUIRE(machine);
	REQUIRE(machine->m_pExitEnd);
	CHECK(machine->m_pExitEnd->m_oActions.Count() == 1);
	const auto* link = static_cast<const AFSMTransition*>(machine->m_pExitEnd->m_oActions.Begin());
	CHECK(link->m_uiFlags == (AFSMAction::FLAG_DIRECT | AFSMAction::FLAG_RETURN));
	CHECK(link->m_pState == machine->m_pExitEnd);
}

// The machines that others call, in the game's order (AActiveUnit::PreCacheSpecificBehaviours and its helpers).
constexpr const char* s_aCallable[][2] = {
    {"GenFSM/FallOvr.fsm", "FallOver"},
    {"GenFSM/ThrowOff.fsm", "ThrowOff"},
    {"GenFSM/KnockOvr.fsm", "KnockOver"},
    {"GenFSM/SpitRecl.fsm", "SpitRecoil"},
    {"GenFSM/Ram.fsm", "Ram"},
    {"GenFSM/AtkVehcl.fsm", "AttackVehicle"},
    {"JoinFlck.fsm", "JoinFlock"},
    {"GenFSM/Recoil.fsm", "Recoil"},
    {"GenFSM/DefTerr.fsm", "GenDefendTerritory"},
    {"GenFSM/EstTerr.fsm", "GenUpdateTerritory"},
    {"GenFSM/Nuzzle.fsm", "Nuzzle"},
    {"EdThrow.fsm", "EdmontThrowOff"},
    {"TricVhcl.fsm", "TriceraAttackVehicle"},
    {"RaptFenc.fsm", "RaptorFence"},
    {"RaptBld.fsm", "RaptorBuilding"},
    {"RaptVis.fsm", "RaptorVistorAttack"},
    {"RaptHunt.fsm", "RaptorHunt"},
    {"RaptEat.fsm", "RaptorEat"},
    {"RaptAtk.fsm", "RaptorAttack"},
    {"GenFSM/CarnGrab.fsm", "CarnGrab"},
    {"GenFSM/GrabPpl.fsm", "CarnGrabHuman"},
    {"GenFSM/ChasePpl.fsm", "CarnChaseHuman"},
    {"GrabOnly.fsm", "GrabOnly"},
    {"GenFSM/SpecAttk.fsm", "SpecialAttack"},
    {"SpnAmbsh.fsm", "SpinoAmbush"},
    {"SpnoEat.fsm", "SpinoEat"},
};

TEST_CASE("AFSMParser: all state machines of the game")
{
	const std::filesystem::path folder = std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Units/Win";
	if (!std::filesystem::exists(folder))
		return;
	const LocalFiles files(folder);
	AUnitBehaviourMgr behaviours;

	const std::regex comment(R"(/\*[^]*?\*/|;[^\n]*)");
	const std::regex function(R"((?:action|transition)\s+(\w+)\s*\()");
	// One file has a state without the space.
	const std::regex state(R"(\sstate\s*\w+)");
	std::map<std::string, std::ptrdiff_t> stateCounts;
	for (const auto& entry : std::filesystem::recursive_directory_iterator(folder))
	{
		if (entry.path().extension() != ".fsm")
			continue;
		std::ifstream file(entry.path(), std::ios::binary);
		std::string text{std::istreambuf_iterator<char>(file), {}};
		text = std::regex_replace(text, comment, " ");
		for (std::sregex_iterator i(text.begin(), text.end(), function), end; i != end; ++i)
			behaviours.RegisterBehaviourFn((*i)[1].str().c_str(), Wrap(&Unit::Note), nullptr);
		stateCounts[entry.path().lexically_relative(folder).generic_string()] =
		    std::distance(std::sregex_iterator(text.begin(), text.end(), state), std::sregex_iterator());
	}
	REQUIRE(stateCounts.size() > 46);

	for (const auto& [path, name] : s_aCallable)
	{
		behaviours.LoadBehaviourCallable((std::string("local:") + path).c_str(), name);
		CHECK_MESSAGE(behaviours.GetFSM(name), path);
	}
	// The game doesn't load these: they call machines that it doesn't know.
	const std::set<std::string> unused = {"CeraHngr.fsm",      "CeraStrs.fsm",     "DiloHngr.fsm",
	                                      "DinoFSM/DComm.fsm", "GenFSM/Rogue.fsm", "GenFSM/TailAttk.fsm",
	                                      "ToroPlay.fsm",      "TricStrs.fsm",     "atcktest.fsm"};
	for (const auto& [path, count] : stateCounts)
	{
		behaviours.LoadBehaviour("", ("local:" + path).c_str(), path.c_str(), 0);
		const AFSM* machine = behaviours.GetFSM(path.c_str());
		CHECK_MESSAGE((machine != nullptr) == (unused.count(path) == 0), path);
		if (machine)
			CHECK_MESSAGE(machine->m_oStates.Count() == count, path);
	}
}
