#include "game/ARootStateController.h"

#include "game/ARootState.h"

#include <new>

using namespace Toshi;

// The version is assumed, as for the placeholder tasks (ASystemTasks.h).
TClass ARootStateController::m_sClass("ARootStateController", &TTask::m_sClass, CreateObject, CreateObjectInPlace,
                                      InitialiseStatic, DeinitialiseStatic, 0x10000);

TClass& ARootStateController::GetClass() const
{
	return m_sClass;
}

bool ARootStateController::OnCreate()
{
	m_pBaseState = new ARootState();
	m_pBaseState->OnInsertion();
	m_pBaseState->OnActivate();
	return true;
}

bool ARootStateController::OnUpdate(float deltaTime)
{
	if (m_pBaseState != nullptr)
		m_pBaseState->GetCurrent()->OnUpdate(deltaTime);
	return true;
}

void ARootStateController::OnDestroy()
{
	if (m_pBaseState != nullptr)
		m_pBaseState->RemoveSelf();
	m_pBaseState = nullptr;
}

void ARootStateController::TransferControl(ARootState* state)
{
	m_pBaseState->GetCurrent()->TransferControl(state);
}

void ARootStateController::ReturnToState(const TClass& stateClass)
{
	m_pBaseState->GetCurrent()->ReturnToState(stateClass);
}

ARootState& ARootStateController::GetCurrentGameState()
{
	return *m_pBaseState->GetCurrent();
}

ARootState* ARootStateController::FindExistingState(const TClass& stateClass)
{
	ARootState* state = m_pBaseState->GetCurrent();
	while (state && !state->IsExactly(stateClass))
		state = state->GetParent();
	return state;
}

bool ARootStateController::ProcessInput(const TInputInterface::InputEvent* event)
{
	return GetCurrentGameState().ProcessInput(event);
}

TObject* TSTDCALL ARootStateController::CreateObject()
{
	return new ARootStateController();
}

TObject* TSTDCALL ARootStateController::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) ARootStateController();
}

void TSTDCALL ARootStateController::InitialiseStatic()
{
}

void TSTDCALL ARootStateController::DeinitialiseStatic()
{
}
