#include "game/APhotoAnalyserDialog.h"

#include "game/AModalDialogState.h"
#include "game/AParkManager.h"
#include "game/APhotoAlbum.h"
#include "game/APhotoAlbumDialog.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "game/WidgetText.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPushButton.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIActionEvent;
using Toshi::TGUIWidget;
using Toshi::TMath;
using Toshi::TObject;

JPOG_DEFINE_CLASS(APhotoAnalyserDialog, AGameDialog)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x404A);
constexpr int ROWS = 12;

void ShowNumber(TGUIWidget& widget, int number)
{
	Toshi::TCString text;
	text.Format("%i", number);
	widget.SetParameter(0, Toshi::TWString(text));
}

ARootState& GetState()
{
	return jpog::GetRootStateController().GetCurrentGameState();
}

} // namespace

APhotoAnalyserDialog::APhotoAnalyserDialog()
    : AGameDialog("APhotoAnalyserPopup", AGUISystem::DIALOG_POPUP, HUD_COMPONENTS), m_oCloseEmitter(this)
{
}

APhotoAnalyserDialog::~APhotoAnalyserDialog()
{
	for (int row = 1; row <= ROWS; ++row)
	{
		jpog::FindNumberedChild(*m_pGUIDialog, "PhotoLabel%i", row)->SetParameter(0, Toshi::TLString());
		jpog::FindNumberedChild(*m_pGUIDialog, "PhotoScore%i", row)->SetParameter(0, Toshi::TLString());
	}
	m_pGUIDialog->FindNamedChild("Penalty")->SetParameter(0, Toshi::TLString());
	m_pGUIDialog->FindNamedChild("TotalScore")->SetParameter(0, Toshi::TLString());
}

bool APhotoAnalyserDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	Init();
	auto* okButton = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("OkButton"));
	m_oOKListener.Connect(okButton->GetActionEmitter(), this, OnOKButton, 0);
	auto* albumButton = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("AlbumButton"));
	if (AParkManager::GetPhotoAlbum()->IsPhotoAlbumDialogEnabled())
		m_oAlbumListener.Connect(albumButton->GetActionEmitter(), this, OnAlbumButton, 0);
	else
	{
		albumButton->SetState(TGUIWidget::STATE_ENABLED, false);
		albumButton->SetState(TGUIWidget::STATE_VISIBLE, false);
	}
	return result;
}

bool APhotoAnalyserDialog::OnDeactivate()
{
	const bool result = AGameDialog::OnDeactivate();
	CloseEvent event;
	m_oCloseEmitter.Throw(&event);
	m_oOKListener.Disconnect();
	m_oAlbumListener.Disconnect();
	return result;
}

// The keys to accept and cancel do nothing.
bool APhotoAnalyserDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	const int number = command;
	return (number >= 4 && number <= 6) || AGameDialog::ProcessCommand(command, widget);
}

bool APhotoAnalyserDialog::Init()
{
	m_pAlbum = AParkManager::GetPhotoAlbum();
	int total = 0;
	for (int photo = 1; photo <= ROWS; ++photo)
	{
		TGUIWidget* label = jpog::FindNumberedChild(*m_pGUIDialog, "PhotoLabel%i", photo);
		TGUIWidget* score = jpog::FindNumberedChild(*m_pGUIDialog, "PhotoScore%i", photo);
		const bool isTaken = m_pAlbum->MaxPhotoCount() >= photo && m_pAlbum->PhotoCount() >= photo;
		label->SetState(TGUIWidget::STATE_VISIBLE, isTaken);
		score->SetState(TGUIWidget::STATE_VISIBLE, isTaken);
		if (!isTaken)
			continue;
		const int price = TMath::RoundToInt(m_pAlbum->GetPhotoCost(photo));
		ShowNumber(*score, price);
		total += price;
	}
	const int penalty = TMath::RoundToInt(m_pAlbum->GetPenalty());
	ShowNumber(*m_pGUIDialog->FindNamedChild("Penalty"), penalty);
	ShowNumber(*m_pGUIDialog->FindNamedChild("TotalScore"), total - penalty);
	return true;
}

bool APhotoAnalyserDialog::OnOKButton(APhotoAnalyserDialog*, PGUIButton*, TGUIActionEvent*)
{
	GetState().RemoveSelf();
	return true;
}

bool APhotoAnalyserDialog::OnAlbumButton(APhotoAnalyserDialog* dialog, PGUIButton*, TGUIActionEvent*)
{
	dialog->m_pAlbum->CacheAllPhotosTextures();
	auto* state = new AModalDialogState(&APhotoAlbumDialog::m_sClass);
	static_cast<APhotoAlbumDialog*>(jpog::GetDialog(*state))->AttachPhotoAlbum(AParkManager::GetPhotoAlbum());
	GetState().TransferControl(state);
	return true;
}
