#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AParam.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"

class JPOG_MULTIPLE_INHERITANCE AMission;
struct AMissionFSMState;

// The scripts that missions run (SimJP.exe), from the `.mis` files in Data/Missions; AMissionParser reads them. They
// are like the state machines of units (AFSM.h), but have variables and can use a function's result.

// A function of a mission that scripts can call.
struct AMissionFnPtrWrapper
{
	using Function = AParam (AMission::*)(const AParams& arguments, AParams& variables); // our name

	AMissionFnPtrWrapper() = default; // leaves the pointer unset
	AMissionFnPtrWrapper(Function function) : m_pFunction(function) {}
	AMissionFnPtrWrapper(const AMissionFnPtrWrapper& other) = default;
	AMissionFnPtrWrapper& operator=(const AMissionFnPtrWrapper& other);

	Function m_pFunction;
};

JPOG_ASSERT_SIZE(AMissionFnPtrWrapper, 8);

// Such a function and its name in the files.
struct AMissionFnMap : public Toshi::TNodeList<AMissionFnMap>::TNode
{
	AMissionFnMap(); // leaves the function unset
	AMissionFnMap(const AMissionFnMap& other);
	~AMissionFnMap();

	AMissionFnMap& operator=(AMissionFnMap& other);

	Toshi::TCString m_sName;
	AMissionFnPtrWrapper m_oFunction;
};

JPOG_ASSERT_SIZE(AMissionFnMap, 0x20);

// A call that a state makes at every update.
struct AMissionFSMAction : public Toshi::TNodeList<AMissionFSMAction>::TNode
{
	static constexpr unsigned char FLAG_DIRECT = 1; // only for transitions: updates the new state at once. Our name

	AMissionFSMAction();
	AMissionFSMAction(const AMissionFSMAction& other);
	virtual ~AMissionFSMAction();

	AMissionFSMAction& operator=(const AMissionFSMAction& other);

	// Gives the state to change to, or null to stay. Only transitions change it.
	virtual AMissionFSMState* ExecuteAction(AMission* mission);

	AMissionFnMap* m_pFunction;
	AParams m_oArguments;
	unsigned char m_uiFlags;
};

JPOG_ASSERT_SIZE(AMissionFSMAction, 0x24);

// variable = 5
struct AMissionFSMAssignDirect : public AMissionFSMAction
{
	AMissionFSMAssignDirect();
	AMissionFSMAssignDirect(const AMissionFSMAssignDirect& other);
	~AMissionFSMAssignDirect() override;

	AMissionFSMAssignDirect& operator=(const AMissionFSMAssignDirect& other);

	AMissionFSMState* ExecuteAction(AMission* mission) override;

	int m_iVariable;
	AParam m_oValue;
};

JPOG_ASSERT_SIZE(AMissionFSMAssignDirect, 0x30);

// variable = other
struct AMissionFSMAssignFromVar : public AMissionFSMAction
{
	AMissionFSMAssignFromVar();
	AMissionFSMAssignFromVar(const AMissionFSMAssignFromVar& other);
	~AMissionFSMAssignFromVar() override;

	AMissionFSMAssignFromVar& operator=(const AMissionFSMAssignFromVar& other);

	AMissionFSMState* ExecuteAction(AMission* mission) override;

	int m_iVariable;
	int m_iSource;
};

JPOG_ASSERT_SIZE(AMissionFSMAssignFromVar, 0x2C);

// variable = Function(arguments)
struct AMissionFSMAssignFromFn : public AMissionFSMAction
{
	AMissionFSMAssignFromFn();
	AMissionFSMAssignFromFn(const AMissionFSMAssignFromFn& other);
	~AMissionFSMAssignFromFn() override;

	AMissionFSMAssignFromFn& operator=(const AMissionFSMAssignFromFn& other);

	AMissionFSMState* ExecuteAction(AMission* mission) override;

	int m_iVariable;
};

JPOG_ASSERT_SIZE(AMissionFSMAssignFromFn, 0x28);

// Changes the state if two functions give the right values, or always if it has none.
struct AMissionFSMTransition : public AMissionFSMAction
{
	using Compare = bool (AParam::*)(const AParam& other); // our name

	AMissionFSMTransition();
	~AMissionFSMTransition() override;

	AMissionFSMState* ExecuteAction(AMission* mission) override;
	virtual void ExecuteActionList(AMission* mission); // when the state changes

	AMissionFnMap* m_pSecondFunction;
	AParams m_oSecondArguments;
	Compare m_fnCompare;
	AMissionFSMState* m_pState;
	int m_i3C = 0; // unused
	Toshi::TNodeList<AMissionFSMAction> m_oActions;
};

JPOG_ASSERT_SIZE(AMissionFSMTransition, 0x50);

struct AMissionFSMState : public Toshi::TNodeList<AMissionFSMState>::TNode
{
	AMissionFSMState();
	AMissionFSMState(const AMissionFSMState&) = delete;
	AMissionFSMState& operator=(const AMissionFSMState&) = delete;
	~AMissionFSMState();

	// Gives the state for the next update.
	AMissionFSMState* Update(AMission* mission);

	Toshi::TNodeList<AMissionFSMAction> m_oActions; // also the transitions
	AMissionFSMState* m_pSaveState;                 // where a saved game goes on
	Toshi::TPCString m_sName;
};

JPOG_ASSERT_SIZE(AMissionFSMState, 0x24);

struct AMissionFSM : public Toshi::TNodeList<AMissionFSM>::TNode
{
	AMissionFSM();
	AMissionFSM(const AMissionFSM&) = delete;
	AMissionFSM& operator=(const AMissionFSM&) = delete;
	~AMissionFSM();

	Toshi::TCString m_sName;
	Toshi::TCString m_sPath;
	AMissionFSMState m_oSetup;                    // runs once, when the mission starts
	AMissionFSMState* m_pFinal;                   // the mission is won there
	Toshi::TNodeList<AMissionFSMState> m_oStates; // the first one is where the mission starts
	int m_iNumVariables;
};

JPOG_ASSERT_SIZE(AMissionFSM, 0x58);
