#pragma once

#include "common/abi.h"
#include "game/AFeatureInfo.h"
#include "game/AGUIGameHUD.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/THashMap.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"

#include <cstdint>
#include <memory>

class ADialogFieldManager;
class AGUIInputContext;
class AGUIMatLibPicture;
class AGUIMenu;
class AGUIMenuItem;
class AGUITempSoundFactory;
class AGUITextureFactory;
class AGameDialog;
class AHudElement;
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
class TGUIRectangle;
class TResource;
class TScene;
class TSpriteShader;
} // namespace Toshi

namespace jpog
{

namespace test
{
struct GuiSystemAccess;
} // namespace test

struct PointerHash
{
	static unsigned int Hash(const void* pointer)
	{
		return static_cast<unsigned int>(reinterpret_cast<std::uintptr_t>(pointer));
	}
};

// How the HUD appears and goes.
struct HudFade
{
	enum State : int
	{
		FADE_NONE,
		FADE_IN,
		FADE_OUT
	};

	void Start(State state);

	State m_eState = FADE_NONE;
	float m_fStart = 0.0f;
	float m_fEnd = 0.0f;
};

} // namespace jpog

// The game's GUI task (SimJP.exe), under Update3: owns the GUI interface and what it draws with, the menus, the parts
// of the HUD and the dialogs.
class AGUISystem : public Toshi::TTask
{
	friend struct jpog::test::GuiSystemAccess;

public:
	enum Menu : int // our names
	{
		MENU_PARK_MANAGER,
		MENU_START,
		MENU_COUNT
	};
	// Where a dialog appears. Our names.
	enum DialogLocation : int
	{
		DIALOG_LARGE = 1,  // in the middle, up to 544x408
		DIALOG_CENTER = 2, // in the middle, up to 544x295
		DIALOG_RIGHT = 3,  // at the right edge, up to 272x295
		DIALOG_POPUP = 4,  // in the middle, as large as it needs to be; the dialog below stays
		DIALOG_SCREEN = 5  // in the middle, up to 640x480
	};
	// Where a part of the HUD goes. Our names.
	enum BetweenPosition : int
	{
		BETWEEN_HORIZONTALLY,
		BETWEEN_VERTICALLY
	};
	enum RelativePosition : int
	{
		RELATIVE_LEFT,
		RELATIVE_RIGHT,
		RELATIVE_ABOVE = 2,
		RELATIVE_BELOW = 3
	};
	enum AbsolutePosition : int
	{
		ABSOLUTE_TOP_LEFT,
		ABSOLUTE_TOP_RIGHT,
		ABSOLUTE_BOTTOM_LEFT,
		ABSOLUTE_BOTTOM_RIGHT
	};
	// The parts of the HUD with a dialog of their own (GetHUDDialog). Our names.
	static constexpr auto HUD_BACK = static_cast<AGUIGameHUD::HUDComponents>(8);
	static constexpr auto HUD_ERROR_MESSAGE = static_cast<AGUIGameHUD::HUDComponents>(0x80);

	AGUISystem();
	AGUISystem(const AGUISystem&) = delete;
	AGUISystem& operator=(const AGUISystem&) = delete;
	~AGUISystem() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;
	static AGUISystem* TSTDCALL GetGUISystem();

	Toshi::TManagedPtr<Toshi::TGUIInterface> GetTGUIInterface() const;
	Toshi::TManagedPtr<Toshi::TGUIInterface> GetGUIInterface() const; // the same
	PGUITRDisplayContext* GetDisplayContext() const;
	PGUITRTextureFactory* GetTextureFactory() const;
	PGUITRFontFactory* GetFontFactory() const;
	AGUIInputContext* GetInputContext() const;
	Toshi::TGUIScreen* GetScreen() const;
	Toshi::TSpriteShader* GetShader();
	ADialogFieldManager* GetDialogFieldManager() const;

	// Scene 0 draws the screen, and scene 1 the rest of it if painting stopped halfway.
	static constexpr int SCENE_COUNT = 2;
	Toshi::TScene* GetScene(int index);

	// The space that stays free at the edges of the screen; the dialogs have their own.
	static int SCREEN_MARGIN_RIGHT;
	static int SCREEN_MARGIN_LEFT;
	static int SCREEN_MARGIN_BOTTOM;
	static int SCREEN_MARGIN_TOP;
	static int DIALOG_MARGIN_LEFT;
	static int DIALOG_MARGIN_RIGHT;
	static int DIALOG_MARGIN_TOP;
	static int DIALOG_MARGIN_BOTTOM;
	void SetDialogMarginLeft(int margin);
	void SetDialogMarginRight(int margin);
	void SetDialogMarginTop(int margin);
	void SetDialogMarginBottom(int margin);

	// Reads the GUI's definitions and its material library.
	void LoadMain();
	void SetupGUIMenus(); // and the dialogs of the HUD

	// The menus of the `*Menu.ini` files.
	AGUIMenu* GetMenu();
	AGUIMenuItem* GetMenu(Menu menu);
	AGUIMenuItem* FindMenu(Menu menu); // the same
	bool ActivateMenu(AGUIMenuItem* menu, int x, int y);
	AGUIMenuItem* DeactivateMenu(); // the selected item
	PGUIMenuTreeItemStyle* GetListMenuStyle();
	PGUIMenuTreeItemStyle* GetDiscMenuStyle();
	PGUIMenuTreeItemStyle* GetDiscMenuStyleNoIcon();
	Toshi::TGUIWidget* GetContextMenu(); // the labels of the context buttons
	void RefreshHints();                 // see AGUIMenu

	// The HUD. The system owns its elements, until they are removed.
	void SetHUDVisible(bool isVisible); // with a fade
	bool IsHUDVisible() const;          // or about to be
	void AddHudElement(AHudElement* element);
	void RemoveHudElement(AHudElement* element);
	AHudElement* FindHudElement(const Toshi::TClass* elementClass); // or null
	void PositionHudElement(AHudElement* element, BetweenPosition position, int gap, const Toshi::TGUIRectangle& first,
	                        const Toshi::TGUIRectangle& second);
	void PositionHudElement(AHudElement* element, RelativePosition position, int gap,
	                        const Toshi::TGUIRectangle& other);
	void PositionHudElement(AHudElement* element, AbsolutePosition position);
	Toshi::TGUIWidget* GetHUDDialog(AGUIGameHUD::HUDComponents component); // or null
	// Show what changed in the AGUIGameHUD of the current state.
	void UpdateHUDComponents();
	void UpdateHintMessage();
	void UpdateContextButtonLabels();
	// The hint stays the same, whatever the state wants, until it is unlocked.
	void LockHintMessage();
	void LockHintMessage(const Toshi::TLString& text);
	void UnlockHintMessage();
	void SetFeatureNAMessage(const Toshi::TWString& feature); // that something is not available
	static bool TSTDCALL OnFeatureChange(AGUISystem* system, AFeatureInfo* features,
	                                     AFeatureInfo::FeatureChangeEvent* event);

	// A dialog of `main.gui`: its Windows version (`<name>_WIN`) if there is one.
	PGUIDialog* GetSkuDialog(const char* name);
	// Show and hide a dialog of the current state.
	void AddDialog(Toshi::TGUIWidget* dialog);
	void RemoveDialog(Toshi::TGUIWidget* dialog);
	bool ActivateDialog(AGameDialog* dialog, DialogLocation location);
	bool DeactivateDialog(AGameDialog* dialog);

	// The dialogs that are kept; null if one can't be created.
	AGameDialog* GetCachedGameDialog(const Toshi::TClass* dialogClass);
	AGameDialog* GetCachedUnitDialog(AUnitFactoryUnitType* type);
	AGameDialog* GetCachedBuildingDialog(AUnitFactoryUnitType* type);
	void FlushDialogCaches();

	// Passes an event to the current state and the screen; false if neither used it.
	bool NotifyInputEvent(Toshi::TInputInterface::InputEvent* event, AInputMap* map);

	// Does nothing: the original formats the message but never prints it (the interface prints its own).
	static bool TSTDCALL OnErrorEvent(AGUISystem* system, Toshi::TGUIInterface* interface_,
	                                  Toshi::TGUIInterface::RuntimeError* error);

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;
	void OnDestroy() override;

	// The dialog below disappears while there is another one.
	void PushDialog(DialogLocation location);
	void PopDialog();

protected:
	// Draws the picture and the movie behind the GUI, and fades it.
	static bool TSTDCALL OnScreenPaint(AGUISystem* system, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIScreenPaintEvent* event);
	static bool TSTDCALL OnFocusChange(AGUISystem* system, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);

private:
	template <class Key> using DialogCache = Toshi::THashMap<Key, AGameDialog*, jpog::PointerHash>;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void UpdateHintMessageText(const Toshi::TLString& text);
	template <class Key> static AGameDialog* AddToCache(DialogCache<Key>& cache, Key key, AGameDialog* dialog);
	template <class Key> static void FlushCache(DialogCache<Key>& cache);

	static constexpr int CONTEXT_BUTTONS = 4;
	static constexpr int MONTH_COUNT = 12;

	Toshi::TManagedPtr<Toshi::TGUIInterface> m_pInterface;
	Toshi::TGUIScreen* m_pScreen = nullptr; // the interface owns it
	PGUIDialog* m_pBackDialog = nullptr;    // it, and the others here, belong to the interface
	PGUIDialog* m_pContextDialog = nullptr;
	Toshi::TGUIWidget* m_apContextLabels[CONTEXT_BUTTONS] = {};
	Toshi::TGUIWidget* m_apContextIcons[CONTEXT_BUTTONS] = {};
	PGUIDialog* m_pErrorDialog = nullptr;
	Toshi::TGUIWidget* m_pErrorText = nullptr;
	PGUIDialog* m_pStatusDialog = nullptr;
	Toshi::TGUIWidget* m_pStatusText = nullptr;
	std::unique_ptr<AGUIMenu> m_pMenu;
	PGUIMenuTreeItemStyle* m_pDiscMenuStyle = nullptr; // the menu owns the styles
	PGUIMenuTreeItemStyle* m_pDiscMenuStyleNoIcon = nullptr;
	PGUIMenuTreeItemStyle* m_pListMenuStyle = nullptr;
	Toshi::TLString m_aMonthNames[MONTH_COUNT];
	PGUITRDisplayContext* m_pDisplayContext = nullptr; // owns the factories
	AGUITextureFactory* m_pTextureFactory = nullptr;
	PGUITRFontFactory* m_pFontFactory = nullptr;
	Toshi::TGUIAudioContext* m_pAudioContext = nullptr;
	AGUITempSoundFactory* m_pSoundFactory = nullptr;
	std::unique_ptr<AGUIInputContext> m_pInputContext;
	bool m_bHUDVisible = true;
	jpog::HudFade m_oFade;
	Toshi::TNodeList<AHudElement> m_oHudElements;
	Toshi::TNodeList<AGameDialog> m_oDialogs; // on the screen; the last one is on top
	Toshi::TListener<AGUISystem, Toshi::TGUIInterface, Toshi::TGUIInterface::RuntimeError> m_oErrorListener;
	DialogCache<const Toshi::TClass*> m_oGameDialogs;
	DialogCache<AUnitFactoryUnitType*> m_oUnitDialogs;
	Toshi::TListener<AGUISystem, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oPaintListener;
	Toshi::TListener<AGUISystem, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
	Toshi::TResource* m_pRootResource = nullptr;
	Toshi::TSpriteShader* m_pSpriteShader = nullptr;
	std::unique_ptr<ADialogFieldManager> m_pFieldManager;
	Toshi::TPCString m_asMenus[MENU_COUNT];
	Toshi::TListener<AGUISystem, AFeatureInfo, AFeatureInfo::FeatureChangeEvent> m_oFeatureListener;
	Toshi::TScene* m_apScenes[SCENE_COUNT] = {};
	bool m_bHintLocked = false;
	std::unique_ptr<AGUIMatLibPicture> m_pPicture;
};
