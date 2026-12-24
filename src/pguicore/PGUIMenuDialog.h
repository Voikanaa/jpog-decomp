#pragma once

#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIMenuButtons.h"

class PGUIMenuTree;

// Shows the items of one menu of a PGUIMenuTree (PGUICore.dll). Its children with these names have a meaning:
// "_MenuBucket" gets a widget for each item, "_MenuHeading" shows the item the menu belongs to, "_ItemSelected" the
// selected item, and "_ItemBack" is visible if no item is selected. All but the first are optional.
class PGUIMenuDialog : public PGUIDialog
{
	PGUI_DECLARE_WIDGET(PGUIMenuDialog)

public:
	PGUIMenuDialog* Clone() const override;
	bool AcceptsFocus() const override;
	void NotifyFocusLost(Toshi::TGUIWidget* to, Toshi::TGUIWidget* from) override;
	void NotifyFocusGained(Toshi::TGUIWidget* to, Toshi::TGUIWidget* from) override;
	bool OnButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRepeat(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRelease(Toshi::TInputInterface::InputEvent* event, int action) override;
	void Pack() override;
	void Layout(short width, short height) override;
	// Places the menu at a point on the screen, and changes the point to where the next menu belongs.
	virtual void UpdatePosition(int& x, int& y);
	// The item a button shows, or null.
	virtual PGUIMenuTreeItem* FindItemData(Toshi::TGUIWidget* button);

	void SetMenuTree(PGUIMenuTree* tree);
	void SetDisplayMode(PGUIMenuTreeItemStyle::DisplayLevel level);
	PGUIMenuTreeItem* GetRootItem() const;
	void SetRootItem(PGUIMenuTreeItem* root);          // shows the items below it, none selected
	void SetSelectedItem(PGUIMenuTreeItem* item);      // shows it and those next to it
	PGUIMenuTreeItem* GetItemAtIndex(int index) const; // of the visible ones
	Toshi::TGUIWidget* GetSelectedButton();

protected:
	virtual void SetSelectedButton(Toshi::TGUIWidget* button);
	virtual void UpdateSelection();
	virtual void UpdateMenu();

	PGUIMenuTree* m_pMenuTree = nullptr;
	PGUIMenuTreeItem* m_pRootItem = nullptr;
	PGUIMenuTreeItem* m_pSelectedItem = nullptr;
	Toshi::TGUIWidget* m_pSelectedButton = nullptr;
	Toshi::TGUIWidget* m_pBucket = nullptr;
	Toshi::TGUIWidget* m_pHeading = nullptr;
	Toshi::TGUIWidget* m_pItemSelected = nullptr;
	Toshi::TGUIWidget* m_pItemBack = nullptr;
	PGUIMenuTreeItemStyle::DisplayLevel m_eLevel = PGUIMenuTreeItemStyle::DISPLAY_CURRENT;

private:
	void DiscardButton(Toshi::TGUIWidget* button);
	Toshi::TGUIWidget* RecycleButton(Toshi::TGUIStyle* style);
	static bool TSTDCALL OnButtonAction(PGUIMenuDialog* dialog, PGUIButton* button, Toshi::TGUIActionEvent* event);

	jpog::pguicore::MenuButtons<PGUIMenuDialog> m_oButtons;
};

JPOG_ASSERT_SIZE(PGUIMenuDialog, 0xF4);
