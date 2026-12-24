#include "pguicore/PGUIMenuBar.h"

#include "pguicore/MenuHelpers.h"
#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/PGUIMenuTree.h"

using namespace jpog::pguicore;
using namespace Toshi;

PGUI_DEFINE_WIDGET(PGUIMenuBar, PGUIPanel)

void PGUIMenuBar::InitialiseStatic()
{
	PropertyLists<PGUIMenuBar> properties(ms_oPropertySet, ms_oPropertySetOrdered, PGUIPanel::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("PGUIMenuBar", "Menu Bar", ms_oPropertySetOrdered, PGUIPanel::ms_widget_info,
	                                     true, 0, {"background"});
}

PGUIMenuBar::PGUIMenuBar() : m_oButtons(this, OnButtonAction)
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIMenuBar::PGUIMenuBar(const PGUIMenuBar& other)
    : PGUIPanel(other), m_pMenuTree(other.m_pMenuTree), m_pRootItem(other.m_pRootItem), m_oButtons(this, OnButtonAction)
{
}

PGUIMenuBar* PGUIMenuBar::Clone() const
{
	return new PGUIMenuBar(*this);
}

PGUIMenuTree* PGUIMenuBar::GetMenuTree() const
{
	return m_pMenuTree;
}

void PGUIMenuBar::SetMenuTree(PGUIMenuTree* tree)
{
	m_pMenuTree = tree;
}

PGUIMenuTreeItem* PGUIMenuBar::GetRootItem() const
{
	return m_pRootItem;
}

void PGUIMenuBar::SetRootItem(PGUIMenuTreeItem* root)
{
	m_pRootItem = root;
	m_pSelectedItem = nullptr;
	m_pSelectedButton = nullptr; // the original keeps it, though it may show another item now
	UpdateMenu();
	SetSelectedButton(nullptr);
}

void PGUIMenuBar::SetSelectedItem(PGUIMenuTreeItem* item)
{
	m_pRootItem = item->GetParent();
	m_pSelectedItem = item;
	UpdateMenu();
	m_pSelectedButton = FindWidget(m_pRootItem, this, item);
	SetSelectedButton(m_pSelectedButton);
}

TGUIWidget* PGUIMenuBar::GetSelectedButton()
{
	return m_pSelectedButton;
}

void PGUIMenuBar::SetSelectedButton(TGUIWidget* button)
{
	if (button != nullptr)
		UpdateSelection();
}

void PGUIMenuBar::UpdateSelection()
{
	if (m_pSelectedButton == nullptr)
		return;
	m_pSelectedButton->SetState(STATE_FOCUSED, IsState(STATE_FOCUSED));
	m_pSelectedButton->Layout(-1, -1);
	m_pSelectedButton->Pack();
}

void PGUIMenuBar::UpdateMenu()
{
	if (m_pRootItem == nullptr)
		return; // the original crashes
	m_oButtons.Show(*this, *m_pRootItem, PGUIMenuTreeItemStyle::DISPLAY_CURRENT);
	Layout(-1, -1);
	Pack();
}

PGUIMenuTreeItem* PGUIMenuBar::FindItemData(TGUIWidget* button)
{
	return FindItem(m_pRootItem, this, button);
}

void PGUIMenuBar::DiscardButton(TGUIWidget* button)
{
	m_oButtons.Discard(button);
}

TGUIWidget* PGUIMenuBar::RecycleButton(TGUIStyle* style)
{
	return m_oButtons.Recycle(style);
}

bool PGUIMenuBar::OnButtonAction(PGUIMenuBar* bar, PGUIButton* button, TGUIActionEvent* /*event*/)
{
	if (PGUIMenuTreeItem* item = bar->FindItemData(button))
	{
		bar->m_pMenuTree->SetSelectedItem(item);
		bar->m_pMenuTree->SelectMenu();
	}
	return true;
}
