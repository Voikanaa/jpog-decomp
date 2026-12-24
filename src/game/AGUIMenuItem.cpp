#include "game/AGUIMenuItem.h"

#include "pguicore/PGUIMenuTreeItemStyle.h"
#include "ppropertyparser/PPropertyValue.h"

using Toshi::TLString;
using Toshi::TPCString;

AGUIMenuItem::AGUIMenuItem(PGUIMenuTreeItemStyle* style, unsigned int state)
    : PGUIMenuTreeItem(style, style->GetParameterCount(), state), m_eHintType(HINT_PARK), m_eType(ITEM_MENU)
{
}

AGUIMenuItem::AGUIMenuItem(PGUIMenuTreeItemStyle* style, TPCString command, TLString hint, const PPropertyValue& value,
                           ItemType type, unsigned int state)
    : PGUIMenuTreeItem(style, 1, state), m_sCommand(command), m_aHints{hint, hint}, m_eHintType(HINT_PARK),
      m_eType(type)
{
	GetParameterValues()[0] = value;
}

AGUIMenuItem::AGUIMenuItem(PGUIMenuTreeItemStyle* style, TPCString command, TLString* const hints,
                           const PPropertyValue& value, ItemType type, unsigned int state)
    : PGUIMenuTreeItem(style, 1, state), m_sCommand(command), m_aHints{hints[0], hints[1]}, m_eHintType(HINT_PARK),
      m_eType(type)
{
	GetParameterValues()[0] = value;
}

AGUIMenuItem::AGUIMenuItem(PGUIMenuTreeItemStyle* style, TPCString command, TLString hint, const PPropertyValue& value1,
                           const PPropertyValue& value2, ItemType type, unsigned int state)
    : PGUIMenuTreeItem(style, 2, state), m_sCommand(command), m_aHints{hint, hint}, m_eHintType(HINT_PARK),
      m_eType(type)
{
	GetParameterValues()[0] = value1;
	GetParameterValues()[1] = value2;
}

AGUIMenuItem::AGUIMenuItem(PGUIMenuTreeItemStyle* style, TPCString command, TLString* const hints,
                           const PPropertyValue& value1, const PPropertyValue& value2, ItemType type,
                           unsigned int state)
    : PGUIMenuTreeItem(style, 2, state), m_sCommand(command), m_aHints{hints[0], hints[1]}, m_eHintType(HINT_PARK),
      m_eType(type)
{
	GetParameterValues()[0] = value1;
	GetParameterValues()[1] = value2;
}

AGUIMenuItem::AGUIMenuItem(const AGUIMenuItem& other) = default;

AGUIMenuItem::~AGUIMenuItem() = default;

AGUIMenuItem* AGUIMenuItem::Clone() const
{
	return new AGUIMenuItem(*this);
}

AGUIMenuItem::ItemType AGUIMenuItem::GetType() const
{
	return m_eType;
}

TPCString AGUIMenuItem::GetCommand() const
{
	return m_sCommand;
}

TLString AGUIMenuItem::GetHint() const
{
	return m_aHints[m_eHintType];
}

void AGUIMenuItem::SetHintType(HintTypes type)
{
	m_eHintType = type;
}

void AGUIMenuItem::AddItem(AGUIMenuItem* item)
{
	PGUIMenuTreeItem::AddItem(item);
}

AGUIMenuItem* AGUIMenuItem::AddItem(const TLString& text, ItemType type, unsigned int state)
{
	if (PGUIMenuTreeItem* item = PGUIMenuTreeItem::FindChildItem(text, false))
		return static_cast<AGUIMenuItem*>(item);
	auto* item =
	    new AGUIMenuItem(GetStyle(), TPCString(), TLString(), PPropertyValue(text), PPropertyValue(), type, state);
	PGUIMenuTreeItem::AddItem(item);
	return item;
}

AGUIMenuItem* AGUIMenuItem::FindChildItem(const TPCString& command, bool isRecursive)
{
	const auto& children = GetChildren();
	for (PGUIItemData* child = children.Begin(); child != children.End(); child = child->Next())
	{
		auto* item = static_cast<AGUIMenuItem*>(child);
		if (item->GetCommand() == command)
			return item;
		if (isRecursive)
		{
			if (AGUIMenuItem* found = item->FindChildItem(command, true))
				return found;
		}
	}
	return nullptr;
}
