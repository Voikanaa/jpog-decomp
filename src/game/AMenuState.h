#pragma once

#include "game/AGUISystem.h"
#include "game/ARootState.h"
#include "game/DeclareClass.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIMenuTree.h"
#include "toshi/gui/TGUIActionEvent.h"
#include "toshi/kernel/TEvent.h"

class AGUIMenu;
class AGUIMenuItem;

// Shows a menu over the game, or over another state (SimJP.exe).
class AMenuState : public ARootState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AMenuState(AGUISystem::Menu menu);
	AMenuState(AGUIMenu* menu, AGUIMenuItem* item); // can be null, until SetMenu
	explicit AMenuState(const Toshi::TPCString& menu);
	~AMenuState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool ParentAllowed(ARootState& parent) override; // all

	static bool TSTDCALL OnItemChangeEvent(AMenuState* state, PGUIMenuTree* menu, Toshi::PGUIItemChangeEvent* event);
	static bool TSTDCALL OnPreSelectEvent(AMenuState* state, PGUIMenuTree* menu,
	                                      PGUIMenuTree::PreSelectionEvent* event);
	static bool TSTDCALL OnActionEvent(AMenuState* state, PGUIMenuTree* menu, Toshi::TGUIActionEvent* event);

protected:
	enum MenuPosition : int // our names
	{
		POSITION_TOP_LEFT,
		POSITION_TOP_RIGHT,
		POSITION_BOTTOM_LEFT,
		POSITION_POINTER
	};

	// Whether the menu closes for the item.
	virtual bool DoMenuPreCommand(AGUIMenuItem* item);
	virtual void DoMenuCommand(AGUIMenuItem* item) = 0;
	virtual void DoMenuChange(AGUIMenuItem* item) = 0; // another item is selected; can be null
	virtual void UpdateContextButtons();
	virtual MenuPosition GetMenuPosition() = 0;

	void PositionInfoPanel(Toshi::TGUIWidget* panel); // in the right half of the screen
	void SetMenu(AGUIMenu* menu, AGUIMenuItem* item);

	AGUIMenu* m_pMenu;
	AGUIMenuItem* m_pItem; // whose items are shown
	bool m_bIsOpen = false;
	AGUIMenuItem* m_pSelectedItem = nullptr;

private:
	Toshi::TListener<AMenuState, PGUIMenuTree, PGUIMenuTree::PreSelectionEvent> m_oPreSelectListener;
	Toshi::TListener<AMenuState, PGUIMenuTree, Toshi::TGUIActionEvent> m_oActionListener;
	Toshi::TListener<AMenuState, PGUIMenuTree, Toshi::PGUIItemChangeEvent> m_oItemChangeListener;
};
