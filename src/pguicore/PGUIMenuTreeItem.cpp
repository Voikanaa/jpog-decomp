#include "pguicore/PGUIMenuTreeItem.h"

#include "pguicore/MenuHelpers.h"
#include "pguicore/PGUIMenuTreeItemStyle.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIWidget.h"

using namespace jpog::pguicore;
using namespace Toshi;

PGUIMenuTreeItem::PGUIMenuTreeItem(PGUIMenuTreeItemStyle* style, int valueCount, unsigned int state)
    : PGUIItemData(valueCount, state), m_pStyle(style)
{
}

PGUIMenuTreeItem::PGUIMenuTreeItem(PGUIMenuTreeItemStyle* style, const TLString& text)
    : PGUIItemData(style != nullptr ? style->GetParameterCount() : 0, TGUIWidget::STATE_VISIBLE), m_pStyle(style)
{
	// The original writes past the values if the style has no parameters.
	if (style != nullptr && style->GetParameterCount() > 0)
		GetParameterValues()[0] = text;
}

// As in the original, the copies are visible and enabled. The original crashes without a style.
PGUIMenuTreeItem::PGUIMenuTreeItem(const PGUIMenuTreeItem& other) : PGUIItemData(other), m_pStyle(other.m_pStyle)
{
	SetState(TGUIWidget::STATE_VISIBLE | TGUIWidget::STATE_ENABLED);
	for (const PGUIMenuTreeItem* item = GetFirstItem(other); item != nullptr; item = GetNextItem(item))
		AddItem(item->Clone());
}

PGUIMenuTreeItem::~PGUIMenuTreeItem()
{
}

PGUIMenuTreeItem* PGUIMenuTreeItem::Clone() const
{
	return new PGUIMenuTreeItem(*this);
}

PGUIMenuTreeItemStyle* PGUIMenuTreeItem::GetStyle() const
{
	return m_pStyle;
}

void PGUIMenuTreeItem::SetStyle(PGUIMenuTreeItemStyle* style)
{
	m_pStyle = style;
}

PGUIMenuTreeItem* PGUIMenuTreeItem::GetParent() const
{
	return m_pParent;
}

void PGUIMenuTreeItem::SetParent(PGUIMenuTreeItem* parent)
{
	m_pParent = parent;
}

const TNodeList<PGUIItemData>& PGUIMenuTreeItem::GetChildren() const
{
	return m_oChildren;
}

void PGUIMenuTreeItem::AddItem(PGUIMenuTreeItem* item)
{
	item->m_pParent = this;
	m_oChildren.InsertTail(item);
}

PGUIMenuTreeItem* PGUIMenuTreeItem::AddItem(const TLString& text, unsigned int state)
{
	if (PGUIMenuTreeItem* item = FindChildItem(text, false))
		return item;
	auto* item = new PGUIMenuTreeItem(m_pStyle, text);
	item->SetState(state);
	AddItem(item);
	return item;
}

void PGUIMenuTreeItem::RemoveItem(PGUIMenuTreeItem* item)
{
	item->m_pParent = nullptr;
	m_oChildren.Remove(item);
}

void PGUIMenuTreeItem::DeleteItem(PGUIMenuTreeItem* item)
{
	RemoveItem(item);
	delete item;
}

PGUIMenuTreeItem* PGUIMenuTreeItem::FindChildItem(int index)
{
	PGUIMenuTreeItem* item = GetFirstItem(*this);
	for (; index > 0 && item != nullptr; --index)
		item = GetNextItem(item);
	return item;
}

PGUIMenuTreeItem* PGUIMenuTreeItem::FindChildItem(const TLString& text, bool recursive)
{
	for (PGUIMenuTreeItem* item = GetFirstItem(*this); item != nullptr; item = GetNextItem(item))
	{
		// The original also looks at the text of items without values.
		if (GetValueCount(item->GetParameterValues()) > 0 && item->GetParameterValues()[0] == text)
			return item;
		if (PGUIMenuTreeItem* found = recursive ? item->FindChildItem(text, true) : nullptr)
			return found;
	}
	return nullptr;
}

PGUIMenuTreeItem* PGUIMenuTreeItem::ChooseNextItem(int direction)
{
	if (m_pParent == nullptr)
		return nullptr; // the original crashes
	const TNodeList<PGUIItemData>& items = m_pParent->m_oChildren;
	PGUIItemData* item = this;
	do
	{
		if (direction > 0)
			item = item == items.Last() ? items.Begin() : item->Next();
		else if (direction < 0)
			item = item == items.Begin() ? items.Last() : item->Prev();
		if (item->CanSelect())
			return static_cast<PGUIMenuTreeItem*>(item);
	} while (item != this);
	return nullptr;
}

PGUIMenuTreeItem* PGUIMenuTreeItem::ChooseChildItem()
{
	PGUIMenuTreeItem* item = GetFirstItem(*this);
	return item == nullptr || item->CanSelect() ? item : item->ChooseNextItem(1);
}

bool PGUIMenuTreeItem::IsParentOf(PGUIMenuTreeItem* item) const
{
	const PGUIMenuTreeItem* parent = item->m_pParent;
	while (parent != nullptr && parent != this)
		parent = parent->m_pParent;
	return parent != nullptr;
}

void PGUIMenuTreeItem::RecurseTree(Callback before, Callback after, Callback enter, void* data)
{
	if (enter != nullptr && !enter(this, data))
		return;
	PGUIMenuTreeItem* next = nullptr;
	for (PGUIMenuTreeItem* item = GetFirstItem(*this); item != nullptr; item = next)
	{
		next = GetNextItem(item); // `after` can delete the item
		if (before != nullptr)
			before(item, data);
		item->RecurseTree(before, after, enter, data);
		if (after != nullptr)
			after(item, data);
	}
}
