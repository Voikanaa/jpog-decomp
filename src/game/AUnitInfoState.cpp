#include "game/AUnitInfoState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AGUISystem.h"
#include "game/AUnit.h"
#include "game/AUnitDialog.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AUnitInfoState)
JPOG_DEFINE_CLASS_COMMON(AUnitInfoState, ASelectState)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x4414B);
constexpr int SOUND_OPEN = 6;
constexpr int SOUND_CLOSE = 2;

} // namespace

// It needs a unit.
TObject* TSTDCALL AUnitInfoState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AUnitInfoState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AUnitInfoState::AUnitInfoState(Toshi::TManagedPtr<AUnitProxy> unit)
    : ASelectState(unit), m_pDialog(static_cast<AUnitDialog*>(unit->GetUnit()->GetDialog()))
{
	if (m_pDialog)
		m_pDialog->AttachUnit(unit);
	else
		m_oUnitName = unit->GetUnit()->GetScreenName().GetLocalisedString();
}

AUnitInfoState::AUnitInfoState(Toshi::TManagedPtr<AUnitProxy> unit, const TClass* dialogClass)
    : ASelectState(unit),
      m_pDialog(static_cast<AUnitDialog*>(AGUISystem::GetGUISystem()->GetCachedGameDialog(dialogClass)))
{
	m_pDialog->AttachUnit(unit);
}

AUnitInfoState::~AUnitInfoState() = default;

bool AUnitInfoState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	AUnit* unit = m_pUnit ? m_pUnit->GetUnit() : nullptr;
	if (!unit || !m_pDialog)
		return true;
	unit->GetOrders(); // which creates them
	if (m_pDialog->ProcessCommand(command, widget))
		return true;

	const auto execute = [this, unit](AGUIGameHUD::ContextButton button)
	{
		const AUnitOrder* order = GetContextButtonOrder(button);
		return order && order->is_allowed(unit) && order->execute(unit);
	};
	switch (command)
	{
	case AGUICommands::COMMAND_CANCEL:
		RemoveSelf();
		return true;
	case AGUICommands::COMMAND_CONTEXT2:
		return execute(AGUIGameHUD::CONTEXT_BUTTON_2);
	case AGUICommands::COMMAND_CONTEXT3:
		return execute(AGUIGameHUD::CONTEXT_BUTTON_3);
	case AGUICommands::COMMAND_CONTEXT4:
		return execute(AGUIGameHUD::CONTEXT_BUTTON_4);
	case AGUICommands::COMMAND_TOGGLE_HUD:
		return true;
	default:
		return ASelectState::ProcessCommand(command, widget);
	}
}

bool AUnitInfoState::OnUpdate(float deltaTime)
{
	return ASelectState::OnUpdate(deltaTime);
}

void AUnitInfoState::OnInsertion()
{
	ASelectState::OnInsertion();
	SetAllowTranslate(false);
	AGUISystem* gui = AGUISystem::GetGUISystem();
	if (m_pDialog)
	{
		GetHUDState().SetHUD(HUD_COMPONENTS);
	}
	else
	{
		GetHUDState().AddToHUD(AGUISystem::HUD_ERROR_MESSAGE);
		gui->SetFeatureNAMessage(m_oUnitName);
	}
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_CLOSE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE);
	if (m_pUnit && m_pDialog)
	{
		gui->ActivateDialog(m_pDialog, m_pDialog->GetLocation());
		m_pDialog->GetGUIDialog()->RequestFocus();
	}
}

void AUnitInfoState::OnRemoval()
{
	if (m_pDialog)
		AGUISystem::GetGUISystem()->DeactivateDialog(m_pDialog);
	ASelectState::OnRemoval();
}

// The unit is to the side of the dialog.
void AUnitInfoState::OnActivate()
{
	ASelectState::OnActivate();
	PlayTransitionSound(SOUND_OPEN);
	if (!m_pUnit || !m_pDialog)
		return;
	m_pDialog->GetGUIDialog()->RequestFocus();
	if (m_pDialog->GetLocation() == AGUISystem::DIALOG_RIGHT)
		ACameraManager::GetCameraManager()->GetActiveCamera()->SetProjectionCentre(0.25f, 0.5f, true);
}

void AUnitInfoState::OnDeactivate()
{
	PlayTransitionSound(SOUND_CLOSE);
	ACameraManager::GetCameraManager()->GetActiveCamera()->SetProjectionCentre(0.5f, 0.5f, true);
	ASelectState::OnDeactivate();
}

AUnitDialog* AUnitInfoState::GetActiveDialog()
{
	return m_pDialog;
}

bool AUnitInfoState::ProcessMoreInfo(Toshi::TInputInterface::EventType)
{
	return false;
}

void AUnitInfoState::UpdateSelection()
{
	AUnit* unit = m_pUnit ? m_pUnit->GetUnit() : nullptr;
	if (!unit)
		return;
	if (m_pDialog)
		m_pDialog->AttachUnit(m_pUnit);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
	ClearContextButtonOrders();
	SetContextButtonOrder(AGUIGameHUD::CONTEXT_BUTTON_3, unit, AUnitOrder::TYPE_DIALOG_3);
	SetContextButtonOrder(AGUIGameHUD::CONTEXT_BUTTON_4, unit, AUnitOrder::TYPE_DIALOG_4);
	SetContextButtonOrder(AGUIGameHUD::CONTEXT_BUTTON_2, unit, AUnitOrder::TYPE_DIALOG_2);
}
