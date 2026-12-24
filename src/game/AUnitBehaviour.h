#pragma once

#include "game/ADinoBehaviourLOD.h"
#include "game/AFSM.h"

namespace jpog
{

struct UnitCall : public Toshi::TNodeList<UnitCall>::TNode // of another machine
{
	AFSM* machine;
	AFSMState* returnState;
};

} // namespace jpog

// Runs the state machines of a unit (SimJP.exe): one per behaviour, which is a drive's number.
class AUnitBehaviour : public Toshi::TObject
{
public:
	AUnitBehaviour();
	AUnitBehaviour(const AUnitBehaviour&) = delete;
	AUnitBehaviour& operator=(const AUnitBehaviour&) = delete;
	~AUnitBehaviour() override;

	Toshi::TClass& GetClass() const override;

	void Create(AActiveUnit* unit);
	void ResetBehaviours();
	void Update();

	// Runs the exit of the current machine first, over several updates. True once the new one runs; call it again until
	// then.
	bool SetBehaviour(unsigned int behaviour);
	void ForceBehaviour(unsigned int behaviour);                // at once
	void RunMachine(const AFSM* machine);                       // instead of the behaviour's
	const AFSM* GetRunningMachine();                            // can be null
	unsigned int GetBehaviour() const { return m_uiBehaviour; } // our name
	unsigned int GetPrevBehaviour() const;

	// A second machine that runs at the same time, only for units that are drawn. False if there is none with this
	// name.
	bool SetLookFSM(const Toshi::TCString& name);
	void ClearLookFSM();

	// Calls of other machines, at most 16 (the original crashes with more). PopCall gives the state to go on with, null
	// without a call.
	void PushCall(AFSM* machine, AFSMState* returnState);
	AFSMState* PopCall();
	bool IsCallStackEmpty();

	AParams& GetPassedParams();

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static constexpr int MAX_CALLS = 16; // our name
	static const unsigned short BEHAVIOURFLAG_CHANGING;

	bool SetBehaviourInternal(AFSM* machine); // true if the machine has no exit or has done it
	void SetCurrentState(AFSMState* state, unsigned int behaviour);

	AActiveUnit* m_pUnit;
	unsigned int m_uiBehaviour;
	unsigned int m_uiPrevBehaviour;
	const AFSM* m_pMachine; // without the calls; can be null
	AFSMState* m_pState;    // null: does nothing
	AUnitFSM* m_pMachines;
	unsigned short m_uiFlags;
	ADinoBehaviourLOD m_oLOD;
	AParams m_oPassedParams;
	jpog::UnitCall m_aCalls[MAX_CALLS];
	// Neither owns its nodes.
	Toshi::TNodeList<jpog::UnitCall> m_oCallStack;
	Toshi::TNodeList<jpog::UnitCall> m_oFreeCalls;
	AFSMState* m_pLookState; // null: no such machine
};

JPOG_ASSERT_SIZE(AUnitBehaviour, 0x19C);
