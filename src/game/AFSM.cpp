#include "game/AFSM.h"

#include "game/AUnitBehaviour.h"

AFnPtrWrapper& AFnPtrWrapper::operator=(const AFnPtrWrapper& other) = default;

// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
AFunctionMap::AFunctionMap()
{
}

AFunctionMap::AFunctionMap(const AFunctionMap& other) = default;

AFunctionMap::~AFunctionMap() = default;

AFunctionMap& AFunctionMap::operator=(AFunctionMap& other) = default;

AFSMAction::AFSMAction() : m_pFunction(nullptr), m_uiFlags(0)
{
	// The original leaves m_pFunction unset.
}

AFSMAction::AFSMAction(const AFSMAction& other) = default;

AFSMAction::~AFSMAction() = default;

AFSMAction& AFSMAction::operator=(const AFSMAction& other) = default;

AFSMState* AFSMAction::ExecuteAction(AActiveUnit* unit)
{
	(unit->*m_pFunction->m_oFunction.m_pFunction)(m_oArguments);
	return nullptr;
}

// The original leaves these three unset.
AFSMTransition::AFSMTransition() : m_fnCompare(nullptr), m_pState(nullptr), m_pMachine(nullptr)
{
}

AFSMTransition::~AFSMTransition() = default;

AFSMState* AFSMTransition::ExecuteAction(AActiveUnit* unit)
{
	if (!m_pFunction)
		return m_pState;
	AParam result = (unit->*m_pFunction->m_oFunction.m_pFunction)(m_oArguments);
	return (result.*m_fnCompare)(m_oValue) ? m_pState : nullptr;
}

void AFSMTransition::ExecuteActionList(AActiveUnit* unit)
{
	for (AFSMAction* action = m_oActions.Begin(); action != m_oActions.End(); action = action->Next())
		action->ExecuteAction(unit);
}

AFSMState::AFSMState() = default;

AFSMState::~AFSMState() = default;

AFSMState* AFSMState::Update(AActiveUnit* unit, AUnitBehaviour* behaviour)
{
	for (AFSMAction* action = m_oActions.Begin(); action != m_oActions.End(); action = action->Next())
	{
		AFSMState* state = action->ExecuteAction(unit);
		if (!state)
			continue;
		auto* transition = static_cast<AFSMTransition*>(action); // no other action gives a state
		transition->ExecuteActionList(unit);
		if (transition->m_uiFlags & AFSMAction::FLAG_CALL)
		{
			behaviour->PushCall(transition->m_pMachine, state);
			state = transition->m_pMachine->m_oStates.Begin();
		}
		else if (transition->m_uiFlags & AFSMAction::FLAG_RETURN)
		{
			return behaviour->PopCall();
		}
		return transition->m_uiFlags & AFSMAction::FLAG_DIRECT ? state->Update(unit, behaviour) : state;
	}
	return this;
}

AFSMVar::AFSMVar() = default;

AFSMVar::AFSMVar(const AFSMVar& other) = default;

AFSMVar::~AFSMVar() = default;

AFSMVar& AFSMVar::operator=(AFSMVar& other) = default;

AFSM::AFSM() : m_pExitStart(nullptr), m_pExitEnd(nullptr)
{
}

AFSM::~AFSM() = default;

AUnitFSM::AUnitFSM() : m_apMachines{}
{
}

AUnitFSM::AUnitFSM(const AUnitFSM& other) = default;

AUnitFSM::~AUnitFSM() = default;

AUnitFSM& AUnitFSM::operator=(AUnitFSM& other) = default;
