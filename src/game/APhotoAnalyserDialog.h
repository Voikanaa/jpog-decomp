#pragma once

#include "common/layout.h"
#include "game/AGameDialog.h"
#include "game/DeclareClass.h"

class APhotoAlbum;

// Shows what the photos of a safari are worth (SimJP.exe).
class APhotoAnalyserDialog : public AGameDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	struct CloseEvent // our name
	{
	};

	APhotoAnalyserDialog();
	~APhotoAnalyserDialog() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;

	static bool TSTDCALL OnOKButton(APhotoAnalyserDialog* dialog, PGUIButton* button, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnAlbumButton(APhotoAnalyserDialog* dialog, PGUIButton* button, Toshi::TGUIActionEvent* event);

	Toshi::TEmitter<APhotoAnalyserDialog, CloseEvent>& GetCloseEmitter() { return m_oCloseEmitter; } // our name

protected:
	virtual bool Init(); // shows the album's photos

private:
	Toshi::TEmitter<APhotoAnalyserDialog, CloseEvent> m_oCloseEmitter;
	APhotoAlbum* m_pAlbum = nullptr;
	Toshi::TListener<APhotoAnalyserDialog, PGUIButton, Toshi::TGUIActionEvent> m_oOKListener;
	Toshi::TListener<APhotoAnalyserDialog, PGUIButton, Toshi::TGUIActionEvent> m_oAlbumListener;
};

JPOG_ASSERT_SIZE(APhotoAnalyserDialog, 0x9C);
