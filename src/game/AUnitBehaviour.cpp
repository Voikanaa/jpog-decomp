#include "game/AUnitBehaviour.h"

#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/AUnit.h"
#include "game/AUnitBehaviourMgr.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitBehaviour, TObject)

const unsigned short AUnitBehaviour::BEHAVIOURFLAG_CHANGING = 1;

AUnitBehaviour::AUnitBehaviour()
    : m_uiBehaviour(0), m_uiPrevBehaviour(0), m_pMachine(nullptr), m_uiFlags(0), m_pLookState(nullptr)
{
	for (jpog::UnitCall& call : m_aCalls)
		m_oFreeCalls.InsertTail(&call);
}

AUnitBehaviour::~AUnitBehaviour()
{
	while (!m_oFreeCalls.IsEmpty())
		m_oFreeCalls.Remove(m_oFreeCalls.Begin());
	while (!m_oCallStack.IsEmpty())
		m_oCallStack.Remove(m_oCallStack.Begin());
}

void AUnitBehaviour::Create(AActiveUnit* unit)
{
	m_pUnit = unit;
	m_pState = nullptr;
	m_pMachines = unit->GetUnitManager()->GetBehaviourManager()->GetUnitFSM(
	    TCString(unit->GetTypeInfo()->GetTypeName().GetCString().GetString(0)));
}

void AUnitBehaviour::ResetBehaviours()
{
	m_uiBehaviour = 0;
	m_uiPrevBehaviour = 0;
	m_pMachine = nullptr;
	m_uiFlags = 0;
	m_oFreeCalls.TakeAll(m_oCallStack);
	m_pState = nullptr;
	ClearLookFSM();
}

void AUnitBehaviour::Update()
{
	if (!m_pState)
		return;
	m_pState = m_pState->Update(m_pUnit, this);
	AAnimatableObject* object = m_pUnit->GetAnimatableObject();
	if (m_pLookState && object && object->IsRender())
		m_pLookState = m_pLookState->Update(m_pUnit, this);
}

bool AUnitBehaviour::SetBehaviour(unsigned int behaviour)
{
	if (!IsCallStackEmpty())
	{
		if (SetBehaviourInternal(m_oCallStack.Last()->machine))
			m_uiFlags &= ~BEHAVIOURFLAG_CHANGING;
		return false;
	}
	if (!SetBehaviourInternal(m_pMachines->m_apMachines[m_uiBehaviour]))
		return false;
	// The exit can have called another machine.
	if (!IsCallStackEmpty())
	{
		m_uiFlags &= ~BEHAVIOURFLAG_CHANGING;
		return false;
	}
	const AFSM* machine = m_pMachines->m_apMachines[behaviour];
	SetCurrentState(machine ? machine->m_oStates.Begin() : nullptr, behaviour);
	return true;
}

void AUnitBehaviour::ForceBehaviour(unsigned int behaviour)
{
	const AFSM* running = GetRunningMachine();
	m_pState = running ? running->m_pExitEnd : nullptr;
	if (m_pState)
		m_pState = m_pState->Update(m_pUnit, this);
	const AFSM* machine = m_pMachines->m_apMachines[behaviour];
	SetCurrentState(machine ? machine->m_oStates.Begin() : nullptr, behaviour);
	m_oFreeCalls.TakeAll(m_oCallStack);
}

void AUnitBehaviour::RunMachine(const AFSM* machine)
{
	SetCurrentState(machine->m_oStates.Begin(), m_uiBehaviour);
	m_pMachine = machine;
	m_oFreeCalls.TakeAll(m_oCallStack);
}

const AFSM* AUnitBehaviour::GetRunningMachine()
{
	return IsCallStackEmpty() ? m_pMachine : m_oCallStack.Last()->machine;
}

unsigned int AUnitBehaviour::GetPrevBehaviour() const
{
	return m_uiPrevBehaviour;
}

bool AUnitBehaviour::SetLookFSM(const TCString& name)
{
	const AFSM* machine = AUnitManager::GetUnitManager()->GetBehaviourManager()->GetFSM(name.GetString(0));
	if (!machine)
		return false;
	m_pLookState = machine->m_oStates.Begin();
	return true;
}

void AUnitBehaviour::ClearLookFSM()
{
	m_pLookState = nullptr;
}

void AUnitBehaviour::PushCall(AFSM* machine, AFSMState* returnState)
{
	jpog::UnitCall* call = m_oFreeCalls.Last();
	m_oFreeCalls.Remove(call);
	m_oCallStack.InsertTail(call);
	call->machine = machine;
	call->returnState = returnState;
	m_uiFlags &= ~BEHAVIOURFLAG_CHANGING;
}

AFSMState* AUnitBehaviour::PopCall()
{
	AFSMState* state = nullptr;
	if (m_oCallStack.Count() > 0)
	{
		jpog::UnitCall* call = m_oCallStack.Last();
		state = call->returnState;
		m_oCallStack.Remove(call);
		m_oFreeCalls.InsertTail(call);
	}
	m_uiFlags &= ~BEHAVIOURFLAG_CHANGING;
	return state;
}

bool AUnitBehaviour::IsCallStackEmpty()
{
	return m_oCallStack.Count() == 0;
}

AParams& AUnitBehaviour::GetPassedParams()
{
	return m_oPassedParams;
}

bool AUnitBehaviour::SetBehaviourInternal(AFSM* machine)
{
	if (!machine || !machine->m_pExitEnd)
		return true;
	const bool isDone = machine->m_pExitEnd == m_pState;
	if (!isDone && !(m_uiFlags & BEHAVIOURFLAG_CHANGING))
	{
		m_pState = machine->m_pExitStart;
		m_uiFlags |= BEHAVIOURFLAG_CHANGING;
	}
	Update();
	return isDone;
}

void AUnitBehaviour::SetCurrentState(AFSMState* state, unsigned int behaviour)
{
	m_pState = state;
	m_uiPrevBehaviour = m_uiBehaviour;
	m_uiBehaviour = behaviour;
	m_pMachine = m_pMachines->m_apMachines[behaviour];
	m_uiFlags &= ~BEHAVIOURFLAG_CHANGING;
}
