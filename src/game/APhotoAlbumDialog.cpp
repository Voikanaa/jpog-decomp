#include "game/APhotoAlbumDialog.h"

#include "game/APhotoAlbum.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPushButton.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUIToggleButton.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIActionEvent;
using Toshi::TGUITextureSection;
using Toshi::TGUIWidget;
using Toshi::TMath;
using Toshi::TObject;

JPOG_DEFINE_CLASS(APhotoAlbumDialog, AGameDialog)

TGUITextureSection* APhotoAlbumDialog::sm_pEmptyTextureSection = nullptr;
TGUITextureSection* APhotoAlbumDialog::sm_pPhotoTextureSection = nullptr;

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x404A);
constexpr int PHOTO_SIZE = 128;
constexpr int UPDATES_TO_DELETION = 3;

void SetEnabled(const PGUIDialog& dialog, const char* button, bool isEnabled)
{
	dialog.FindNamedChild(button)->SetState(TGUIWidget::STATE_ENABLED, isEnabled);
}

PGUIButton* FindButton(const PGUIDialog& dialog, const char* name)
{
	return static_cast<PGUIButton*>(dialog.FindNamedChild(name));
}

void SetRange(PGUISliderBar& slider, int count, int current)
{
	slider.SetMinimumValue(1.0f);
	slider.SetMaximumValue(static_cast<float>(count));
	slider.SetCurrentValue(static_cast<float>(current));
}

} // namespace

APhotoAlbumDialog::APhotoAlbumDialog()
    : AGameDialog("APhotoAlbumDialog", AGUISystem::DIALOG_POPUP, HUD_COMPONENTS),
      m_pIcon(m_pGUIDialog->FindNamedChild("PhotoTextureIcon"))
{
	sm_pPhotoTextureSection = nullptr;
	sm_pEmptyTextureSection =
	    jpog::GetGUIInterface()->FindTextureSection(Toshi::TSystem::GetCStringPool()->Get("BlankBlack"));
}

APhotoAlbumDialog::~APhotoAlbumDialog()
{
	if (m_pAlbum == nullptr)
		return; // the original crashes if it never had an album
	m_pAlbum->RunScheduledDeletions();
	m_pPriceLabel->SetParameter(0, Toshi::TLString());
}

bool APhotoAlbumDialog::Create()
{
	return AGameDialog::Create();
}

bool APhotoAlbumDialog::OnActivate()
{
	if (!m_pAlbum->IsPhotoAlbumDialogEnabled())
		return false;
	AGameDialog::OnActivate();
	if (m_pAlbum->PhotoCount() > 0)
	{
		m_iPrice = TMath::RoundToInt(m_pAlbum->GetPhotoCost(1));
		SetPhotoPriceLabel(m_iPrice);
		PointTextureSectionToPhotoTexture(m_pAlbum->GetPhotoTextureID(1, true));
		m_iPhoto = 1;
	}
	else
	{
		SetPhotoPriceLabel(0);
		PointTextureSectionToPhotoTexture(m_pAlbum->GetPhotoTextureID(-1, false));
	}
	auto* slider = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild("PhotoScroller"));
	m_oSliderListener.Connect(slider->GetValueEmitter(), this, OnPhotoSliderEvent, 0);
	m_oDeleteListener.Connect(FindButton(*m_pGUIDialog, "DeleteButton")->GetActionEmitter(), this, OnDeletePhotoEvent,
	                          0);
	m_oResetListener.Connect(FindButton(*m_pGUIDialog, "ResetButton")->GetActionEmitter(), this, OnResetEvent, 0);
	return true;
}

bool APhotoAlbumDialog::OnDeactivate()
{
	AGameDialog::OnDeactivate();
	if (sm_pPhotoTextureSection != nullptr)
	{
		jpog::GetGUIInterface()->DeleteTextureSection(sm_pPhotoTextureSection);
		sm_pPhotoTextureSection = nullptr;
	}
	m_oSliderListener.Disconnect();
	m_oDeleteListener.Disconnect();
	m_oResetListener.Disconnect();
	m_pAlbum->RunScheduledDeletions();
	return true;
}

bool APhotoAlbumDialog::OnUpdate(float)
{
	if (m_iUpdatesToDeletion > 0 && --m_iUpdatesToDeletion == 0)
	{
		m_pAlbum->RunScheduledDeletions();
		m_iUpdatesToDeletion = -1;
	}
	return true;
}

void APhotoAlbumDialog::ScheduleDeletion()
{
	m_iUpdatesToDeletion = UPDATES_TO_DELETION;
}

void APhotoAlbumDialog::AttachPhotoAlbum(APhotoAlbum* album)
{
	m_pAlbum = album;
	album->CacheAllPhotosTextures();
	m_pPriceLabel = m_pGUIDialog->FindNamedChild("PriceLabel");
	m_pSlider = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild("PhotoScroller"));
	const bool hasPhotos = m_pAlbum->PhotoCount() > 0;
	if (hasPhotos)
	{
		m_iPrice = TMath::RoundToInt(m_pAlbum->GetPhotoCost(1));
		SetPhotoPriceLabel(m_iPrice);
		PointTextureSectionToPhotoTexture(m_pAlbum->GetPhotoTextureID(1, false));
	}
	else
		SetPhotoPriceLabel(0);
	SetEnabled(*m_pGUIDialog, "DeleteButton", hasPhotos);
	SetEnabled(*m_pGUIDialog, "ResetButton", hasPhotos);
	SetRange(*m_pSlider, m_pAlbum->PhotoCount(), 1);
}

void APhotoAlbumDialog::PointTextureSectionToPhotoTexture(const short& texture)
{
	if (texture == -1)
	{
		m_pIcon->SetParameter(0, sm_pEmptyTextureSection);
		return;
	}
	Toshi::TGUIInterface* gui = jpog::GetGUIInterface();
	if (sm_pPhotoTextureSection != nullptr)
		gui->DeleteTextureSection(sm_pPhotoTextureSection);
	sm_pPhotoTextureSection =
	    new TGUITextureSection(texture, Toshi::TSystem::GetCStringPool()->Get("APhotoAlbumDialog_NoPhoto"), 0, 0,
	                           PHOTO_SIZE, PHOTO_SIZE, 0, false, false, false);
	gui->AddTextureSection(sm_pPhotoTextureSection);
	m_pIcon->SetParameter(0, sm_pPhotoTextureSection);
}

void APhotoAlbumDialog::SetPhotoPriceLabel(int price)
{
	Toshi::TWString text;
	text.Format(Toshi::TWString("%i").GetString(0), price);
	SetStringField(m_pPriceLabel, text, 0);
}

bool APhotoAlbumDialog::OnPhotoSliderEvent(APhotoAlbumDialog* dialog, PGUISliderBar*,
                                           Toshi::TGUIValueChangeEvent* event)
{
	if (dialog->m_iUpdatesToDeletion >= 0)
		return true;
	APhotoAlbum& album = *dialog->m_pAlbum;
	dialog->m_iPhoto = event->GetInteger();
	TMath::Clip(dialog->m_iPhoto, 0, album.PhotoCount());
	const bool hasPhotos = album.PhotoCount() > 0;
	if (hasPhotos)
	{
		const int photo = album.PhotoCount() == 1 ? 1 : dialog->m_iPhoto;
		dialog->SetPhotoPriceLabel(TMath::RoundToInt(album.GetPhotoCost(photo)));
		dialog->PointTextureSectionToPhotoTexture(album.GetPhotoTextureID(photo, false));
	}
	else
	{
		dialog->SetPhotoPriceLabel(0);
		dialog->PointTextureSectionToPhotoTexture(album.GetPhotoTextureID(-1, false));
	}
	SetEnabled(*dialog->m_pGUIDialog, "DeleteButton", hasPhotos);
	SetEnabled(*dialog->m_pGUIDialog, "ResetButton", hasPhotos);
	return true;
}

bool APhotoAlbumDialog::OnToggleSaveEvent(APhotoAlbumDialog* dialog, PGUIButton* button, TGUIActionEvent*)
{
	if (dialog->m_pAlbum->PhotoCount() < dialog->m_iPhoto)
		return true;
	const bool isSaveable = button->IsState(PGUIToggleButton::STATE_TOGGLED);
	dialog->m_pAlbum->SetSaveable(dialog->m_iPhoto, isSaveable);
	SetEnabled(*dialog->m_pGUIDialog, "DeleteButton", !isSaveable);
	return true;
}

bool APhotoAlbumDialog::OnDeletePhotoEvent(APhotoAlbumDialog* dialog, PGUIButton*, TGUIActionEvent*)
{
	APhotoAlbum& album = *dialog->m_pAlbum;
	album.ScheduleDeletePhoto(dialog->m_iPhoto);
	dialog->ScheduleDeletion();
	const bool hasPhotos = album.PhotoCount() > 0;
	if (hasPhotos)
	{
		if (album.PhotoCount() <= dialog->m_iPhoto)
			dialog->m_iPhoto = album.PhotoCount();
		dialog->SetPhotoPriceLabel(TMath::RoundToInt(album.GetPhotoCost(dialog->m_iPhoto)));
		dialog->PointTextureSectionToPhotoTexture(album.GetPhotoTextureID(dialog->m_iPhoto, true));
	}
	else
	{
		dialog->SetPhotoPriceLabel(0);
		dialog->PointTextureSectionToPhotoTexture(album.GetPhotoTextureID(-1, false));
	}
	SetEnabled(*dialog->m_pGUIDialog, "DeleteButton", hasPhotos);
	SetEnabled(*dialog->m_pGUIDialog, "ResetButton", hasPhotos);
	SetRange(*dialog->m_pSlider, album.PhotoCount(), dialog->m_iPhoto);
	return true;
}

// Quirk `album-reset-button`: the button itself stays enabled.
bool APhotoAlbumDialog::OnResetEvent(APhotoAlbumDialog* dialog, PGUIButton*, TGUIActionEvent*)
{
	dialog->m_pAlbum->ResetAlbum(false);
	dialog->ScheduleDeletion();
	dialog->SetPhotoPriceLabel(0);
	dialog->PointTextureSectionToPhotoTexture(dialog->m_pAlbum->GetPhotoTextureID(-1, false));
	SetEnabled(*dialog->m_pGUIDialog, "DeleteButton", false);
	SetRange(*dialog->m_pSlider, 1, 1);
	return true;
}

bool APhotoAlbumDialog::OnSaveEvent(APhotoAlbumDialog*, PGUIButton*, TGUIActionEvent*)
{
	return true;
}
