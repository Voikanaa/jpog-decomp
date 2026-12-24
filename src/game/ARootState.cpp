#include "game/ARootState.h"

#include "game/AGUISystem.h"

using namespace Toshi;

// The states are never created by class, so their classes need no functions.
TClass ARootState::m_sClass("ARootState", &TObject::m_sClass, nullptr, nullptr, nullptr, nullptr, 0x10000);

TClass& ARootState::GetClass() const
{
	return m_sClass;
}

bool ARootState::ProcessInput(const TInputInterface::InputEvent*)
{
	return false;
}

bool ARootState::OnUpdate(float)
{
	return true;
}

void ARootState::OnInsertion()
{
}

void ARootState::OnRemoval()
{
}

void ARootState::OnActivate()
{
	AGUISystem::GetGUISystem()->GetScreen()->SetPointerVisible(true);
}

void ARootState::OnDeactivate()
{
}

void ARootState::TransferControl(ARootState* state)
{
	if (!state->ParentAllowed(*this))
	{
		m_pParent->TransferControl(state);
		return;
	}
	if (m_pChild == nullptr)
		OnDeactivate();
	else
		m_pChild->ExplicitDelete();
	m_pChild = state;
	state->m_pParent = this;
	state->OnInsertion();
	state->OnActivate();
}

void ARootState::RemoveSelf()
{
	ARootState* parent = m_pParent;
	ExplicitDelete();
	if (parent != nullptr)
	{
		parent->m_pChild = nullptr;
		parent->OnActivate();
	}
}

bool ARootState::ParentAllowed(ARootState&)
{
	return true;
}

ARootState* ARootState::GetCurrent()
{
	ARootState* state = this;
	while (state->m_pChild != nullptr)
		state = state->m_pChild;
	return state;
}

void ARootState::ExplicitDelete()
{
	ARootState* const end = m_pParent;
	ARootState* state = GetCurrent();
	state->OnDeactivate();
	while (state != end)
	{
		ARootState* parent = state->m_pParent;
		state->OnRemoval();
		delete state;
		state = parent;
	}
}
