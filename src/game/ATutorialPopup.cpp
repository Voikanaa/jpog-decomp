#include "game/ATutorialPopup.h"

#include "game/AMissionController.h"
#include "game/AdvisorFace.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(ATutorialPopup, AMessagePopup)

namespace
{

constexpr const char* DEFAULT_FACE = "facebuttonHammond";

// A hidden one takes no place in the dialog.
void ShowWidget(TGUIWidget& widget, bool isShown)
{
	widget.SetState(TGUIWidget::STATE_VISIBLE, isShown ? TGUIWidget::STATE_VISIBLE : 0);
	widget.SetState(TGUIWidget::STATE_ENABLED, isShown ? TGUIWidget::STATE_ENABLED : 0);
	widget.SetPlaceMode(isShown ? TGUIWidget::PLACE_MANAGED : TGUIWidget::PLACE_FIXED);
}

void ShowIcon(TGUIWidget& widget, const TPCString& picture)
{
	ShowWidget(widget, !picture.IsEmpty());
	if (!picture.IsEmpty())
		widget.SetParameter(0, jpog::FindTextureSection(picture));
}

} // namespace

ATutorialPopup::ATutorialPopup() : AMessagePopup("ATutorialPopup")
{
	if (m_pGUIDialog->FindNamedChild("HelpBox"))
	{
		static const char* const s_aszIcons[] = {"Build1", "Build2", "Build3"};
		static const char* const s_aszArrows[] = {"Arrow1", "Arrow2"};
		for (int i = 0; i < 3; ++i)
		{
			m_apIcons[i] = m_pGUIDialog->FindNamedChild(s_aszIcons[i]);
			ShowWidget(*m_apIcons[i], false);
		}
		for (int i = 0; i < 2; ++i)
		{
			m_apArrows[i] = m_pGUIDialog->FindNamedChild(s_aszArrows[i]);
			ShowWidget(*m_apArrows[i], false);
		}
	}
	SetFace(Toshi::TCString(DEFAULT_FACE));
	if (TGUIWidget* panel = m_pGUIDialog->FindNamedChild("VictoryPanel"))
		panel->SetVisible(false);
	m_pGUIDialog->Pack();
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Layout(-1, -1);
}

ATutorialPopup::~ATutorialPopup() = default;

bool ATutorialPopup::OnDeactivate()
{
	SetHelperIcons(TPCString(), TPCString(), TPCString());
	ClearSelection();
	SetFace(Toshi::TCString(DEFAULT_FACE));
	return AMessagePopup::OnDeactivate();
}

void ATutorialPopup::SetHelperIcons(const TPCString& icon1, const TPCString& icon2, const TPCString& icon3)
{
	if (!m_apIcons[0])
		return;
	ShowIcon(*m_apIcons[0], icon1);
	ShowWidget(*m_apArrows[0], !icon2.IsEmpty());
	ShowIcon(*m_apIcons[1], icon2);
	ShowWidget(*m_apArrows[1], !icon3.IsEmpty());
	ShowIcon(*m_apIcons[2], icon3);
	m_pGUIDialog->Layout(-1, -1);
}

void ATutorialPopup::SetFace(const Toshi::TCString& picture)
{
	jpog::SetAdvisorFace(*m_pGUIDialog, picture.GetString(0));
}

void ATutorialPopup::SetVictoryPanelEnabled(const bool& isEnabled, const bool& isVictory)
{
	if (TGUIWidget* panel = m_pGUIDialog->FindNamedChild("VictoryPanel"))
	{
		panel->SetState(TGUIWidget::STATE_VISIBLE, isEnabled ? TGUIWidget::STATE_VISIBLE : 0);
		const bool isMission = AMissionController::GetInstance()->IsMissionAction(-1);
		const char* text;
		if (isVictory)
			text = isMission ? "Mission_Victory_H" : "Mission_Exercise_Completed";
		else
			text = isMission ? "Mission_Failure_H" : "Mission_Exercise_Failed";
		m_pGUIDialog->FindNamedChild("VictoryLabel")->SetParameter(0, TSystem::GetLocale()->Get(text));
	}
	m_pGUIDialog->Pack();
	m_pGUIDialog->Layout(-1, -1);
}
