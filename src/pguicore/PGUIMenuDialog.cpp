#include "pguicore/PGUIMenuDialog.h"

#include "pguicore/MenuHelpers.h"
#include "pguicore/PGUIMenuTree.h"
#include "pguicore/WidgetHelpers.h"
#include "toshi/input/TInputDevice.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr float SCROLL_REPEAT_DELAY = 0.5f; // in seconds
constexpr float SCROLL_REPEAT_INTERVAL = 0.25f;
constexpr int MENU_DISTANCE = 8; // of the next menu from the middle of the screen

enum Part : int
{
	PART_BACKGROUND,
	PART_MENU_BACKGROUND,
};

} // namespace

PGUI_DEFINE_WIDGET(PGUIMenuDialog, PGUIDialog)

void PGUIMenuDialog::InitialiseStatic()
{
	PropertyLists<PGUIMenuDialog> properties(ms_oPropertySet, ms_oPropertySetOrdered, PGUIDialog::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("PGUIMenuDialog", "Menu Dialog", ms_oPropertySetOrdered,
	                                     PGUIDialog::ms_widget_info, true, 2, {"background", "menubackground"});
}

PGUIMenuDialog::PGUIMenuDialog() : m_oButtons(this, OnButtonAction)
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIMenuDialog::PGUIMenuDialog(const PGUIMenuDialog& other)
    : PGUIDialog(other), m_pMenuTree(other.m_pMenuTree), m_eLevel(other.m_eLevel), m_oButtons(this, OnButtonAction)
{
}

PGUIMenuDialog* PGUIMenuDialog::Clone() const
{
	return new PGUIMenuDialog(*this);
}

bool PGUIMenuDialog::AcceptsFocus() const
{
	return true;
}

void PGUIMenuDialog::NotifyFocusLost(TGUIWidget* to, TGUIWidget* from)
{
	PGUIDialog::NotifyFocusLost(to, from);
}

void PGUIMenuDialog::NotifyFocusGained(TGUIWidget* to, TGUIWidget* from)
{
	PGUIDialog::NotifyFocusGained(to, from);
}

bool PGUIMenuDialog::OnButtonPress(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonPress(event, action))
		return true;
	if ((action & (ACTION_UP | ACTION_DOWN)) != 0)
	{
		event->GetSource()->StartRepeat(event->GetDoodad(), SCROLL_REPEAT_DELAY, SCROLL_REPEAT_INTERVAL);
		m_pMenuTree->ScrollMenu((action & ACTION_UP) != 0 ? -1 : 1);
	}
	else if ((action & ACTION_RIGHT) != 0)
		m_pMenuTree->DescendMenu();
	else if ((action & ACTION_LEFT) != 0)
		m_pMenuTree->AscendMenu();
	else if ((action & ACTION_SELECT) != 0 && (m_pSelectedItem != nullptr || m_pItemBack == nullptr))
		m_pMenuTree->SelectMenu();
	else if ((action & (ACTION_SELECT | ACTION_BACK)) != 0)
		m_pMenuTree->BackMenu();
	else
		return false;
	return true;
}

bool PGUIMenuDialog::OnButtonRepeat(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonRepeat(event, action))
		return true;
	if ((action & (ACTION_UP | ACTION_DOWN)) == 0)
		return false;
	m_pMenuTree->ScrollMenu((action & ACTION_UP) != 0 ? -1 : 1);
	return true;
}

bool PGUIMenuDialog::OnButtonRelease(TInputInterface::InputEvent* event, int action)
{
	return TGUIWidget::OnButtonRelease(event, action);
}

void PGUIMenuDialog::Pack()
{
	PGUIDialog::Pack();
	if (m_pStyle != nullptr)
		for (const Part part : {PART_BACKGROUND, PART_MENU_BACKGROUND})
			SetComponentBBox(part, 0, 0, m_iWidth, m_iHeight);
	m_bValidated = true;
}

void PGUIMenuDialog::Layout(short width, short height)
{
	m_bLayoutValid = true;
	LayoutChildren(width, height);
	if (IsFixedSize(*this))
		return;
	ContentSize size(m_iWidth, m_iHeight);
	if (m_pStyle != nullptr)
		for (const Part part : {PART_BACKGROUND, PART_MENU_BACKGROUND})
			size.Add(m_pStyle, m_aParameters.get(), part);
	size.Apply(*this);
}

void PGUIMenuDialog::UpdatePosition(int& x, int& y)
{
	if (m_eLevel == PGUIMenuTreeItemStyle::DISPLAY_PREVIOUS)
		return;
	const TGUIScreen* screen = GetScreen();
	const int middle = screen->GetWidth() / 2;
	const bool isNext = m_eLevel == PGUIMenuTreeItemStyle::DISPLAY_NEXT;
	const int left = std::min(isNext ? middle : x, screen->GetWidth() - m_pMenuTree->GetScreenMarginRight() - m_iWidth);
	const int top = std::min(isNext ? y - m_iHeight / 2 : y,
	                         screen->GetHeight() - m_pMenuTree->GetScreenMarginBottom() - m_iHeight);
	SetPosition(std::max(left, m_pMenuTree->GetScreenMarginLeft()), std::max(top, m_pMenuTree->GetScreenMarginTop()));
	if (isNext || m_pSelectedButton == nullptr)
		return;
	m_pSelectedButton->SetPosition(
	    std::max(m_pMenuTree->GetScreenMarginLeft() - GetXPos(), static_cast<int>(m_pSelectedButton->GetXPos())),
	    m_pSelectedButton->GetYPos());
	int buttonX = 0;
	int buttonY = 0;
	m_pSelectedButton->TransformWidgetToDevice(0, 0, buttonX, buttonY);
	x = middle + MENU_DISTANCE;
	y = buttonY + m_pSelectedButton->GetHeight() / 2;
}

void PGUIMenuDialog::SetMenuTree(PGUIMenuTree* tree)
{
	m_pMenuTree = tree;
}

void PGUIMenuDialog::SetDisplayMode(PGUIMenuTreeItemStyle::DisplayLevel level)
{
	m_eLevel = level;
}

PGUIMenuTreeItem* PGUIMenuDialog::GetRootItem() const
{
	return m_pRootItem;
}

void PGUIMenuDialog::SetRootItem(PGUIMenuTreeItem* root)
{
	m_pRootItem = root;
	m_pSelectedItem = nullptr;
	m_pSelectedButton = nullptr; // the original keeps the one the dialog had before
	UpdateMenu();
	SetSelectedButton(nullptr);
}

void PGUIMenuDialog::SetSelectedItem(PGUIMenuTreeItem* item)
{
	m_pRootItem = item->GetParent();
	m_pSelectedItem = item;
	UpdateMenu();
	m_pSelectedButton = FindWidget(m_pRootItem, m_pBucket, item);
	SetSelectedButton(m_pSelectedButton);
}

PGUIMenuTreeItem* PGUIMenuDialog::GetItemAtIndex(int index) const
{
	for (PGUIMenuTreeItem* item = GetFirstItem(*m_pRootItem); item != nullptr; item = GetNextItem(item))
		if ((item->GetState() & STATE_VISIBLE) != 0 && index-- == 0)
			return item;
	return nullptr;
}

PGUIMenuTreeItem* PGUIMenuDialog::FindItemData(TGUIWidget* button)
{
	return FindItem(m_pRootItem, m_pBucket, button);
}

TGUIWidget* PGUIMenuDialog::GetSelectedButton()
{
	return m_pSelectedButton;
}

void PGUIMenuDialog::SetSelectedButton(TGUIWidget* button)
{
	if (button != nullptr)
		UpdateSelection();
	if (m_pItemSelected != nullptr)
	{
		if (button != nullptr)
			m_pSelectedItem->UpdateWidget(m_pItemSelected);
		m_pItemSelected->SetState(STATE_VISIBLE, button != nullptr);
	}
	if (m_pItemBack != nullptr)
	{
		m_pItemBack->SetState(STATE_VISIBLE, button == nullptr);
		if (button == nullptr)
			m_pItemBack->SetState(STATE_FOCUSED, IsState(STATE_FOCUSED));
	}
	Layout(-1, -1);
	Pack();
}

void PGUIMenuDialog::UpdateSelection()
{
	if (m_pSelectedButton == nullptr)
		return;
	TGUIWidget& button = *m_pSelectedButton;
	button.SetState(STATE_FOCUSED, IsState(STATE_FOCUSED));
	const int height = button.GetHeight();
	button.SetStyle(m_pSelectedItem->GetStyle()->GetSelectedItemStyle(m_eLevel));
	button.Layout(-1, -1);
	button.SetFixedSize(std::max<int>(button.GetWidth(), m_iWidth), button.GetHeight());
	button.SetPosition(button.GetXPos(), button.GetYPos() + (height - button.GetHeight()) / 2); // same middle
	button.Pack();
}

void PGUIMenuDialog::UpdateMenu()
{
	const auto find = [this](TGUIWidget*& widget, const char* name)
	{
		if (widget == nullptr)
			widget = FindNamedChild(Name(name));
	};
	find(m_pBucket, "_MenuBucket");
	find(m_pHeading, "_MenuHeading");
	find(m_pItemSelected, "_ItemSelected");
	find(m_pItemBack, "_ItemBack");
	if (m_pHeading != nullptr)
		m_pRootItem->UpdateWidget(m_pHeading);
	if (m_pBucket != nullptr) // the original crashes
		m_oButtons.Show(*m_pBucket, *m_pRootItem, m_eLevel);
	Layout(-1, -1);
	Pack();
}

void PGUIMenuDialog::DiscardButton(TGUIWidget* button)
{
	m_oButtons.Discard(button);
}

TGUIWidget* PGUIMenuDialog::RecycleButton(TGUIStyle* style)
{
	return m_oButtons.Recycle(style);
}

bool PGUIMenuDialog::OnButtonAction(PGUIMenuDialog* dialog, PGUIButton* button, TGUIActionEvent* /*event*/)
{
	if (dialog->FindItemData(button) != nullptr)
		dialog->m_pMenuTree->SelectMenu();
	return true;
}
