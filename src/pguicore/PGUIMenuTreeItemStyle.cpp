#include "pguicore/PGUIMenuTreeItemStyle.h"

#include "toshi/gui/TGUIStyle.h"

using namespace Toshi;

PGUIMenuTreeItemStyle::PGUIMenuTreeItemStyle(TGUIStyle* currentItem, TGUIStyle* currentItemSelected,
                                             TGUIStyle* nextItem, TGUIWidget* previousMenu, TGUIWidget* currentMenu,
                                             TGUIWidget* nextMenu)
    : m_pCurrentItem(currentItem), m_pCurrentItemSelected(currentItemSelected), m_pNextItem(nextItem),
      m_pPreviousMenu(previousMenu), m_pCurrentMenu(currentMenu), m_pNextMenu(nextMenu)
{
}

PGUIMenuTreeItemStyle::~PGUIMenuTreeItemStyle()
{
}

// The original also copies the place in the menu tree's list, which breaks the list.
PGUIMenuTreeItemStyle& PGUIMenuTreeItemStyle::operator=(const PGUIMenuTreeItemStyle& other)
{
	m_pCurrentItem = other.m_pCurrentItem;
	m_pCurrentItemSelected = other.m_pCurrentItemSelected;
	m_pNextItem = other.m_pNextItem;
	m_pPreviousMenu = other.m_pPreviousMenu;
	m_pCurrentMenu = other.m_pCurrentMenu;
	m_pNextMenu = other.m_pNextMenu;
	return *this;
}

TGUIStyle* PGUIMenuTreeItemStyle::GetItemStyle(DisplayLevel level) const
{
	switch (level)
	{
	case DISPLAY_PREVIOUS:
	case DISPLAY_CURRENT:
		return m_pCurrentItem;
	case DISPLAY_NEXT:
		return m_pNextItem;
	}
	return nullptr;
}

TGUIStyle* PGUIMenuTreeItemStyle::GetSelectedItemStyle(DisplayLevel level) const
{
	return level == DISPLAY_PREVIOUS || level == DISPLAY_CURRENT ? m_pCurrentItemSelected : nullptr;
}

TGUIStyle* PGUIMenuTreeItemStyle::GetCurrentItemStyle() const
{
	return m_pCurrentItem;
}

TGUIStyle* PGUIMenuTreeItemStyle::GetCurrentItemSelectedStyle() const
{
	return m_pCurrentItemSelected;
}

TGUIStyle* PGUIMenuTreeItemStyle::GetNextItemStyle() const
{
	return m_pNextItem;
}

TGUIWidget* PGUIMenuTreeItemStyle::GetPreviousMenuTemplate() const
{
	return m_pPreviousMenu;
}

TGUIWidget* PGUIMenuTreeItemStyle::GetCurrentMenuTemplate() const
{
	return m_pCurrentMenu;
}

TGUIWidget* PGUIMenuTreeItemStyle::GetNextMenuTemplate() const
{
	return m_pNextMenu;
}

int PGUIMenuTreeItemStyle::GetParameterCount() const
{
	return m_pCurrentItem->GetParameterCount();
}
