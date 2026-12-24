#pragma once

// What the menus of PGUICore.dll share (private to it).

#include "pguicore/PGUIMenuTreeItem.h"
#include "pguicore/ValueArrays.h"
#include "toshi/gui/TGUIWidget.h"

namespace jpog::pguicore
{

inline PGUIMenuTreeItem* GetFirstItem(const PGUIMenuTreeItem& menu)
{
	const Toshi::TNodeList<PGUIItemData>& items = menu.GetChildren();
	return items.Count() > 0 ? static_cast<PGUIMenuTreeItem*>(items.Begin()) : nullptr;
}

// Null after the last one.
inline PGUIMenuTreeItem* GetNextItem(const PGUIMenuTreeItem* item)
{
	PGUIItemData* next = item->Next();
	return next != item->List()->End() ? static_cast<PGUIMenuTreeItem*>(next) : nullptr;
}

// A menu shows its visible items as widgets, the children of its `bucket`, in the same order. Calls
// `isMatch(item, widget)` for each pair until that returns true, which this then returns too.
template <class Function>
bool FindShownItem(const PGUIMenuTreeItem* menu, const Toshi::TGUIWidget* bucket, Function isMatch)
{
	if (menu == nullptr || bucket == nullptr)
		return false;
	Toshi::TGUIWidget* widget = bucket->GetChildren().Begin();
	for (PGUIMenuTreeItem* item = GetFirstItem(*menu); item != nullptr && widget != bucket->GetChildren().End();
	     item = GetNextItem(item))
	{
		if ((item->GetState() & Toshi::TGUIWidget::STATE_VISIBLE) == 0)
			continue;
		if (isMatch(item, widget))
			return true;
		widget = widget->Next();
	}
	return false;
}

inline PGUIMenuTreeItem* FindItem(const PGUIMenuTreeItem* menu, const Toshi::TGUIWidget* bucket,
                                  const Toshi::TGUIWidget* widget)
{
	PGUIMenuTreeItem* found = nullptr;
	FindShownItem(menu, bucket,
	              [&](PGUIMenuTreeItem* item, const Toshi::TGUIWidget* shown)
	              {
		              found = shown == widget ? item : nullptr;
		              return found != nullptr;
	              });
	return found;
}

inline Toshi::TGUIWidget* FindWidget(const PGUIMenuTreeItem* menu, const Toshi::TGUIWidget* bucket,
                                     const PGUIMenuTreeItem* item)
{
	Toshi::TGUIWidget* found = nullptr;
	FindShownItem(menu, bucket,
	              [&](const PGUIMenuTreeItem* shownItem, Toshi::TGUIWidget* shown)
	              {
		              found = shownItem == item ? shown : nullptr;
		              return found != nullptr;
	              });
	return found;
}

} // namespace jpog::pguicore
