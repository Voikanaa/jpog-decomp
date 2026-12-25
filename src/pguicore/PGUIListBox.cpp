#include "pguicore/PGUIListBox.h"

#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/PGUIListItem.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/WidgetHelpers.h"
#include "toshi/gui/TGUIInputContext.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/input/TInputDevice.h"

#include <cstdlib>

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr const char* CLASS_NAME = "PGUIListBox";

constexpr const char* ARRANGE_MODE_NAMES[] = {"horizontal", "vertical", "grid"};
constexpr const char* SELECTION_MODE_NAMES[] = {"None", "Enabled", "Disabled", "Any"};

enum Part : int
{
	PART_BACKGROUND,
	PART_BUCKET, // where the items are
	PART_SCROLL_BACK,
	PART_SCROLL_FORWARD,
	PART_EFFECT,
};

} // namespace

PGUI_DEFINE_CLASS(PGUIListBox, TGUIWidget, TGUIWidgetInfo, ms_widget_info)

void PGUIListBox::InitialiseStatic()
{
	using This = PGUIListBox;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, TGUIWidget::ms_oPropertySet);
	properties.AddEnum("orientation", &This::Set_orientation_property, &This::Get_orientation_property,
	                   ARRANGE_MODE_NAMES);
	properties.AddEnum("scrollbarpos", &This::Set_scrollbarpos_property, &This::Get_scrollbarpos_property,
	                   {ms_paPlacementNames, 2});
	properties.AddEnum("selectionmode", &This::Set_selectionmode_property, &This::Get_selectionmode_property,
	                   SELECTION_MODE_NAMES);
	properties.Add("scrollbarstyle", &This::Set_scrollbarstyle_property, &This::Get_scrollbarstyle_property,
	               PPropertyValue::TYPE_TPCSTRING);
	properties.Add("listitemstyle", &This::Set_listitemstyle_property, &This::Get_listitemstyle_property,
	               PPropertyValue::TYPE_TPCSTRING);
	ms_widget_info = RegisterWidgetClass(
	    CLASS_NAME, "List Box", ms_oPropertySetOrdered, TGUIWidget::ms_widget_info, true, 0,
	    {"background", "bucket", "scrollback", "scrollforward", "effect"},
	    {{"scrollableback", STATE_SCROLLABLE_BACKWARD}, {"scrollableforward", STATE_SCROLLABLE_FORWARD}});
}

PGUIListBox::PGUIListBox() : m_oItemChangeEmitter(this), m_oActionEmitter(this)
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIListBox::PGUIListBox(const PGUIListBox& other)
    : TGUIWidget(other), m_oItemChangeEmitter(this), m_oActionEmitter(this), m_eArrangeMode(other.m_eArrangeMode),
      m_eScrollBarPosition(other.m_eScrollBarPosition), m_pListItemStyle(other.m_pListItemStyle),
      m_pBlankItem(other.m_pBlankItem != nullptr ? other.m_pBlankItem->Clone() : nullptr),
      m_bHoverSelect(other.m_bHoverSelect), m_eSelectionMode(other.m_eSelectionMode)
{
	if (other.m_bHasScrollBar)
		delete m_oChildren.Begin(); // the copy; SetScrollBarStyle makes one
	SetScrollBarStyle(other.m_pScrollBarStyle);
	for (PGUIItemData* item = other.m_oItems.Begin(); item != other.m_oItems.End(); item = item->Next())
		m_oItems.InsertTail(item->Clone());
	if (m_oItems.Count() > 0)
		m_pFirstItem = m_pSelectedItem = m_oItems.Begin();
}

PGUIListBox::~PGUIListBox()
{
	while (m_oItems.Count() > 0)
		m_oItems.Remove(m_oItems.Begin());
}

PGUIListBox* PGUIListBox::Clone() const
{
	return new PGUIListBox(*this);
}

PGUI_DEFINE_STATIC_WIDGET_INFO(PGUIListBox)

bool PGUIListBox::Deserialise(const PProperties* properties)
{
	if (!TGUIWidget::Deserialise(properties))
		return false;
	if (m_oItems.Count() > 0)
	{
		SelectItemImpl(m_oItems.Begin());
		RefreshItemList();
	}
	return true;
}

bool PGUIListBox::Serialise(PProperties* properties)
{
	return TGUIWidget::Serialise(properties);
}

bool PGUIListBox::DeserialiseChildren(const PProperties*)
{
	return true;
}

bool PGUIListBox::SerialiseChildren(PProperties*)
{
	return true;
}

bool PGUIListBox::ManagesChildren() const
{
	return true;
}

bool PGUIListBox::AcceptsFocus() const
{
	return true;
}

TGUIWidget* PGUIListBox::AllowsFocus(TGUIWidget*)
{
	return this;
}

void PGUIListBox::Pack()
{
	int backWidth = 0;
	int backHeight = 0;
	int forwardWidth = 0;
	int forwardHeight = 0;
	if (m_pStyle != nullptr)
	{
		m_pStyle->GetComponentPreferredSize(PART_SCROLL_BACK, m_aParameters.get(), backWidth, backHeight);
		m_pStyle->GetComponentPreferredSize(PART_SCROLL_FORWARD, m_aParameters.get(), forwardWidth, forwardHeight);
		if (m_eArrangeMode == ARRANGE_HORIZONTAL)
		{
			SetComponentBBox(PART_SCROLL_BACK, 0, 0, backWidth, m_iHeight);
			SetComponentBBox(PART_SCROLL_FORWARD, m_iWidth - forwardWidth, 0, forwardWidth, m_iHeight);
			SetComponentBBox(PART_BUCKET, backWidth, 0, m_iWidth - (backWidth + forwardWidth), m_iHeight);
		}
		else
		{
			SetComponentBBox(PART_SCROLL_BACK, 0, 0, m_iWidth, backHeight);
			SetComponentBBox(PART_SCROLL_FORWARD, 0, m_iHeight - forwardHeight, m_iWidth, forwardHeight);
			SetComponentBBox(PART_BUCKET, 0, backHeight, m_iWidth, m_iHeight - (backHeight + forwardHeight));
		}
		SetComponentBBox(PART_BACKGROUND, 0, 0, m_iWidth, m_iHeight);
		SetComponentBBox(PART_EFFECT, 0, 0, m_iWidth, m_iHeight);
	}
	GenerateItemList();
	RefreshItemList();
	m_bValidated = true;
}

void PGUIListBox::Layout(short, short)
{
	m_bLayoutValid = true;
	if (IsFixedSize(*this))
		return;
	ContentSize size(0, 0);
	if (m_pStyle != nullptr)
	{
		for (const Part part : {PART_SCROLL_BACK, PART_SCROLL_FORWARD, PART_BUCKET})
		{
			int width = 0;
			int height = 0;
			if (!m_pStyle->GetComponentPreferredSize(part, m_aParameters.get(), width, height))
				continue;
			if (m_eArrangeMode == ARRANGE_HORIZONTAL)
			{
				size.m_iWidth += width;
				size.m_iHeight = std::max(size.m_iHeight, height);
			}
			else
			{
				size.m_iWidth = std::max(size.m_iWidth, width);
				size.m_iHeight += height;
			}
		}
		size.Add(m_pStyle, m_aParameters.get(), PART_BACKGROUND);
	}
	size.Apply(*this);
}

bool PGUIListBox::OnButtonPress(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonPress(event, action) || DoButtonEvent(event, action))
		return true;
	if ((action & ACTION_SELECT) != 0)
	{
		HitSelectedItem();
		return true;
	}
	if ((action & ACTION_POINTER) == 0)
		return false;
	int x = 0;
	int y = 0;
	TransformDeviceToWidget(GetScreen()->GetPointerPositionX(), GetScreen()->GetPointerPositionY(), x, y);
	if (Contains(m_aComponentCaches[PART_SCROLL_BACK].GetBBox(), x, y))
		Navigate(event, -1);
	else if (Contains(m_aComponentCaches[PART_SCROLL_FORWARD].GetBBox(), x, y))
		Navigate(event, 1);
	else
	{
		SelectItemAtPoint(x, y);
		HitSelectedItem();
	}
	return true;
}

bool PGUIListBox::OnButtonRepeat(TInputInterface::InputEvent* event, int action)
{
	return TGUIWidget::OnButtonRepeat(event, action) || DoButtonEvent(event, action);
}

bool PGUIListBox::OnPointerMove(int x, int y)
{
	if (m_bHoverSelect)
		SelectItemAtPoint(x, y);
	return false;
}

void PGUIListBox::NotifyFocusLost(TGUIWidget* to, TGUIWidget* from)
{
	if (m_pSelectedWidget != nullptr)
		m_pSelectedWidget->SetFocused(false);
	TGUIWidget::NotifyFocusLost(to, from);
}

void PGUIListBox::NotifyFocusGained(TGUIWidget* to, TGUIWidget* from)
{
	if (to == this)
	{
		if (m_pSelectedItem == nullptr && m_pFirstItem != nullptr)
		{
			SelectItemImpl(m_pFirstItem);
			RefreshItemList();
		}
		if (m_pSelectedWidget != nullptr)
			m_pSelectedWidget->SetFocused(true);
	}
	else if (to->GetParentWidget() == this && to->IsA(PGUIListItem::m_sClass))
	{
		PGUIItemData* item = FindWidgetItem(static_cast<PGUIListItem*>(to));
		if (item != m_pSelectedItem)
		{
			SelectItemImpl(item);
			RefreshItemList();
		}
	}
	TGUIWidget::NotifyFocusGained(to, from);
}

void PGUIListBox::HitSelectedItem()
{
	bool canChoose = false;
	if (m_pSelectedItem != nullptr)
	{
		const bool isEnabled = (m_pSelectedItem->GetState() & STATE_ENABLED) != 0;
		canChoose = (m_eSelectionMode & (isEnabled ? SELECTION_ENABLED : SELECTION_DISABLED)) != 0;
	}
	PlayWidgetSound(*this, CLASS_NAME, canChoose ? "select" : "select_fail");
	if (!canChoose)
		return;
	TGUIActionEvent event;
	m_oActionEmitter.Throw(&event);
}

bool PGUIListBox::DoButtonEvent(TInputInterface::InputEvent* event, int action)
{
	if (m_pSelectedWidget == nullptr || m_pSelectedItem == nullptr)
	{
		PlayWidgetSound(*this, CLASS_NAME, "decrement_fail");
		return false;
	}
	if (m_eArrangeMode == ARRANGE_GRID)
	{
		const int widgetIndex = static_cast<PGUIListItem*>(m_pSelectedWidget)->GetIndex();
		const int index = widgetIndex - m_iFirstItemWidget;
		if ((action & ACTION_RIGHT) != 0)
			return (index + 1) % m_iColumns != 0 && Navigate(event, 1);
		if ((action & ACTION_LEFT) != 0)
			return index % m_iColumns != 0 && Navigate(event, -1);
		if ((action & ACTION_UP) != 0)
			return index >= m_iColumns && Navigate(event, -m_iColumns);
		if ((action & ACTION_DOWN) != 0)
			return widgetIndex < m_oItems.Count() - m_iColumns && Navigate(event, m_iColumns);
		return false;
	}
	const bool isVertical = m_eArrangeMode == ARRANGE_VERTICAL;
	if ((action & (isVertical ? ACTION_UP : ACTION_LEFT)) != 0)
		return Navigate(event, -1);
	if ((action & (isVertical ? ACTION_DOWN : ACTION_RIGHT)) != 0)
		return Navigate(event, 1);
	if (event->GetDoodad() == DOODAD_WHEEL_UP)
		return Navigate(event, -1);
	if (event->GetDoodad() == DOODAD_WHEEL_DOWN)
		return Navigate(event, 1);
	return false;
}

bool PGUIListBox::Navigate(TInputInterface::InputEvent* event, int step)
{
	if (m_pSelectedItem == nullptr || step == 0)
		return false;
	const bool isForward = step > 0;
	const auto getNext = [&](const PGUIItemData* item)
	{ return isForward ? GetNext(m_oItems, item) : GetPrevious(m_oItems, item); };

	PGUIItemData* item = m_pSelectedItem;
	if (std::abs(step) == 1)
	{
		item = getNext(item);
		if (item == nullptr)
		{
			PlayWidgetSound(*this, CLASS_NAME, "decrement_fail"); // in both directions
			return true;
		}
	}
	else
		for (int i = 0; i < std::abs(step) && getNext(item) != nullptr; ++i)
			item = getNext(item);

	PlayWidgetSound(*this, CLASS_NAME, isForward ? "increment" : "decrement");
	// One step keeps an item visible on the other side of the selected one, if there is one.
	if (std::abs(step) == 1 && m_pSelectedWidget != nullptr && getNext(item) != nullptr)
	{
		const int index = static_cast<PGUIListItem*>(m_pSelectedWidget)->GetIndex();
		if (isForward && index == m_iVisibleCount - 2)
			SetFirstItem(m_pFirstItem->Next());
		else if (!isForward && index == 1)
			SetFirstItem(getNext(item));
	}
	SelectItemImpl(item);
	RefreshItemList();
	event->GetSource()->StartRepeat(event->GetDoodad(), NAVIGATION_REPEAT_DELAY, NAVIGATION_REPEAT_INTERVAL);
	return true;
}

void PGUIListBox::GenerateItemList()
{
	if (m_pStyle == nullptr || m_pListItemStyle == nullptr)
		return;
	if (m_oItems.Count() > 0 && m_pSelectedItem == nullptr)
		SelectItemImpl(m_oItems.Begin());
	int x = 0;
	int y = 0;
	int width = 0;
	int height = 0;
	GetComponentInteriorBBox(PART_BUCKET, x, y, width, height);

	// One widget shows how large they are.
	TGUIWidget* widget = nullptr;
	if (m_iWidgetCount == 0)
	{
		widget = MakeNewItem();
		AddWidget(widget, false);
		if (m_pBlankItem != nullptr)
			m_pBlankItem->UpdateWidget(widget);
		m_iWidgetCount = 1;
	}
	else
		widget = GetFirstItemWidget();
	widget->Layout(-1, -1);
	widget->Pack();
	widget->SetPosition(x, y);
	if (m_eArrangeMode == ARRANGE_HORIZONTAL)
		widget->SetHeight(height);
	else if (m_eArrangeMode == ARRANGE_VERTICAL)
		widget->SetWidth(width);
	if (widget->GetSizeModeHoriz() == SIZE_FREE)
		widget->SetWidth(width);
	if (widget->GetSizeModeVert() == SIZE_FREE)
		widget->SetHeight(height);
	m_iItemWidth = widget->GetWidth();
	m_iItemHeight = widget->GetHeight();
	if (m_iItemWidth <= 0 || m_iItemHeight <= 0)
		return;

	const int columns = m_eArrangeMode == ARRANGE_VERTICAL ? 1 : width / m_iItemWidth;
	const int rows = m_eArrangeMode == ARRANGE_HORIZONTAL ? 1 : height / m_iItemHeight;
	const int count = rows * columns;
	if (count == 0)
		widget->SetVisible(false); // stays as a child, and each call makes another one, as in the original
	else
		for (int i = m_oChildren.Count() - m_iFirstItemWidget; i < count; ++i)
			AddWidget(MakeNewItem(), false);

	widget = GetFirstItemWidget();
	for (int row = 0; row < rows; ++row)
		for (int column = 0; column < columns; ++column)
		{
			widget->SetPosition(x + column * m_iItemWidth, y + row * m_iItemHeight);
			widget->SetSize(m_iItemWidth, m_iItemHeight);
			widget->SetVisible(true);
			widget = widget->Next();
		}
	if (widget != nullptr)
		for (; widget != m_oChildren.End(); widget = widget->Next())
			widget->SetVisible(false);
	m_iWidgetCount = count;
	m_iVisibleCount = count;
	m_iColumns = columns;
	m_iRows = rows;
}

TGUIWidget* PGUIListBox::MakeNewItem()
{
	if (m_pListItemStyle == nullptr)
		return nullptr;
	auto* widget = static_cast<TGUIWidget*>(m_pListItemStyle->GetWidgetInfo()->GetTClass()->CreateObject());
	widget->Create(GetInterface(), m_pListItemStyle, TPCString());
	widget->Layout(-1, -1);
	widget->Pack();
	widget->SetEnabled(true);
	widget->SetVisible(true);
	return widget;
}

void PGUIListBox::RefreshItemList()
{
	if (m_pStyle == nullptr || m_pListItemStyle == nullptr)
		return;
	m_pSelectedWidget = nullptr;
	if (m_iWidgetCount == 0)
		GenerateItemList();

	PGUIListItem* first = GetFirstItemWidget();
	TGUIWidget* widget = first != nullptr ? first : m_oChildren.End();
	PGUIItemData* item = m_pFirstItem;
	for (int i = 0; item != nullptr && widget != m_oChildren.End() && i < m_iVisibleCount; ++i)
	{
		item->UpdateWidget(widget);
		const unsigned int unavailable = IsEnabled() ? 0u : static_cast<unsigned int>(STATE_ENABLED);
		widget->SetState(~static_cast<unsigned int>(STATE_FOCUSED), (item->GetState() & ~unavailable) | STATE_VISIBLE);
		widget->Pack();
		auto* itemWidget = static_cast<PGUIListItem*>(widget);
		itemWidget->SetData(item);
		itemWidget->SetIndex(i);
		if (item == m_pSelectedItem)
		{
			widget->SetFocused(IsFocused());
			m_pSelectedWidget = widget;
		}
		else
			widget->SetFocused(false);
		item = GetNext(m_oItems, item);
		widget = widget->Next();
	}
	SetScrollableForward(m_iVisibleCount > 0 && widget == m_oChildren.End() && item != nullptr);
	SetScrollableBackward(m_iVisibleCount > 0 && m_pFirstItem != nullptr &&
	                      GetPrevious(m_oItems, m_pFirstItem) != nullptr);
	for (; widget != m_oChildren.End(); widget = widget->Next())
	{
		widget->SetVisible(false);
		auto* itemWidget = static_cast<PGUIListItem*>(widget);
		itemWidget->SetData(nullptr);
		itemWidget->SetIndex(-1);
	}
}

void PGUIListBox::DeleteItemList()
{
	if (m_iWidgetCount == 0)
		return;
	m_pSelectedWidget = nullptr; // the original keeps it
	while (TGUIWidget* widget = GetFirstItemWidget())
		delete widget;
	m_iWidgetCount = 0;
}

void PGUIListBox::SizeToFit(int maxCount)
{
	RefreshItemList();
	int x = 0;
	int y = 0;
	int bucketWidth = 0;
	int bucketHeight = 0;
	GetComponentInteriorBBox(PART_BUCKET, x, y, bucketWidth, bucketHeight);
	int width = 0;
	int height = 0;
	if (m_pBlankItem == nullptr)
	{
		// As large as the largest item.
		TGUIWidget* widget = GetFirstItemWidget();
		if (widget == nullptr)
			return;
		widget->SetSizeMode(SIZE_FREE, SIZE_FREE);
		int count = 0;
		for (PGUIItemData* item = m_oItems.Begin(); item != m_oItems.End() && count < maxCount; item = item->Next())
		{
			item->UpdateWidget(widget);
			widget->Layout(-1, -1);
			widget->Pack();
			width = std::max(width, widget->GetWidth());
			height = std::max(height, widget->GetHeight());
			++count;
		}
		widget->SetFixedSize(width, height);
		(m_eArrangeMode == ARRANGE_VERTICAL ? height : width) *= count;
	}
	else
	{
		width = m_iItemWidth * (m_eArrangeMode == ARRANGE_HORIZONTAL ? maxCount : 1);
		height = m_iItemHeight * (m_eArrangeMode == ARRANGE_VERTICAL ? maxCount : 1);
	}
	SetFixedSize(width - bucketWidth + m_iWidth, height - bucketHeight + m_iHeight);
}

void PGUIListBox::SizeToFit(int rows, int columns)
{
	RefreshItemList();
	int x = 0;
	int y = 0;
	int bucketWidth = 0;
	int bucketHeight = 0;
	GetComponentInteriorBBox(PART_BUCKET, x, y, bucketWidth, bucketHeight);
	SetFixedSize(columns * m_iItemWidth - bucketWidth + m_iWidth, rows * m_iItemHeight - bucketHeight + m_iHeight);
}

PGUIListItem* PGUIListBox::GetFirstItemWidget()
{
	TGUIWidget* widget = m_oChildren.Begin();
	for (int i = 0; i < m_iFirstItemWidget && widget != m_oChildren.End(); ++i)
		widget = widget->Next();
	// The original returns the end of the list if there are no items.
	return widget != m_oChildren.End() ? static_cast<PGUIListItem*>(widget) : nullptr;
}

PGUIListItem* PGUIListBox::FindItemWidget(PGUIItemData* item)
{
	TGUIWidget* widget = GetFirstItemWidget();
	if (widget == nullptr)
		return nullptr;
	for (PGUIItemData* shown = m_pFirstItem; shown != nullptr && widget != m_oChildren.End();
	     shown = GetNext(m_oItems, shown), widget = widget->Next())
		if (shown == item)
			return static_cast<PGUIListItem*>(widget);
	return nullptr;
}

PGUIItemData* PGUIListBox::FindWidgetItem(PGUIListItem* widget)
{
	TGUIWidget* current = GetFirstItemWidget();
	if (current == nullptr)
		return nullptr;
	for (PGUIItemData* shown = m_pFirstItem; shown != nullptr && current != m_oChildren.End();
	     shown = GetNext(m_oItems, shown), current = current->Next())
		if (current == widget)
			return shown;
	return nullptr;
}

void PGUIListBox::AddItem(PGUIItemData* item)
{
	AddItemImpl(item);
}

void PGUIListBox::AddItemImpl(PGUIItemData* item)
{
	m_oItems.InsertTail(item);
	if (m_pFirstItem == nullptr)
		m_pFirstItem = item;
	if (m_pSelectedItem == nullptr)
		SelectItemImpl(item);
}

void PGUIListBox::RemoveItem(PGUIItemData* item)
{
	RemoveItemImpl(item);
	RefreshItemList();
}

void PGUIListBox::RemoveItemImpl(PGUIItemData* item)
{
	PGUIItemData* next = GetNext(m_oItems, item);
	PGUIItemData* previous = GetPrevious(m_oItems, item);
	PGUIItemData* neighbour = next != nullptr ? next : previous;
	if (m_pSelectedItem == item)
		SelectItemImpl(neighbour);
	const bool isFirst = m_pFirstItem == item;
	if (isFirst)
		m_pFirstItem = neighbour;
	m_oItems.Remove(item);
	// At the end, one more comes into sight so that the list stays filled. The original does this before it removes the
	// item, and crashes if that is the one.
	if (!isFirst && !IsScrollableForward() && IsScrollableBackward() && GetPrevious(m_oItems, m_pFirstItem) != nullptr)
		m_pFirstItem = GetPrevious(m_oItems, m_pFirstItem);
	delete item;
}

void PGUIListBox::RemoveAllItems()
{
	RemoveAllItemsImpl();
}

void PGUIListBox::RemoveAllItemsImpl()
{
	m_pSelectedItem = nullptr;
	m_pFirstItem = nullptr;
	m_oItems.DeleteAll();
}

TNodeList<PGUIItemData>* PGUIListBox::GetItemData()
{
	return &m_oItems;
}

PGUIItemData* PGUIListBox::GetSelectedItem()
{
	return m_pSelectedItem;
}

void PGUIListBox::SelectItem(PGUIItemData* item)
{
	SelectItemImpl(item);
	RefreshItemList();
}

void PGUIListBox::SelectItemAtPoint(int x, int y)
{
	TGUIWidget* widget = GetChildAtPoint(x, y, STATE_VISIBLE, STATE_VISIBLE);
	SelectItemImpl(widget != nullptr ? FindWidgetItem(static_cast<PGUIListItem*>(widget)) : nullptr);
	RefreshItemList();
}

void PGUIListBox::SelectItemImpl(PGUIItemData* item)
{
	if (m_pSelectedItem == item)
		return;
	if (item == m_oItems.End())
		item = nullptr;
	if (m_pSelectedItem != nullptr)
		m_pSelectedItem->RemoveState(STATE_SELECTED);
	m_pSelectedItem = item;
	m_pSelectedWidget = nullptr;
	if (item != nullptr)
	{
		item->AddState(STATE_SELECTED);
		EnsureVisibleImpl(item);
	}
	const bool isEnabled = item != nullptr && (item->GetState() & STATE_ENABLED) != 0;
	for (TGUIWidgetAction* action = m_oActions.Head(); action != nullptr; action = m_oActions.Next(action))
		action->SetEnabled(isEnabled);
	if (TGUIScreen* screen = GetScreen())
		screen->GetInputContext()->UpdateStatusDisplay();
	PGUIItemChangeEvent event{m_pSelectedItem};
	m_oItemChangeEmitter.Throw(&event);
}

void PGUIListBox::EnsureVisible(PGUIItemData* item)
{
	EnsureVisibleImpl(item);
	RefreshItemList();
}

void PGUIListBox::EnsureVisibleImpl(PGUIItemData* item)
{
	if (item != nullptr && FindItemWidget(item) == nullptr) // the original never returns for null
		m_pFirstItem = FindFirstVisible(m_oItems, item, m_pFirstItem, m_iWidgetCount);
}

bool PGUIListBox::IsItemVisible(PGUIItemData* item)
{
	return FindItemWidget(item) != nullptr;
}

void PGUIListBox::SetFirstItem(PGUIItemData* item)
{
	m_pFirstItem = item;
}

void PGUIListBox::SetOrientation(ArrangeMode mode)
{
	m_eArrangeMode = mode;
}

void PGUIListBox::SetOrientation(int mode)
{
	if (mode >= ARRANGE_HORIZONTAL && mode <= ARRANGE_GRID)
		m_eArrangeMode = static_cast<ArrangeMode>(mode);
	if (PGUISliderBar* scrollBar = GetScrollBar())
		scrollBar->SetOrientation(mode);
}

void PGUIListBox::SetSelectionMode(SelectionMode mode)
{
	m_eSelectionMode = mode;
}

PGUIListBox::SelectionMode PGUIListBox::GetSelectionMode() const
{
	return m_eSelectionMode;
}

void PGUIListBox::SetHoverSelectMode(bool hoverSelect)
{
	m_bHoverSelect = hoverSelect;
}

bool PGUIListBox::GetHoverSelectMode() const
{
	return m_bHoverSelect;
}

void PGUIListBox::SetBlankItem(PGUIItemData* item)
{
	m_pBlankItem = item;
}

PGUIItemData* PGUIListBox::GetBlankItem()
{
	return m_pBlankItem;
}

void PGUIListBox::SetListItemStyle(const TPCString& name)
{
	TGUIStyle* style = GetInterface()->FindStyleInstance(name);
	if (style == nullptr || style->GetWidgetInfo()->GetTClass()->IsA(PGUIListItem::m_sClass))
		SetListItemStyle(style);
}

void PGUIListBox::SetListItemStyle(TGUIStyle* style)
{
	m_pListItemStyle = style;
	DeleteItemList();
}

TGUIStyle* PGUIListBox::GetListItemStyle() const
{
	return m_pListItemStyle;
}

void PGUIListBox::SetScrollBarStyle(const TPCString& name)
{
	TGUIStyle* style = GetInterface()->FindStyleInstance(name);
	// The original crashes if there is no such style.
	if (style != nullptr && style->GetWidgetInfo()->GetTClass()->IsA(PGUISliderBar::m_sClass))
		SetScrollBarStyle(style);
}

void PGUIListBox::SetScrollBarStyle(TGUIStyle* style)
{
	if (style == m_pScrollBarStyle)
		return;
	delete GetScrollBar();
	m_pScrollBarStyle = style;
	m_bHasScrollBar = style != nullptr;
	m_iFirstItemWidget = m_bHasScrollBar ? 1 : 0;
	if (style == nullptr)
		return;
	auto* scrollBar = static_cast<PGUISliderBar*>(style->GetWidgetInfo()->GetTClass()->CreateObject());
	scrollBar->Create(GetInterface(), style, TPCString());
	scrollBar->SetSizeMode(SIZE_FREE, SIZE_FREE);
	scrollBar->SetEnabled(true);
	scrollBar->SetVisible(true);
	AddWidget(scrollBar, true); // the original forgets this, and takes the first item for the scroll bar
}

TGUIStyle* PGUIListBox::GetScrollBarStyle() const
{
	return m_pScrollBarStyle;
}

void PGUIListBox::SetScrollBarPosition(int position)
{
	if (position == PLACEMENT_BEFORE || position == PLACEMENT_AFTER)
		m_eScrollBarPosition = static_cast<Placement>(position);
}

void PGUIListBox::SetScrollBarPosition(Placement position)
{
	m_eScrollBarPosition = position;
}

PGUISliderBar* PGUIListBox::GetScrollBar()
{
	return m_bHasScrollBar ? static_cast<PGUISliderBar*>(m_oChildren.Begin()) : nullptr;
}

void PGUIListBox::SetScrollableBackward(bool scrollable)
{
	SetState(STATE_SCROLLABLE_BACKWARD, scrollable);
}

void PGUIListBox::SetScrollableForward(bool scrollable)
{
	SetState(STATE_SCROLLABLE_FORWARD, scrollable);
}

bool PGUIListBox::IsScrollableBackward() const
{
	return IsState(STATE_SCROLLABLE_BACKWARD);
}

bool PGUIListBox::IsScrollableForward() const
{
	return IsState(STATE_SCROLLABLE_FORWARD);
}

PPropertyValue PGUIListBox::Get_orientation_property() const
{
	return PPropertyValue(static_cast<int>(m_eArrangeMode));
}

void PGUIListBox::Set_orientation_property(const PPropertyValue& value)
{
	SetOrientation(value.GetInteger());
}

bool PGUIListBox::Val_orientation_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() >= ARRANGE_HORIZONTAL &&
	       value.GetInteger() <= ARRANGE_GRID;
}

PGUI_DEFINE_PROPERTY_IN_RANGE(PGUIListBox, scrollbarpos, m_eScrollBarPosition, PLACEMENT_BEFORE, PLACEMENT_AFTER)
PGUI_DEFINE_PROPERTY(PGUIListBox, selectionmode, m_eSelectionMode)
PGUI_DEFINE_STYLE_PROPERTY(PGUIListBox, scrollbarstyle, m_pScrollBarStyle, SetScrollBarStyle)
PGUI_DEFINE_STYLE_PROPERTY(PGUIListBox, listitemstyle, m_pListItemStyle, SetListItemStyle)
