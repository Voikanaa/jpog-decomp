#pragma once

#include "game/AHudElement.h"
#include "game/AUnitSelection.h"
#include "toshi/gui/TGUIActionEvent.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AGUIMenu;
class AGUIMenuItem;
class AUnitProxy;
class PGUIButton;
class PGUIMenuBar;
class PGUIMenuTree;
class PGUIMenuTreeItem;

namespace Toshi
{
class TGUIRolloverEvent;
class TGUIScreen;
} // namespace Toshi

// The toolbar at the bottom of the screen (SimJP.exe): the button to go back, and the park's menus or the commands of
// the selected unit.
class AToolbarHudElement : public AWidgetHudElement
{
public:
	AToolbarHudElement();
	~AToolbarHudElement() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	PGUIMenuBar* GetMenuBar();
	Toshi::TListener<AToolbarHudElement, AUnitSelection, AUnitSelection::UnitSelectionEvent>&
	GetUnitSelectionListener();
	static bool TSTDCALL OnUnitSelection(AToolbarHudElement* toolbar, AUnitSelection* selection,
	                                     AUnitSelection::UnitSelectionEvent* event);

protected:
	void Imp_Update(float deltaTime) override;
	void Imp_UpdateAesthetics(float deltaTime) override;
	void SetSelectedUnit(Toshi::TManagedPtr<AUnitProxy> unit); // null for the park's menus

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void DoMenuCommand(AGUIMenuItem* item);
	void UpdateMenu(); // which commands the unit takes now
	static bool TSTDCALL update_menu_item(PGUIMenuTreeItem* item, void* toolbar);
	static bool TSTDCALL OnBackEvent(AToolbarHudElement* toolbar, PGUIButton* button, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnActionEvent(AToolbarHudElement* toolbar, PGUIMenuTree* menu, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnRolloverEvent(AToolbarHudElement* toolbar, Toshi::TGUIScreen* screen,
	                                     Toshi::TGUIRolloverEvent* event);

	Toshi::TGUIWidget* m_pBack = nullptr;
	PGUIMenuBar* m_pMenuBar = nullptr;
	Toshi::TGUIWidget* m_pTooltip = nullptr;
	// The menus.
	Toshi::TPCString m_sToolbar;
	Toshi::TPCString m_sBuildMenu;
	Toshi::TPCString m_sManagerMenu;
	Toshi::TPCString m_sDinosaursMenu;
	Toshi::TPCString m_sActionsMenu;
	// The commands that open them.
	Toshi::TPCString m_sBuild;
	Toshi::TPCString m_sManager;
	Toshi::TPCString m_sDinosaurs;
	Toshi::TPCString m_sActions;
	Toshi::TPCString m_sStartMenu;
	Toshi::TListener<AToolbarHudElement, AUnitSelection, AUnitSelection::UnitSelectionEvent> m_oSelectionListener;
	Toshi::TListener<AToolbarHudElement, PGUIButton, Toshi::TGUIActionEvent> m_oBackListener;
	Toshi::TListener<AToolbarHudElement, PGUIMenuTree, Toshi::TGUIActionEvent> m_oMenuListener;
	Toshi::TListener<AToolbarHudElement, Toshi::TGUIScreen, Toshi::TGUIRolloverEvent> m_oRolloverListener;
	bool m_bHasBack = false; // whether the state has these two parts
	bool m_bHasMenu = false;
	AGUIMenu* m_pMenu = nullptr;
	AGUIMenuItem* m_pUnitMenu = nullptr; // of the unit's type
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
};
