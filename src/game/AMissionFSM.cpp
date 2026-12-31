#include "game/AMissionFSM.h"

#include "game/AMission.h"

AMissionFnPtrWrapper& AMissionFnPtrWrapper::operator=(const AMissionFnPtrWrapper& other) = default;

// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
AMissionFnMap::AMissionFnMap()
{
}

AMissionFnMap::AMissionFnMap(const AMissionFnMap& other) = default;

AMissionFnMap::~AMissionFnMap() = default;

AMissionFnMap& AMissionFnMap::operator=(AMissionFnMap& other) = default;

namespace
{

AParam Call(AMission* mission, const AMissionFnMap* function, const AParams& arguments)
{
	return (mission->*function->m_oFunction.m_pFunction)(arguments, mission->GetVars());
}

} // namespace

// The original leaves the function unset, here and below also the variables and the state.
AMissionFSMAction::AMissionFSMAction() : m_pFunction(nullptr), m_uiFlags(0)
{
}

AMissionFSMAction::AMissionFSMAction(const AMissionFSMAction& other) = default;

AMissionFSMAction::~AMissionFSMAction() = default;

AMissionFSMAction& AMissionFSMAction::operator=(const AMissionFSMAction& other) = default;

AMissionFSMState* AMissionFSMAction::ExecuteAction(AMission* mission)
{
	Call(mission, m_pFunction, m_oArguments);
	return nullptr;
}

AMissionFSMAssignDirect::AMissionFSMAssignDirect() : m_iVariable(0)
{
}

AMissionFSMAssignDirect::AMissionFSMAssignDirect(const AMissionFSMAssignDirect& other) = default;

AMissionFSMAssignDirect::~AMissionFSMAssignDirect() = default;

AMissionFSMAssignDirect& AMissionFSMAssignDirect::operator=(const AMissionFSMAssignDirect& other) = default;

AMissionFSMState* AMissionFSMAssignDirect::ExecuteAction(AMission* mission)
{
	mission->GetVars().SetParam(m_iVariable, m_oValue);
	return nullptr;
}

AMissionFSMAssignFromVar::AMissionFSMAssignFromVar() : m_iVariable(0), m_iSource(0)
{
}

AMissionFSMAssignFromVar::AMissionFSMAssignFromVar(const AMissionFSMAssignFromVar& other) = default;

AMissionFSMAssignFromVar::~AMissionFSMAssignFromVar() = default;

AMissionFSMAssignFromVar& AMissionFSMAssignFromVar::operator=(const AMissionFSMAssignFromVar& other) = default;

AMissionFSMState* AMissionFSMAssignFromVar::ExecuteAction(AMission* mission)
{
	AParams& variables = mission->GetVars();
	variables.SetParam(m_iVariable, variables.GetParam(m_iSource));
	return nullptr;
}

AMissionFSMAssignFromFn::AMissionFSMAssignFromFn() : m_iVariable(0)
{
}

AMissionFSMAssignFromFn::AMissionFSMAssignFromFn(const AMissionFSMAssignFromFn& other) = default;

AMissionFSMAssignFromFn::~AMissionFSMAssignFromFn() = default;

AMissionFSMAssignFromFn& AMissionFSMAssignFromFn::operator=(const AMissionFSMAssignFromFn& other) = default;

AMissionFSMState* AMissionFSMAssignFromFn::ExecuteAction(AMission* mission)
{
	mission->GetVars().SetParam(m_iVariable, Call(mission, m_pFunction, m_oArguments));
	return nullptr;
}

AMissionFSMTransition::AMissionFSMTransition() : m_pSecondFunction(nullptr), m_fnCompare(nullptr), m_pState(nullptr)
{
}

AMissionFSMTransition::~AMissionFSMTransition() = default;

AMissionFSMState* AMissionFSMTransition::ExecuteAction(AMission* mission)
{
	if (!m_pFunction)
		return m_pState;
	AParam first = Call(mission, m_pFunction, m_oArguments);
	const AParam second = Call(mission, m_pSecondFunction, m_oSecondArguments);
	return (first.*m_fnCompare)(second) ? m_pState : nullptr;
}

void AMissionFSMTransition::ExecuteActionList(AMission* mission)
{
	for (AMissionFSMAction* action = m_oActions.Begin(); action != m_oActions.End(); action = action->Next())
		action->ExecuteAction(mission);
}

AMissionFSMState::AMissionFSMState() : m_pSaveState(nullptr)
{
}

AMissionFSMState::~AMissionFSMState() = default;

AMissionFSMState* AMissionFSMState::Update(AMission* mission)
{
	for (AMissionFSMAction* action = m_oActions.Begin(); action != m_oActions.End(); action = action->Next())
	{
		AMissionFSMState* state = action->ExecuteAction(mission);
		if (!state)
			continue;
		auto* transition = static_cast<AMissionFSMTransition*>(action); // no other action gives a state
		transition->ExecuteActionList(mission);
		return transition->m_uiFlags & AMissionFSMAction::FLAG_DIRECT ? state->Update(mission) : state;
	}
	return this;
}

AMissionFSM::AMissionFSM() : m_pFinal(nullptr), m_iNumVariables(0)
{
}

AMissionFSM::~AMissionFSM() = default;
