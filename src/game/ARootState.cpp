#include "game/ARootState.h"

#include "game/ADNAInventoryDialog.h"
#include "game/ADefaultState.h"
#include "game/AFeatureInfo.h"
#include "game/AFossilHuntDialog.h"
#include "game/AFossilMarketDialog.h"
#include "game/AGameMenuState.h"
#include "game/AInputMap.h"
#include "game/ALostControllerState.h"
#include "game/AMailReadingState.h"
#include "game/AModalDialogState.h"
#include "game/AParkEventSystem.h"
#include "game/APathLayingState.h"
#include "game/AResearchDialog.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(ARootState, TObject)

namespace
{

// Whether the mission has a feature, such as "Build".
bool IsAvailable(const char* feature)
{
	return jpog::GetFeatureInfo().IsFeatureAvailable(Toshi::TSystem::GetCStringPool()->Get(feature));
}

} // namespace

ARootState::ARootState() = default;
ARootState::~ARootState() = default;

// Input

void ARootState::ProcessControllerLoss(Toshi::TInputDevice*)
{
	TransferControlTemporary(new ALostControllerState());
}

bool ARootState::ProcessLostInput(const Toshi::TInputInterface::InputEvent*, AInputMap*)
{
	return true;
}

bool ARootState::ProcessInput(const Toshi::TInputInterface::InputEvent*, AInputMap*)
{
	return false;
}

bool ARootState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget*)
{
	// The states of the park open on top of its default state.
	const auto open = [this](ARootState* state) { ReturnToState(ADefaultState::m_sClass)->TransferControl(state); };
	const auto openDialog = [&](const char* feature, const TClass& dialogClass)
	{
		if (IsAvailable(feature))
			open(new AModalDialogState(&dialogClass));
	};
	if (jpog::HasGameController())
	{
		switch (command)
		{
		case AGUICommands::COMMAND_BUILD:
			if (IsAvailable("Build"))
				open(new AGameMenuState(Toshi::TSystem::GetCStringPool()->Get("ParkManager_Build")));
			return true;
		case AGUICommands::COMMAND_PATH_MODE:
			if (IsAvailable("Path"))
				open(new APathLayingState(nullptr));
			return true;
		case AGUICommands::COMMAND_MAIL:
			if (IsAvailable("Mail") && !AParkEventSystem::GetParkEventSystem()->IsFolderSetEmpty())
				open(new AMailReadingState());
			return true;
		case AGUICommands::COMMAND_GOTO_RESEARCH:
			openDialog("AResearchDialog", AResearchDialog::m_sClass);
			return true;
		case AGUICommands::COMMAND_GOTO_FSL_HUNT:
			openDialog("AFossilHuntDialog", AFossilHuntDialog::m_sClass);
			return true;
		case AGUICommands::COMMAND_GOTO_DNA_LAB:
			openDialog("ADNAInventoryDialog", ADNAInventoryDialog::m_sClass);
			return true;
		case AGUICommands::COMMAND_GOTO_FSL_MARKET:
			openDialog("AFossilMarketDialog", AFossilMarketDialog::m_sClass);
			return true;
		default:
			break;
		}
	}
	const bool isExit = command == AGUICommands::COMMAND_CANCEL || command == AGUICommands::COMMAND_BACK ||
	                    command == AGUICommands::COMMAND_CLOSE;
	if (!isExit || !m_bAllowExit)
		return false;
	RemoveSelf();
	return true;
}

bool ARootState::IsInput(int doodad, AGUICommands::eSimJPCommandEnum command)
{
	return AInputMap::GetInputMap()->IsInput(doodad, command) || InputToCommand(doodad) == command;
}

AGUICommands::eSimJPCommandEnum ARootState::InputToCommand(int doodad)
{
	constexpr AGUICommands::eSimJPCommandEnum BUTTON_COMMANDS[AGUIGameHUD::CONTEXT_BUTTON_COUNT] = {
	    AGUICommands::COMMAND_CONTEXT1, AGUICommands::COMMAND_CONTEXT2, AGUICommands::COMMAND_CONTEXT3,
	    AGUICommands::COMMAND_CONTEXT4};
	for (int i = 0; i < AGUIGameHUD::CONTEXT_BUTTON_COUNT; ++i)
		if (AInputMap::GetInputMap()->IsInput(doodad, BUTTON_COMMANDS[i]))
			return jpog::HudView{m_oHUD}.GetCommand(i);
	return AGUICommands::COMMAND_NOT_FOUND;
}

void ARootState::SetAllowExit(bool isAllowed)
{
	m_bAllowExit = isAllowed;
	m_oHUD.SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_1,
	                         isAllowed ? AGUICommands::COMMAND_CLOSE : AGUICommands::COMMAND_NONE);
}

// What subclasses do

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
	jpog::SetPointerVisible(true);
	m_oHUD.OnActivate();
}

void ARootState::OnDeactivate()
{
	m_oHUD.OnDeactivate();
	jpog::StopKeyRepeats();
}

void ARootState::Render()
{
}

bool ARootState::ParentAllowed(ARootState&)
{
	return true;
}

void ARootState::FlushUnitProxy()
{
}

// The stack

void ARootState::TransferControlTemporary(ARootState* state)
{
	m_pChild = state;
	state->m_bTemporary = true;
	state->SetParent(*this);
	state->OnInsertion();
	state->OnActivate();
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
	state->SetParent(*this);
	state->OnInsertion();
	state->OnActivate();
}

void ARootState::RemoveSelf()
{
	ARootState* parent = m_pParent;
	const bool isTemporary = m_bTemporary; // the original reads it from the deleted state
	ExplicitDelete();
	if (parent == nullptr)
		return;
	parent->m_pChild = nullptr;
	if (isTemporary)
		parent->m_oHUD.OnActivate();
	else
		parent->OnActivate();
}

ARootState* ARootState::ReturnToState(const TClass& stateClass)
{
	ARootState* state = this;
	while (!state->IsA(stateClass))
		state = state->m_pParent;
	state->RemoveChild();
	return state;
}

ARootState* ARootState::ReturnToExactState(const TClass& stateClass)
{
	ARootState* state = m_pParent;
	while (!state->IsExactly(stateClass))
		state = state->m_pParent;
	state->RemoveChild();
	return state;
}

bool ARootState::ReturnToFrontEnd()
{
	GetCurrent().ReturnToExactState(ARootState::m_sClass)->TransferControl(jpog::CreateMainMenuState());
	return true;
}

bool ARootState::AddChild(ARootState& state)
{
	if (m_pChild != nullptr)
		return false;
	OnDeactivate();
	m_pChild = &state;
	state.SetParent(*this);
	state.OnInsertion();
	state.OnActivate();
	return true;
}

bool ARootState::RemoveChild()
{
	if (m_pChild == nullptr)
		return false;
	ARootState* child = m_pChild;
	const bool isTemporary = child->m_bTemporary; // the original reads it from the deleted state
	m_pChild = nullptr;
	child->ExplicitDelete();
	if (isTemporary)
		m_oHUD.OnActivate();
	else
		OnActivate();
	return true;
}

ARootState& ARootState::GetCurrent()
{
	ARootState* state = this;
	while (state->m_pChild != nullptr)
		state = state->m_pChild;
	return *state;
}

ARootState* ARootState::GetParent() const
{
	return m_pParent;
}

void ARootState::SetParent(ARootState& parent)
{
	m_pParent = &parent;
}

void ARootState::ExplicitDelete()
{
	ARootState* const end = m_pParent;
	ARootState* state = &GetCurrent();
	state->OnDeactivate();
	while (state != end)
	{
		ARootState* parent = state->m_pParent;
		state->OnRemoval();
		delete state;
		state = parent;
	}
}

AGUIGameHUD& ARootState::GetHUDState()
{
	return m_oHUD;
}

void ARootState::PlayTransitionSound(int sound)
{
	ARootStateController::GetRootStateController()->PlayTransitionSound(sound);
}
