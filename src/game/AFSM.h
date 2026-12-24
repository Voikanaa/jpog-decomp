#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AParam.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"

class JPOG_MULTIPLE_INHERITANCE AActiveUnit;
class AUnitBehaviour;
struct AFSM;
struct AFSMState;

// The state machines that units run (SimJP.exe), from the `.fsm` files in Data/Units; AFSMParser reads them.

// A function of a unit that state machines can call.
struct AFnPtrWrapper
{
	using Function = AParam (AActiveUnit::*)(const AParams& arguments); // our names

	AFnPtrWrapper() = default; // leaves the pointer unset
	AFnPtrWrapper(const AFnPtrWrapper& other) = default;
	AFnPtrWrapper& operator=(const AFnPtrWrapper& other);

	Function m_pFunction;
};

JPOG_ASSERT_SIZE(AFnPtrWrapper, 8);

// Such a function and its name in the files.
struct AFunctionMap : public Toshi::TNodeList<AFunctionMap>::TNode
{
	using GetConstant = int(TSTDCALL*)(const char* name); // our name

	AFunctionMap(); // leaves the functions unset
	AFunctionMap(const AFunctionMap& other);
	~AFunctionMap();

	AFunctionMap& operator=(AFunctionMap& other);

	Toshi::TCString m_sName;
	AFnPtrWrapper m_oFunction;
	GetConstant m_fnGetConstant; // the number that a string argument stands for; can be null
};

JPOG_ASSERT_SIZE(AFunctionMap, 0x28);

// A call that a state makes at every update.
struct AFSMAction : public Toshi::TNodeList<AFSMAction>::TNode
{
	// Only for transitions. Our names.
	enum Flags : unsigned char
	{
		FLAG_DIRECT = 1, // updates the new state at once
		FLAG_CALL = 2,   // runs another machine first
		FLAG_RETURN = 4  // goes back to the machine that called this one
	};

	AFSMAction();
	AFSMAction(const AFSMAction& other);
	virtual ~AFSMAction();

	AFSMAction& operator=(const AFSMAction& other);

	// Gives the state to change to, or null to stay. Only transitions change it.
	virtual AFSMState* ExecuteAction(AActiveUnit* unit);

	AFunctionMap* m_pFunction;
	AParams m_oArguments;
	unsigned char m_uiFlags;
};

JPOG_ASSERT_SIZE(AFSMAction, 0x24);

// Changes the state if its function gives the right value, or always if it has no function.
struct AFSMTransition : public AFSMAction
{
	using Compare = bool (AParam::*)(const AParam& other); // our name

	AFSMTransition();
	~AFSMTransition() override;

	AFSMState* ExecuteAction(AActiveUnit* unit) override;
	virtual void ExecuteActionList(AActiveUnit* unit); // when the state changes

	AParam m_oValue;
	Compare m_fnCompare; // the function's result with m_oValue
	AFSMState* m_pState;
	AFSM* m_pMachine; // only set with FLAG_CALL
	Toshi::TNodeList<AFSMAction> m_oActions;
};

JPOG_ASSERT_SIZE(AFSMTransition, 0x48);

struct AFSMState : public Toshi::TNodeList<AFSMState>::TNode
{
	AFSMState();
	~AFSMState();

	// Gives the state for the next update.
	AFSMState* Update(AActiveUnit* unit, AUnitBehaviour* behaviour);

	Toshi::TNodeList<AFSMAction> m_oActions; // also the transitions
};

JPOG_ASSERT_SIZE(AFSMState, 0x1C);

// Read from the files, but nothing uses it.
struct AFSMVar : public Toshi::TNodeList<AFSMVar>::TNode
{
	AFSMVar();
	AFSMVar(const AFSMVar& other);
	~AFSMVar();

	AFSMVar& operator=(AFSMVar& other);

	Toshi::TCString m_sName;
	AParam m_oValue;
};

JPOG_ASSERT_SIZE(AFSMVar, 0x1C);

struct AFSM : public Toshi::TNodeList<AFSM>::TNode
{
	AFSM();
	~AFSM();

	Toshi::TCString m_sName;
	Toshi::TNodeList<AFSMState> m_oStates; // the default one first
	// Runs before the unit changes its behaviour, until it reaches the end. A machine has both or neither.
	AFSMState* m_pExitStart;
	AFSMState* m_pExitEnd;
	Toshi::TNodeList<AFSMVar> m_oVars;
};

JPOG_ASSERT_SIZE(AFSM, 0x3C);

// The machines of a type of unit, by drive.
struct AUnitFSM : public Toshi::TNodeList<AUnitFSM>::TNode
{
	static constexpr int MAX_BEHAVIOURS = 26; // our name

	AUnitFSM();
	AUnitFSM(const AUnitFSM& other);
	~AUnitFSM();

	AUnitFSM& operator=(AUnitFSM& other);

	Toshi::TCString m_sName;
	AFSM* m_apMachines[MAX_BEHAVIOURS]; // can be null
};

JPOG_ASSERT_SIZE(AUnitFSM, 0x7C);
