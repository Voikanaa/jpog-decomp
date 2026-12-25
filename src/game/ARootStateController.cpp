#include "game/ARootStateController.h"

#include "game/AInputMap.h"
#include "game/ARootState.h"
#include "game/ASoundManager.h"
#include "game/StateLink.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TInputInterface;
using Toshi::TObject;
using Toshi::TTask;

JPOG_DEFINE_CLASS(ARootStateController, TTask)

namespace
{

constexpr int NO_SOUND = -1;

ARootStateController* s_pController = nullptr;

} // namespace

ARootStateController::ARootStateController() : m_iTransitionSound(NO_SOUND)
{
	s_pController = this;
}

ARootStateController::~ARootStateController()
{
	s_pController = nullptr;
}

ARootStateController* TSTDCALL ARootStateController::GetRootStateController()
{
	return s_pController;
}

bool ARootStateController::OnCreate()
{
	m_pBaseState = new ARootState();
	m_pBaseState->OnInsertion();
	m_pBaseState->OnActivate();
	SetupToolBarHUD();
	return true;
}

bool ARootStateController::OnUpdate(float deltaTime)
{
	if (m_pBaseState != nullptr)
	{
		ARootState& state = GetCurrentGameState();
		AGUIGameHUD& hud = state.GetHUDState();
		const float hintEnd = jpog::HudView{hud}.GetHintEndTime();
		if (hintEnd > 0.0f && GetScheduler()->GetTotalTime() > hintEnd)
			hud.SetHintMessage(Toshi::TLString(), 0.0f);
		state.OnUpdate(deltaTime);
	}
	if (m_iTransitionSound != NO_SOUND)
	{
		ASoundManager::GetInstance()->PlaySound(m_iTransitionSound);
		m_iTransitionSound = NO_SOUND;
	}
	return true;
}

void ARootStateController::OnDestroy()
{
	jpog::DeleteToolbar(m_pToolbar);
	m_pBaseState->RemoveSelf();
	m_pBaseState = nullptr;
}

bool ARootStateController::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	ARootState& state = GetCurrentGameState();
	if (state.ProcessInput(event, map))
		return true;
	if (event->GetEventType() != TInputInterface::EVENT_BUTTON_DOWN &&
	    event->GetEventType() != TInputInterface::EVENT_BUTTON_REPEAT)
		return false;
	const int doodad = event->GetDoodad();
	auto position = map->FindInputMapping(doodad);
	for (AGUICommands::eSimJPCommandEnum command = map->GetNextInputMapping(doodad, position);
	     command != AGUICommands::COMMAND_NOT_FOUND; command = map->GetNextInputMapping(doodad, position))
	{
		if (state.ProcessCommand(command, nullptr))
			return true;
	}
	const AGUICommands::eSimJPCommandEnum command = state.InputToCommand(doodad);
	return command != AGUICommands::COMMAND_NOT_FOUND && command != AGUICommands::COMMAND_NONE &&
	       state.ProcessCommand(command, nullptr);
}

void ARootStateController::SetupToolBarHUD()
{
	m_pToolbar = jpog::CreateToolbar();
}

AToolbarHudElement* ARootStateController::GetToolbarHudElement()
{
	return m_pToolbar;
}

void ARootStateController::Render()
{
	GetCurrentGameState().Render();
}

void ARootStateController::PlayTransitionSound(int sound)
{
	if (m_iTransitionSound == NO_SOUND)
		m_iTransitionSound = sound;
}

ARootState* ARootStateController::GetBaseAppState()
{
	return m_pBaseState;
}

ARootState& ARootStateController::GetCurrentGameState()
{
	return m_pBaseState->GetCurrent();
}

AGUIGameHUD& ARootStateController::GetCurrentHUDState()
{
	return GetCurrentGameState().GetHUDState();
}

ARootState* ARootStateController::GetState(const TClass& stateClass)
{
	ARootState* state = &GetCurrentGameState();
	while (state != nullptr && !state->IsA(stateClass))
		state = state->GetParent();
	return state;
}

ARootState* ARootStateController::FindExistingState(const TClass& stateClass)
{
	ARootState* state = &GetCurrentGameState();
	while (state != nullptr && !state->IsExactly(stateClass))
		state = state->GetParent();
	return state;
}

void ARootStateController::TransferControl(ARootState* state)
{
	GetCurrentGameState().TransferControl(state);
}

void ARootStateController::ReturnToState(const TClass& stateClass)
{
	GetCurrentGameState().ReturnToState(stateClass);
}

void ARootStateController::FlushUnitProxies()
{
	for (ARootState* state = &GetCurrentGameState(); state != nullptr; state = state->GetParent())
		state->FlushUnitProxy();
}
