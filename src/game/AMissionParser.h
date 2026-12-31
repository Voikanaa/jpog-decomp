#pragma once

#include "game/AGameController.h"
#include "game/AMission.h"
#include "game/AMissionFSM.h"
#include "game/AParser.h"

class AMissionController;

namespace jpog
{

struct MissionStateName : public Toshi::TNodeList<MissionStateName>::TNode
{
	Toshi::TCString name;
	Toshi::TCString saveName; // of the state where a saved game goes on
	AMissionFSMState* state;
};

struct MissionTarget : public Toshi::TNodeList<MissionTarget>::TNode // the state that a transition leads to
{
	Toshi::TCString name;
	AMissionFSMTransition* transition;
};

struct MissionArgument : public Toshi::TNodeList<MissionArgument>::TNode
{
	AParam value;
};

struct MissionVariable : public Toshi::TNodeList<MissionVariable>::TNode
{
	Toshi::TCString name;
};

} // namespace jpog

// Reads the scripts of missions (SimJP.exe), from the files Data/Missions/*.mis. The parts before the states are
// optional, but must come in this order:
//
//   mission Name { .info "budget" 5000 .systemactive "Mail" true .featuredisable "Name" .featureenable "Name"
//   .researchcomplete "Name" .maildisable "Name" .fossilsenable "Name" .misparam 1 2 3 .objparam 0 1 2 3 .var count
//   .hint 0 "Text" .objhint 1 0 tip
//   state First { spawn "Other.mis" savestate First action F(1, count) count = 0 count = other count = G(2)
//   transition G(count) == 2 { action H() count = 1 direct goto Last } } final state Last { } }
class AMissionParser : public AParser
{
public:
	AMissionParser();
	AMissionParser(const AMissionParser&) = delete;
	AMissionParser& operator=(const AMissionParser&) = delete;
	~AMissionParser() override;

	Toshi::TClass& GetClass() const override;

	// False if anything in the file is wrong.
	bool LoadMissionFile(AMissionController* controller, const Toshi::TCString& path, AMissionFSM* machine);

	static Toshi::TClass m_sClass;

protected:
	// What an argument was, if not a value. Our names.
	static constexpr unsigned int ARGUMENT_VARIABLE = 1; // its index is the value
	static constexpr unsigned int ARGUMENT_FUNCTION = 2; // its name is the value

	bool ParseMission();
	bool ParseState();
	// Null adds an action to the current state; a null name reads it from the file.
	bool ParseAction(AMissionFSMAction* action, const char* name);
	bool ParseTransition();
	bool ParseAssignment(AMissionFSMAction** action); // null adds it to the current state
	bool ParseArgument(AParam& value, unsigned int& kind, bool allowFunction);
	bool ParseSpawn();
	// All lines of a kind.
	bool ParseInfo();
	bool ParseSystemActive();
	bool ParseFeatureEnable();
	bool ParseFeatureDisable();
	bool ParseResearchDisable();
	bool ParseMailDisable();
	bool ParseFossilsEnable();
	bool ParseObjParam();
	bool ParseMisParam();
	bool ParseVars();
	// One line.
	bool ParseHint();
	bool ParseHintObj();
	bool ResolveTransitions();
	bool ResolveSaveStates();
	int GetVarIndex(const char* name); // -1 if there is none

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AMission::eMissionInfo StringToMissionInfo(const char* name) const; // 0 if it is unknown
	const Toshi::TCString& MissionInfoToString(AMission::eMissionInfo info) const;
	AGameController::GAMESYSTEMS StringToGameSystem(const char* name) const; // 0 if it is unknown
	const Toshi::TCString& GameSystemToString(AGameController::GAMESYSTEMS system) const;

	// Our names.
	AMissionFSMAction* AddSetupAction(const char* function, int arguments); // null if there is no such function
	bool ParseNames(const char* line, const char* function);
	bool ParseTexts(AParams& arguments, int first, int& read); // up to three texts or numbers

	AMissionFSM* m_pMachine;
	AMissionFSMState* m_pState; // the current one
	AMissionController* m_pController;
	Toshi::TNodeList<jpog::MissionStateName> m_oStateNames;
	Toshi::TNodeList<jpog::MissionTarget> m_oTargets;
	Toshi::TNodeList<jpog::MissionArgument> m_oArguments; // of the current action
	Toshi::TNodeList<jpog::MissionVariable> m_oVariables;
};

JPOG_ASSERT_SIZE(AMissionParser, 0x2160);
