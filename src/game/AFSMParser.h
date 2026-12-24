#pragma once

#include "game/AFSM.h"
#include "game/AParser.h"

class AUnitBehaviourMgr;

namespace jpog
{

struct FSMStateName : public Toshi::TNodeList<FSMStateName>::TNode
{
	Toshi::TCString name;
	AFSMState* state;
};

struct FSMTarget : public Toshi::TNodeList<FSMTarget>::TNode // the state that a transition leads to
{
	Toshi::TCString name;
	AFSMTransition* transition;
};

struct FSMArgument : public Toshi::TNodeList<FSMArgument>::TNode
{
	AParam value;
};

} // namespace jpog

// Reads the state machines of units (SimJP.exe), from the files Data/Units/Win/*.fsm:
//
//   machine Name { default state A { action F(1.0, true) transition G("x") == 2 { action H() direct goto B } } state B
//   { } }
class AFSMParser : public AParser
{
public:
	AFSMParser();
	AFSMParser(const AFSMParser&) = delete;
	AFSMParser& operator=(const AFSMParser&) = delete;
	~AFSMParser() override;

	Toshi::TClass& GetClass() const override;

	// False if anything in the file is wrong; the machine then has what came before that. `isCallable` machines return
	// to the machine that called them at the end of their exit.
	bool LoadFSMFile(AUnitBehaviourMgr* behaviours, const Toshi::TCString& path, AFSM* machine, bool isCallable);

	static Toshi::TClass m_sClass;

protected:
	// Everything after the word that names it. False if something is wrong.
	bool ParseMachine();
	bool ParseState();
	bool ParseAction(AFSMAction* action); // null adds one to the current state
	bool ParseTransition();
	bool ParseArgument(AParam& value, int(TSTDCALL* getConstant)(const char* name)); // can be null
	bool ParseVars();                                                                // unused
	bool ResolveTransitions();
	bool AddEndLink();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AFSM* m_pMachine;
	AFSMState* m_pState; // the current one
	AUnitBehaviourMgr* m_pBehaviours;
	Toshi::TNodeList<jpog::FSMStateName> m_oStateNames;
	Toshi::TNodeList<jpog::FSMTarget> m_oTargets;
	Toshi::TNodeList<jpog::FSMArgument> m_oArguments; // of the current action
};

JPOG_ASSERT_SIZE(AFSMParser, 0x2150);
