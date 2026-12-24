#pragma once

// What the layout managers of PGUICore.dll share (private to it).

#include "toshi/gui/TGUILayoutManager.h"
#include "toshi/gui/TGUIWidget.h"

namespace jpog::pguicore
{

// The names of TGUILayoutManager::Alignment in files.
inline constexpr const char* HORIZONTAL_ALIGNMENTS[] = {"left", "center", "right"};
inline constexpr const char* VERTICAL_ALIGNMENTS[] = {"top", "center", "bottom"};

// A widget's margins, and its size without them.
struct Interior
{
	explicit Interior(Toshi::TGUIWidget& widget)
	{
		widget.GetMargins(m_iLeft, m_iRight, m_iTop, m_iBottom);
		widget.GetInteriorSize(m_iWidth, m_iHeight);
	}

	int m_iLeft = 0;
	int m_iRight = 0;
	int m_iTop = 0;
	int m_iBottom = 0;
	int m_iWidth = 0;
	int m_iHeight = 0;
};

// Whether the parent's layout manager places the widget.
inline bool IsManaged(const Toshi::TGUIWidget& widget)
{
	return widget.GetPlaceMode() != Toshi::TGUIWidget::PLACE_FIXED;
}

// Where something of the given size goes in the space from `start` to `end`.
inline int Align(Toshi::TGUILayoutManager::Alignment alignment, int start, int end, int space, int size)
{
	switch (alignment)
	{
	case Toshi::TGUILayoutManager::JUSTIFY_START:
		return start;
	case Toshi::TGUILayoutManager::JUSTIFY_END:
		return end - size;
	default:
		return (space - size) / 2 + start;
	}
}

// Places a child, giving it the size if its own is free.
inline void Place(Toshi::TGUIWidget& child, int x, int y, int width, int height)
{
	if (child.GetSizeModeHoriz() == Toshi::TGUIWidget::SIZE_FREE)
		child.SetWidth(width);
	if (child.GetSizeModeVert() == Toshi::TGUIWidget::SIZE_FREE)
		child.SetHeight(height);
	child.SetPosition(x, y);
}

} // namespace jpog::pguicore
