#include "game/ALostControllerState.h"

#include "game/AParkManager.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ALostControllerState, ARootState)

namespace
{

constexpr int CONTROLLER_START = 0x10006;
constexpr int PARAMETER_TEXT = 0; // of a label
constexpr int TEXT_LOST_CONTROLLER = 0x104F;

} // namespace

ALostControllerState::ALostControllerState() : m_pDialog(jpog::GetSkuDialog("ALostControllerPopup"))
{
	m_pDialog->FindNamedChild("Heading")->SetParameter(PARAMETER_TEXT, Toshi::TLString());
	m_pDialog->FindNamedChild("Message")->SetParameter(PARAMETER_TEXT,
	                                                   Toshi::TSystem::GetLocale()->Get(TEXT_LOST_CONTROLLER));
	m_pDialog->Layout(-1, -1);
	m_pDialog->Pack();
}

ALostControllerState::~ALostControllerState()
{
	m_pDialog->InvalidateComponentCache(true);
}

bool ALostControllerState::ProcessLostInput(const Toshi::TInputInterface::InputEvent* event, AInputMap*)
{
	if (event->GetDoodad() == CONTROLLER_START && event->GetSource()->IsA(Toshi::TInputDeviceController::m_sClass))
	{
		jpog::UseController(event->GetSource());
		RemoveSelf();
	}
	return true;
}

bool ALostControllerState::OnUpdate(float deltaTime)
{
	return ARootState::OnUpdate(deltaTime);
}

void ALostControllerState::OnInsertion()
{
	ARootState::OnInsertion();
	GetHUDState() = GetParent()->GetHUDState();
	GetHUDState().SetHUD(AGUIGameHUD::HUD_NONE);
	if (jpog::HasGameController())
		AParkManager::GetParkManager()->Pause(true);
	jpog::AddDialog(m_pDialog);
	m_pDialog->SetPositionCenter();
	m_pDialog->OrderToFront();
}

void ALostControllerState::OnRemoval()
{
	if (jpog::HasGameController())
		AParkManager::GetParkManager()->Pause(false);
	jpog::RemoveDialog(m_pDialog);
	ARootState::OnRemoval();
}

void ALostControllerState::OnActivate()
{
	ARootState::OnActivate();
}

void ALostControllerState::OnDeactivate()
{
	ARootState::OnDeactivate();
}

void ALostControllerState::Render()
{
	GetParent()->Render();
}
