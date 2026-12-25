#pragma once

#include "pguicore/PGUIClass.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIMenuTreeItem.h"
#include "pguicore/PGUIMenuTreeItemStyle.h"
#include "toshi/gui/TGUIActionEvent.h"
#include "toshi/gui/TGUIDeserialisable.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TArray.h"

class PGUIMenuDialog;

// Menus in menus (PGUICore.dll). While they are open ("invoked"), a tree gets the screen's input, and shows a
// PGUIMenuDialog for the menu with the selected item, for each before it and for the one below the item.
class PGUIMenuTree : public Toshi::TGUIDeserialisable, public Toshi::TGUIInputManager
{
	PGUI_DECLARE_CLASS_WITHOUT_INFO

public:
	struct PreSelectionEvent // the names of the members are ours
	{
		PGUIMenuTreeItem* m_pItem;
		bool m_bAccepted; // a listener can set it to false, which keeps the menus open
	};

	PGUIMenuTree();
	~PGUIMenuTree() override;
	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	void SetInterface(Toshi::TGUIInterface* interface_) override;
	Toshi::TGUIInterface* GetInterface() const override;
	virtual PGUIMenuTree* Clone() const;

	bool DoButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool DoButtonRepeat(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool DoButtonRelease(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool DoAxisMove(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool DoPointerMove(Toshi::TInputInterface::InputEvent* event, int action) override;
	void DoRolloverUpdate() override;

	PGUIMenuTreeItem* GetRootItem(); // the tree always has one; the menus are below it
	void Reset();                    // starts again with an empty tree
	void RecurseTree(PGUIMenuTreeItem::Callback before, PGUIMenuTreeItem::Callback after,
	                 PGUIMenuTreeItem::Callback enter, void* data); // see PGUIMenuTreeItem
	// The tree owns these. The names are of styles and of top-level widgets of the interface.
	PGUIMenuTreeItemStyle* CreateItemStyleGroup(const char* currentItem, const char* currentItemSelected,
	                                            const char* nextItem);
	PGUIMenuTreeItemStyle* CreateMenuStyleGroup(const char* currentItem, const char* currentItemSelected,
	                                            const char* nextItem, const char* previousMenu, const char* currentMenu,
	                                            const char* nextMenu);

	void SetScreen(Toshi::TGUIScreen* screen);
	Toshi::TGUIScreen* GetScreen() const;
	void SetScreenMargins(int left, int right, int top, int bottom); // that stay free of menus
	void SetScreenMarginLeft(int margin);
	void SetScreenMarginRight(int margin);
	void SetScreenMarginTop(int margin);
	void SetScreenMarginBottom(int margin);
	int GetScreenMarginLeft() const;
	int GetScreenMarginRight() const;
	int GetScreenMarginTop() const;
	int GetScreenMarginBottom() const;

	// Opens the menu of an item at a point on the screen. False if there is nothing in it to select.
	bool InvokeMenu(PGUIMenuTreeItem* menu, int x, int y);
	bool InvokeMenu(int index, int x, int y); // of an item below the root
	void CancelMenu();                        // closes all
	bool IsInvoked();
	PGUIMenuTreeItem* GetSelectedItem() const;
	void SetSelectedItem(PGUIMenuTreeItem* item);
	PGUIMenuDialog* GetCurrentMenu(); // the one with the selected item

	// What the player does.
	void ScrollMenu(int direction); // to the next item (1) or the one before (-1)
	void DescendMenu();             // into the menu of the selected item
	void AscendMenu();              // to the item the menu belongs to
	void BackMenu();                // the same, and closes the first menu
	void SelectMenu();              // uses the selected item
	void DeselectMenu();

	// Sets the bits of `mask` of each item with others below it, if one of those has them. Returns the state.
	unsigned int PropagateState(unsigned int mask, PGUIMenuTreeItem* item);
	// Sets the bits for an item and those it is below, up to `end`.
	void PropagateState(unsigned int mask, unsigned int state, PGUIMenuTreeItem* item, PGUIMenuTreeItem* end);
	void UpdateMenu(PGUIMenuTreeItem* previous); // shows the menus again; `previous` has no effect
	void FlushOldDialogs();                      // deletes all the menus' dialogs

	// The original has these inline only.
	Toshi::TEmitter<PGUIMenuTree, PreSelectionEvent>* GetPreSelectionEmitter() { return &m_oPreSelectionEmitter; }
	// 0 after an action, 1 if the player went back or used something else.
	Toshi::TEmitter<PGUIMenuTree, Toshi::TGUIActionEvent>* GetCloseEmitter() { return &m_oCloseEmitter; }
	Toshi::TEmitter<PGUIMenuTree, Toshi::PGUIItemChangeEvent>* GetItemChangeEmitter() { return &m_oItemChangeEmitter; }

protected:
	PGUIMenuTree(const PGUIMenuTree& other);
	void AddMenus(); // to the screen
	void RemoveMenus();

private:
	void DiscardDialog(PGUIMenuDialog* dialog); // keeps it for later
	PGUIMenuDialog* RecycleDialog(PGUIMenuDialog* menuTemplate);

	Toshi::TGUIInterface* m_pInterface = nullptr;
	Toshi::TGUIScreen* m_pScreen = nullptr;
	PGUIMenuTreeItem* m_pRootItem;
	PGUIMenuTreeItem* m_pFirstMenu = nullptr; // that InvokeMenu opened; the original leaves it undefined
	PGUIMenuTreeItem* m_pCurrentMenu = nullptr;
	PGUIMenuTreeItem* m_pSelectedItem = nullptr;
	Toshi::TArray<PGUIMenuDialog*> m_oDialogs = Toshi::TArray<PGUIMenuDialog*>(10, 0); // on the screen, or null
	Toshi::TNodeList<PGUIMenuTreeItemStyle> m_oStyles;
	Toshi::TNodeList<Toshi::TGUIWidget> m_oDiscardedDialogs;
	int m_iUnused = 0; // the original doesn't even set it
	int m_iScreenMarginLeft = 16;
	int m_iScreenMarginRight = 16;
	int m_iScreenMarginTop = 16;
	int m_iScreenMarginBottom = 16;
	bool m_bSelecting = false;
	bool m_bInvoked = false;
	int m_iX = 0; // of the first menu; the original leaves these two undefined
	int m_iY = 0;
	Toshi::TEmitter<PGUIMenuTree, PreSelectionEvent> m_oPreSelectionEmitter;
	Toshi::TEmitter<PGUIMenuTree, Toshi::TGUIActionEvent> m_oCloseEmitter;
	Toshi::TEmitter<PGUIMenuTree, Toshi::PGUIItemChangeEvent> m_oItemChangeEmitter;
};

JPOG_ASSERT_SIZE(PGUIMenuTree, 0x94);
