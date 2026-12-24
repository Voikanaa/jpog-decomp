#pragma once

// What the widgets of PGUICore.dll share (private to it).

#include "pguicore/PGUIClassDefinition.h"
#include "ppropertyparser/PPropertyName.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>

namespace jpog::pguicore
{

// What the buttons mean for the widgets (our names).
enum WidgetAction : int
{
	ACTION_SELECT = 0x1,
	ACTION_BACK = 0x2,
	ACTION_UP = 0x200,
	ACTION_RIGHT = 0x400,
	ACTION_DOWN = 0x800,
	ACTION_LEFT = 0x1000,
	ACTION_POINTER = 0x4000, // the button of the pointer
	ACTION_CLOSE = 0x8000,   // closes menus
	ACTION_DIRECTIONS = ACTION_UP | ACTION_RIGHT | ACTION_DOWN | ACTION_LEFT,
};

constexpr int DOODAD_WHEEL_UP = 0x30009; // of the mouse, as in TInputDXInterface
constexpr int DOODAD_WHEEL_DOWN = 0x3000A;
constexpr float NAVIGATION_REPEAT_DELAY = 0.25f; // in lists and tables, in seconds
constexpr float NAVIGATION_REPEAT_INTERVAL = 0.1f;

// Sounds have a widget class and a name.
inline void PlayWidgetSound(const Toshi::TGUIInterface& gui, const Toshi::TGUIScreen& screen, const char* className,
                            const char* sound)
{
	const short id = gui.GetSoundFactory()->FindSoundID(PPropertyName(Name(className), Name(sound)));
	screen.GetAudioContext()->PlaySound(id);
}

inline void PlayWidgetSound(Toshi::TGUIWidget& widget, const char* className, const char* sound)
{
	PlayWidgetSound(*widget.GetInterface(), *widget.GetScreen(), className, sound);
}

inline bool Contains(const Toshi::TGUIRectangle& box, int x, int y)
{
	return x >= box.iX && y >= box.iY && x < box.iX + box.iWidth && y < box.iY + box.iHeight;
}

// The size a widget needs for some of its parts.
class ContentSize
{
public:
	// The size to start with.
	ContentSize(int width, int height) : m_iWidth(width), m_iHeight(height) {}

	// Makes it large enough for a part, if the style has it.
	void Add(Toshi::TGUIStyle* style, PPropertyValue* values, int part)
	{
		int width = 0;
		int height = 0;
		if (style->GetComponentPreferredSize(part, values, width, height))
			Enlarge(width, height);
	}
	// The same with a maximum, -1 for none. Returns false if the part's size isn't known yet.
	bool Add(Toshi::TGUIStyle* style, PPropertyValue* values, int part, short maxWidth, short maxHeight)
	{
		int width = 0;
		int height = 0;
		bool isKnown = false;
		if (!style->GetComponentPreferredSize(part, values, width, height, maxWidth, maxHeight, isKnown))
			return true;
		if (isKnown)
			Enlarge(width, height);
		return isKnown;
	}

	// For the widget, where its size isn't fixed.
	void Apply(Toshi::TGUIWidget& widget) const
	{
		if (widget.GetSizeModeHoriz() != Toshi::TGUIWidget::SIZE_FIXED)
			widget.SetWidth(m_iWidth);
		if (widget.GetSizeModeVert() != Toshi::TGUIWidget::SIZE_FIXED)
			widget.SetHeight(m_iHeight);
	}

	int m_iWidth;
	int m_iHeight;

private:
	void Enlarge(int width, int height)
	{
		m_iWidth = std::max(m_iWidth, width);
		m_iHeight = std::max(m_iHeight, height);
	}
};

inline bool IsFixedSize(const Toshi::TGUIWidget& widget)
{
	return widget.GetSizeModeHoriz() == Toshi::TGUIWidget::SIZE_FIXED &&
	       widget.GetSizeModeVert() == Toshi::TGUIWidget::SIZE_FIXED;
}

// The nodes after and before one, null for none.
template <class Node> Node* GetNext(const Toshi::TNodeList<Node>& nodes, const Node* node)
{
	return node->Next() != nodes.End() ? node->Next() : nullptr;
}

template <class Node> Node* GetPrevious(const Toshi::TNodeList<Node>& nodes, const Node* node)
{
	return node->Prev() != nodes.End() ? node->Prev() : nullptr;
}

// Which node must be the first visible one to see `node`, if now `first` is and `visibleCount` fit. `node` comes to the
// top if it is before `first`, and to the bottom otherwise.
template <class Node>
Node* FindFirstVisible(const Toshi::TNodeList<Node>& nodes, Node* node, const Node* first, int visibleCount)
{
	for (const Node* later = node; later != nullptr; later = GetNext(nodes, later))
		if (later == first)
			return node;
	for (int i = 1; i < visibleCount && GetPrevious(nodes, node) != nullptr; ++i)
		node = GetPrevious(nodes, node);
	return node;
}

// For PGUIHorizontalSplit and PGUIVerticalSplit.
constexpr int DEFAULT_SPLIT_SIZE = 64; // of a widget that isn't there

// The size of the bar between the widgets.
struct Splitter
{
	Splitter(Toshi::TGUIStyle* style, PPropertyValue* values, int part)
	{
		if (style != nullptr)
			style->GetComponentPreferredSize(part, values, m_iWidth, m_iHeight);
	}

	int m_iWidth = 0;
	int m_iHeight = 0;
};

// Where the bar goes: after the first widget and its part of what is left of `size`.
inline int GetSplitPosition(int first, int second, int splitter, int size, float firstStretch, float secondStretch)
{
	const int rest = size - (splitter + first + second);
	const float stretch = firstStretch + secondStretch;
	if (stretch == 0.0f)
		return first + rest / 2;
	return Toshi::TMath::FloorToInt(static_cast<float>(first) + static_cast<float>(rest) * (firstStretch / stretch));
}

} // namespace jpog::pguicore
