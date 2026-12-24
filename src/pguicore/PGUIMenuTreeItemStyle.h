#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TGUIStyle;
class TGUIWidget;
} // namespace Toshi

// How a PGUIMenuTree shows items (PGUICore.dll): the styles of their widgets, and the PGUIMenuDialogs whose copies show
// the items below them. Those can be null for none.
class PGUIMenuTreeItemStyle : public Toshi::TNodeList<PGUIMenuTreeItemStyle>::TNode
{
public:
	// Which of the menus: the one the selected item is in, those before it, or the one of the items below it.
	enum DisplayLevel : int // the values' names are ours
	{
		DISPLAY_PREVIOUS,
		DISPLAY_CURRENT,
		DISPLAY_NEXT,
	};

	PGUIMenuTreeItemStyle(Toshi::TGUIStyle* currentItem, Toshi::TGUIStyle* currentItemSelected,
	                      Toshi::TGUIStyle* nextItem, Toshi::TGUIWidget* previousMenu, Toshi::TGUIWidget* currentMenu,
	                      Toshi::TGUIWidget* nextMenu);
	~PGUIMenuTreeItemStyle();
	PGUIMenuTreeItemStyle& operator=(const PGUIMenuTreeItemStyle& other);

	Toshi::TGUIStyle* GetItemStyle(DisplayLevel level) const;
	Toshi::TGUIStyle* GetSelectedItemStyle(DisplayLevel level) const; // null for the next menu
	Toshi::TGUIStyle* GetCurrentItemStyle() const;
	Toshi::TGUIStyle* GetCurrentItemSelectedStyle() const;
	Toshi::TGUIStyle* GetNextItemStyle() const;
	Toshi::TGUIWidget* GetPreviousMenuTemplate() const;
	Toshi::TGUIWidget* GetCurrentMenuTemplate() const;
	Toshi::TGUIWidget* GetNextMenuTemplate() const;
	int GetParameterCount() const; // of an item

private:
	Toshi::TGUIStyle* m_pCurrentItem;
	Toshi::TGUIStyle* m_pCurrentItemSelected;
	Toshi::TGUIStyle* m_pNextItem;
	Toshi::TGUIWidget* m_pPreviousMenu;
	Toshi::TGUIWidget* m_pCurrentMenu;
	Toshi::TGUIWidget* m_pNextMenu;
};

JPOG_ASSERT_SIZE(PGUIMenuTreeItemStyle, 0x24);
