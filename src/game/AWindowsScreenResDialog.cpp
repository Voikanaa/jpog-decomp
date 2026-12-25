#include "game/AWindowsScreenResDialog.h"

#include "game/ALocale.h"
#include "game/AOptionLogic.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "game/AWindowsVideoOptionsDialog.h"
#include "game/StateLink.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIActionEvent;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AWindowsScreenResDialog, AGameDialog)

namespace
{

constexpr auto HUD_OPTIONS = static_cast<AGUIGameHUD::HUDComponents>(0x4008);
constexpr int TEXT_MODE = 0x4C8F; // "%1 x %2 x %3"

class ModeItem : public PGUIItemData
{
public:
	ModeItem(const PPropertyValue& text, int mode)
	    : PGUIItemData(text, TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE), m_iMode(mode)
	{
	}
	PGUIItemData* Clone() const override { return new ModeItem(*this); }

	int m_iMode; // of AOptionLogic
};

} // namespace

AWindowsScreenResDialog::AWindowsScreenResDialog()
    : AGameDialog("AWindowsScreenResDialog", AGUISystem::DIALOG_POPUP, HUD_OPTIONS)
{
	m_pModeList = static_cast<PGUIListBox*>(m_pGUIDialog->FindNamedChild("ModeList"));
	auto* accept = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("AcceptChanges"));
	m_oAcceptListener.Connect(accept->GetActionEmitter(), this, OnAcceptButtonAction, 0);
	auto* cancel = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("Cancel"));
	m_oCancelListener.Connect(cancel->GetActionEmitter(), this, OnCancelButtonAction, 0);
}

// The list doesn't delete its items when it goes; the original leaves them.
AWindowsScreenResDialog::~AWindowsScreenResDialog()
{
	m_pModeList->RemoveAllItems();
}

bool AWindowsScreenResDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	m_pModeList->RemoveAllItems();
	AOptionLogic options;
	AOptionLogic::AScreenRes current = {};
	options.GetOption(AOptionLogic::OPTION_SCREENRES, current);
	ModeItem* selected = nullptr;
	for (int i = 0; i < options.GetEnumeratedModeCount(); ++i)
	{
		const AOptionLogic::ASetupMode& mode = options.GetEnumeratedMode(static_cast<unsigned int>(i));
		const Toshi::TLString text = ALocale::FormatTags(
		    TEXT_MODE, PPropertyValue(mode.uiWidth), PPropertyValue(mode.uiHeight), PPropertyValue(mode.uiColourDepth));
		auto* item = new ModeItem(PPropertyValue(text), i);
		if (mode.uiWidth == current.uiWidth && mode.uiHeight == current.uiHeight &&
		    mode.uiColourDepth == current.uiColourDepth)
			selected = item;
		m_pModeList->AddItem(item);
	}
	m_pModeList->SelectItem(selected);
	return result;
}

bool AWindowsScreenResDialog::OnDeactivate()
{
	return AGameDialog::OnDeactivate();
}

void AWindowsScreenResDialog::SetGUIDialog(const char* name)
{
	m_pGUIDialog = jpog::GetSkuDialog(name);
	m_pGUIDialog->SetState(TGUIWidget::STATE_ENABLED, true);
}

bool TSTDCALL AWindowsScreenResDialog::OnAcceptButtonAction(AWindowsScreenResDialog* dialog, PGUIButton*,
                                                            TGUIActionEvent*)
{
	if (const auto* item = static_cast<ModeItem*>(dialog->m_pModeList->GetSelectedItem()))
	{
		AOptionLogic options;
		if (item->m_iMode < options.GetEnumeratedModeCount())
		{
			const AOptionLogic::ASetupMode& mode = options.GetEnumeratedMode(static_cast<unsigned int>(item->m_iMode));
			AOptionLogic::AScreenRes screenRes = {};
			options.GetOption(AOptionLogic::OPTION_SCREENRES, screenRes);
			screenRes.uiWidth = mode.uiWidth;
			screenRes.uiHeight = mode.uiHeight;
			screenRes.uiColourDepth = mode.uiColourDepth;
			options.SetOption(AOptionLogic::OPTION_SCREENRES, screenRes);
		}
	}
	AGameDialog* video = jpog::GetCachedGameDialog(&AWindowsVideoOptionsDialog::m_sClass);
	static_cast<AWindowsVideoOptionsDialog*>(video)->Update();
	ARootStateController::GetRootStateController()->GetCurrentGameState().RemoveSelf();
	return true;
}

bool TSTDCALL AWindowsScreenResDialog::OnCancelButtonAction(AWindowsScreenResDialog*, PGUIButton*, TGUIActionEvent*)
{
	ARootStateController::GetRootStateController()->GetCurrentGameState().RemoveSelf();
	return true;
}
