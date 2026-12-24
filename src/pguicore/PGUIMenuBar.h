#pragma once

#include "pguicore/PGUIMenuButtons.h"
#include "pguicore/PGUIPanel.h"

class PGUIMenuTree;

// Shows the first items of a PGUIMenuTree all the time (PGUICore.dll).
class PGUIMenuBar : public PGUIPanel
{
	PGUI_DECLARE_WIDGET(PGUIMenuBar)

public:
	PGUIMenuBar* Clone() const override;
	// The item a button shows, or null.
	virtual PGUIMenuTreeItem* FindItemData(Toshi::TGUIWidget* button);

	PGUIMenuTree* GetMenuTree() const;
	void SetMenuTree(PGUIMenuTree* tree);
	PGUIMenuTreeItem* GetRootItem() const;
	void SetRootItem(PGUIMenuTreeItem* root);     // shows the items below it
	void SetSelectedItem(PGUIMenuTreeItem* item); // shows it and those next to it
	Toshi::TGUIWidget* GetSelectedButton();
	void UpdateMenu();

protected:
	void UpdateSelection();
	void SetSelectedButton(Toshi::TGUIWidget* button);

private:
	void DiscardButton(Toshi::TGUIWidget* button);
	Toshi::TGUIWidget* RecycleButton(Toshi::TGUIStyle* style);
	static bool TSTDCALL OnButtonAction(PGUIMenuBar* bar, PGUIButton* button, Toshi::TGUIActionEvent* event);

	PGUIMenuTree* m_pMenuTree = nullptr;
	PGUIMenuTreeItem* m_pRootItem = nullptr;
	PGUIMenuTreeItem* m_pSelectedItem = nullptr;
	Toshi::TGUIWidget* m_pSelectedButton = nullptr;
	jpog::pguicore::MenuButtons<PGUIMenuBar> m_oButtons;
};

JPOG_ASSERT_SIZE(PGUIMenuBar, 0xBC);
