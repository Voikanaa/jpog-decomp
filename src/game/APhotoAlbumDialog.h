#pragma once

#include "common/layout.h"
#include "game/AGameDialog.h"
#include "game/DeclareClass.h"
#include "pguicore/PGUISliderBar.h"

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

class APhotoAlbum;

// Shows the player's photos, one at a time, and deletes them (SimJP.exe).
class APhotoAlbumDialog : public AGameDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	APhotoAlbumDialog();
	~APhotoAlbumDialog() override;

	bool Create() override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	void AttachPhotoAlbum(APhotoAlbum* album); // before it opens

protected:
	static Toshi::TGUITextureSection* sm_pEmptyTextureSection;
	static Toshi::TGUITextureSection* sm_pPhotoTextureSection; // of the photo that it shows

private:
	static bool TSTDCALL OnPhotoSliderEvent(APhotoAlbumDialog* dialog, PGUISliderBar* slider,
	                                        Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnDeletePhotoEvent(APhotoAlbumDialog* dialog, PGUIButton* button,
	                                        Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnResetEvent(APhotoAlbumDialog* dialog, PGUIButton* button, Toshi::TGUIActionEvent* event);
	// Not connected to anything.
	static bool TSTDCALL OnToggleSaveEvent(APhotoAlbumDialog* dialog, PGUIButton* button,
	                                       Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnSaveEvent(APhotoAlbumDialog* dialog, PGUIButton* button, Toshi::TGUIActionEvent* event);

	void PointTextureSectionToPhotoTexture(const short& texture); // -1 for none
	void SetPhotoPriceLabel(int price);
	void ScheduleDeletion(); // when the photos aren't drawn any more

	int m_iPhoto = 0;
	int m_iUnused = 0;
	int m_iPrice = 0;
	APhotoAlbum* m_pAlbum = nullptr;
	Toshi::TGUIWidget* m_pIcon;
	Toshi::TGUIWidget* m_pPriceLabel = nullptr;
	PGUISliderBar* m_pSlider = nullptr; // the original leaves it undefined
	Toshi::TListener<APhotoAlbumDialog, PGUISliderBar, Toshi::TGUIValueChangeEvent> m_oSliderListener;
	Toshi::TListener<APhotoAlbumDialog, PGUIButton, Toshi::TGUIActionEvent> m_oToggleSaveListener;
	Toshi::TListener<APhotoAlbumDialog, PGUIButton, Toshi::TGUIActionEvent> m_oDeleteListener;
	Toshi::TListener<APhotoAlbumDialog, PGUIButton, Toshi::TGUIActionEvent> m_oSaveListener;
	Toshi::TListener<APhotoAlbumDialog, PGUIButton, Toshi::TGUIActionEvent> m_oResetListener;
	int m_iUpdatesToDeletion = -1;
};

JPOG_ASSERT_SIZE(APhotoAlbumDialog, 0xE8);
