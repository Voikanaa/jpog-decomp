#include "game/AFullScreenDialog.h"

#include "game/ADialogFields.h"
#include "game/AMissionController.h"
#include "game/AVibrationManager.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AFullScreenDialog)
JPOG_DEFINE_CLASS_COMMON(AFullScreenDialog, AGameDialog)

// Only its subclasses can be created by name.
TObject* TSTDCALL AFullScreenDialog::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AFullScreenDialog::CreateObjectInPlace(void*)
{
	return nullptr;
}

namespace
{

constexpr const char* CASH_LABEL = "PlayerCashTotal"; // also the name of the value
constexpr auto HUD_FULL_SCREEN = static_cast<AGUIGameHUD::HUDComponents>(0x404A);

} // namespace

AFullScreenDialog::AFullScreenDialog(const char* name) : AGameDialog(name, AGUISystem::DIALOG_LARGE, HUD_FULL_SCREEN)
{
	if (m_pGUIDialog->FindNamedChild(CASH_LABEL))
		m_oFields.InsertTail(new ADialogLabelField(CASH_LABEL, Toshi::TSystem::GetLocale()->Get("FieldFormat_Money")));
}

AFullScreenDialog::~AFullScreenDialog() = default;

bool AFullScreenDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	jpog::SetParkVisible(false);
	if (TGUIWidget* cash = m_pGUIDialog->FindNamedChild(CASH_LABEL)) // there is no money on Site B
		cash->SetState(TGUIWidget::STATE_VISIBLE, !AMissionController::GetInstance()->IsMissionSiteB(-1));
	m_bWasVibrating = AVibrationManager::GetVibrationManager()->IsActive();
	AVibrationManager::GetVibrationManager()->Activate(false);
	return result;
}

bool AFullScreenDialog::OnDeactivate()
{
	jpog::SetParkVisible(true);
	AVibrationManager::GetVibrationManager()->Activate(m_bWasVibrating);
	return AGameDialog::OnDeactivate();
}
