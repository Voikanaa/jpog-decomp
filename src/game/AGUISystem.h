#pragma once

#include "common/abi.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TManagedPtr.h"

#include <memory>

class AGameDialog;
class ADialogFieldManager;
class AGUIMatLibPicture;
class AGUITempSoundFactory;
class AGUITextureFactory;
class AInputMap;
class AUnitFactoryUnitType;
class PGUIDialog;
class PGUIMenuTreeItemStyle;
class PGUITRDisplayContext;
class PGUITRFontFactory;
class PGUITRTextureFactory;

namespace Toshi
{
class TGUIAudioContext;
class TResource;
class TScene;
class TSpriteShader;
} // namespace Toshi

// The game's GUI task (SimJP.exe), under Update3: owns the GUI interface and what it draws with.
//
// So far the interface with `main.gui`, its factories and contexts, the screen and the two scenes
// that draw it, with the picture or movie of the game's current state behind it. Not yet (issue
// #53): the pop-up menus and the HUD. The layout is not the original's.
class AGUISystem : public Toshi::TTask
{
public:
	AGUISystem();
	~AGUISystem() override;

	Toshi::TClass& GetClass() const override;
	static AGUISystem* TSTDCALL GetGUISystem();

	Toshi::TManagedPtr<Toshi::TGUIInterface> GetGUIInterface() const;
	PGUITRDisplayContext* GetDisplayContext() const;
	PGUITRTextureFactory* GetTextureFactory() const;
	PGUITRFontFactory* GetFontFactory() const;
	Toshi::TGUIScreen* GetScreen() const;
	Toshi::TSpriteShader* GetSpriteShader() const;

	// Scene 0 draws the screen, and scene 1 the rest of it if painting stopped halfway.
	static constexpr int SCENE_COUNT = 2;
	Toshi::TScene* GetScene(int index) const;

	// Where a dialog appears. Our names.
	enum DialogLocation : int
	{
		DIALOG_LARGE = 1,  // in the middle, up to 544x408
		DIALOG_CENTER = 2, // in the middle, up to 544x295
		DIALOG_RIGHT = 3,  // at the right edge, up to 272x295
		DIALOG_POPUP = 4,  // in the middle, as large as it needs to be; the dialog below stays
		DIALOG_SCREEN = 5  // in the middle, up to 640x480
	};
	bool ActivateDialog(AGameDialog* dialog, DialogLocation location);
	bool DeactivateDialog(AGameDialog* dialog);
	ADialogFieldManager* GetDialogFieldManager() const;

	// The dialogs of units, which are kept; null if there is none.
	AGameDialog* GetCachedGameDialog(const Toshi::TClass* dialogClass);
	AGameDialog* GetCachedUnitDialog(AUnitFactoryUnitType* type);
	AGameDialog* GetCachedBuildingDialog(AUnitFactoryUnitType* type);
	PGUIMenuTreeItemStyle* GetDiscMenuStyle();

	// A dialog of `main.gui`: its Windows version (`<name>_WIN`) if there is one.
	PGUIDialog* GetSkuDialog(const char* name);

	// Show and hide a dialog of the current state.
	void AddDialog(Toshi::TGUIWidget* dialog);
	void RemoveDialog(Toshi::TGUIWidget* dialog);

	// Passes an event to the current state and the screen; false if neither used it.
	bool NotifyInputEvent(Toshi::TInputInterface::InputEvent* event, AInputMap* map);

	// Reads the GUI's definitions and its material library.
	void LoadMain();

	// Does nothing: the original formats the message but never prints it (the interface prints its own).
	static bool TSTDCALL OnErrorEvent(AGUISystem* system, Toshi::TGUIInterface* interface_,
	                                  Toshi::TGUIInterface::RuntimeError* error);

	static Toshi::TClass m_sClass;

protected:
	static bool TSTDCALL OnFocusChange(AGUISystem* system, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);

	// Draws the picture and the movie behind the GUI.
	static bool TSTDCALL OnScreenPaint(AGUISystem* system, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIScreenPaintEvent* event);

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;

private:
	void CreateScreen();
	void CreateScene(int index);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static constexpr int MONTH_COUNT = 12;

	Toshi::TManagedPtr<Toshi::TGUIInterface> m_pInterface; // original +0x24
	Toshi::TGUIScreen* m_pScreen = nullptr;                // original +0x28, the interface owns it
	Toshi::TLString m_aMonthNames[MONTH_COUNT];            // original +0x74
	PGUITRDisplayContext* m_pDisplayContext = nullptr;     // original +0xA4, owns the factories
	AGUITextureFactory* m_pTextureFactory = nullptr;       // original +0xA8
	PGUITRFontFactory* m_pFontFactory = nullptr;           // original +0xAC
	Toshi::TGUIAudioContext* m_pAudioContext = nullptr;    // original +0xB0
	AGUITempSoundFactory* m_pSoundFactory = nullptr;       // original +0xB4
	Toshi::TListener<AGUISystem, Toshi::TGUIInterface, Toshi::TGUIInterface::RuntimeError> m_oErrorListener; // +0xEC
	Toshi::TListener<AGUISystem, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener; // original +0x12C
	Toshi::TListener<AGUISystem, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oPaintListener;
	Toshi::TResource* m_pRootResource = nullptr;     // original +0x140
	Toshi::TSpriteShader* m_pSpriteShader = nullptr; // original +0x144
	Toshi::TScene* m_apScenes[SCENE_COUNT] = {};     // original +0x190
	std::unique_ptr<AGUIMatLibPicture> m_pPicture;   // original +0x19C
};
