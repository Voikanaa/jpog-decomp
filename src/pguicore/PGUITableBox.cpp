#include "pguicore/PGUITableBox.h"

#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/ValueArrays.h"
#include "pguicore/WidgetHelpers.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIInputContext.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/input/TInputDevice.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr const char* CLASS_NAME = "PGUITableBox";
constexpr const char* SELECTION_MODE_NAMES[] = {"None", "Enabled", "Disabled", "Any"};

enum Part : int
{
	PART_BACKGROUND,
	PART_BUCKET, // where the rows are
	PART_SCROLL_BACK,
	PART_SCROLL_FORWARD,
};

} // namespace

PGUI_DEFINE_CLASS(PGUITableBox, PGUIPanel, TGUIWidgetInfo, ms_widget_info)
PGUI_DEFINE_WIDGET_FILE_FUNCTIONS(PGUITableBox, PGUIPanel)

void PGUITableBox::InitialiseStatic()
{
	using This = PGUITableBox;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, PGUIPanel::ms_oPropertySet);
	properties.Add("columns", &This::Set_columns_property, &This::Get_columns_property, PPropertyValue::TYPE_INT);
	properties.AddEnum("selectionmode", &This::Set_selectionmode_property, &This::Get_selectionmode_property,
	                   SELECTION_MODE_NAMES);
	ms_widget_info = RegisterWidgetClass(
	    CLASS_NAME, "Table Box", ms_oPropertySetOrdered, PGUIPanel::ms_widget_info, true, 0,
	    {"background", "bucket", "scrollback", "scrollforward"},
	    {{"scrollableback", STATE_SCROLLABLE_BACKWARD}, {"scrollableforward", STATE_SCROLLABLE_FORWARD}});
}

PGUITableBox::PGUITableBox() : m_oRowChangeEmitter(this), m_oRowSelectEmitter(this)
{
	m_pWidgetInfo = ms_widget_info;
}

PGUITableBox::PGUITableBox(const PGUITableBox& other)
    : PGUIPanel(other), m_oRowChangeEmitter(this), m_oRowSelectEmitter(this), m_iColumnCount(other.m_iColumnCount),
      m_eOrientation(other.m_eOrientation), m_bHoverSelect(other.m_bHoverSelect),
      m_eSelectionMode(other.m_eSelectionMode)
{
	for (PGUIRowData* row = other.m_oRows.Begin(); row != other.m_oRows.End(); row = row->Next())
		m_oRows.InsertTail(row->Clone());
	if (m_oRows.Count() > 0)
		m_pFirstRow = m_pSelectedRow = m_oRows.Begin();
	if (other.m_apStamps == nullptr)
		return;
	m_apStamps = new TGUIWidget*[static_cast<std::size_t>(m_iColumnCount)];
	m_aiWidths = new int[static_cast<std::size_t>(m_iColumnCount)]; // the original leaves them undefined until Pack
	std::copy_n(other.m_aiWidths, m_iColumnCount, m_aiWidths);
	for (int i = 0; i < m_iColumnCount; ++i)
		m_apStamps[i] = other.m_apStamps[i]->Clone();
}

PGUITableBox::~PGUITableBox()
{
	while (m_oRows.Count() > 0)
		m_oRows.Remove(m_oRows.Begin());
	// The original loses these if there was no Flush.
	if (m_apStamps != nullptr)
		std::for_each(m_apStamps, m_apStamps + m_iColumnCount, [](TGUIWidget* stamp) { delete stamp; });
	delete[] m_apStamps;
	delete[] m_aiWidths;
}

PGUITableBox* PGUITableBox::Clone() const
{
	return new PGUITableBox(*this);
}

bool PGUITableBox::AcceptsFocus() const
{
	return true;
}

void PGUITableBox::Initialise()
{
	// The original goes past the children if there are fewer than columns.
	if (m_apStamps != nullptr || GetChildCount() < m_iColumnCount)
		return;
	m_apStamps = new TGUIWidget*[static_cast<std::size_t>(m_iColumnCount)]();
	m_aiWidths = new int[static_cast<std::size_t>(m_iColumnCount)]();
	RemoveStampWidgets();
}

void PGUITableBox::Flush()
{
	if (m_apStamps != nullptr)
	{
		for (int i = 0; i < m_iColumnCount; ++i)
		{
			TGUIWidget* stamp = m_apStamps[i];
			if (const TGUIStyle* style = stamp->GetStyle())
				for (int parameter = 0; parameter < style->GetParameterCount(); ++parameter)
					stamp->SetParameter(parameter, PPropertyValue());
			stamp->InvalidateComponentCache(false);
		}
		InsertStampWidgets();
		delete[] m_apStamps;
		delete[] m_aiWidths;
		m_apStamps = nullptr;
		m_aiWidths = nullptr;
	}
	m_oRowBoxes = TArray<TGUIRectangle>(10, 0);
	m_iVisibleCount = 0; // the original keeps it, and then uses the boxes that are gone
}

void PGUITableBox::InsertStampWidgets()
{
	for (int i = 0; m_apStamps != nullptr && i < m_iColumnCount; ++i)
		AddWidget(m_apStamps[i], false);
}

void PGUITableBox::RemoveStampWidgets()
{
	if (m_apStamps == nullptr)
		return;
	TGUIWidget* child = m_oChildren.Begin();
	// The original also takes them from the children if there are too few for that.
	if (GetChildCount() >= 2 * m_iColumnCount)
	{
		for (int i = 0; i < m_iColumnCount; ++i, child = child->Next())
			m_aiWidths[i] = child->GetWidth();
		for (int i = 0; i < m_iColumnCount; ++i)
		{
			TGUIWidget* next = child->Next();
			RemoveWidget(child);
			m_apStamps[i] = child;
			child = next;
		}
	}
	else
		for (int i = 0; i < m_iColumnCount; ++i, child = child->Next())
		{
			m_apStamps[i] = child->Clone();
			child->SetFixedHeight(1);
			child->SetVisible(false);
		}
}

void PGUITableBox::UpdateWidgetWidths()
{
	if (m_aiWidths == nullptr)
		return;
	TGUIWidget* child = m_oChildren.Begin();
	for (int i = 0; i < m_iColumnCount && child != m_oChildren.End(); ++i, child = child->Next())
		m_aiWidths[i] = child->GetWidth();
}

int PGUITableBox::UpdateWidgets(PGUIRowData* row)
{
	if (m_apStamps == nullptr)
		return 0; // the original crashes
	int height = 0;
	const int columnCount = std::min(m_iColumnCount, row->GetColumnCount()); // the original reads past the row's
	for (int i = 0; i < columnCount; ++i)
	{
		TGUIWidget* stamp = m_apStamps[i];
		if (const TGUIStyle* style = stamp->GetStyle())
		{
			const PPropertyValue* values = row->GetParameterValues(i);
			const int count = std::min(style->GetParameterCount(), GetValueCount(values)); // likewise
			for (int parameter = 0; parameter < count; ++parameter)
				stamp->SetParameter(parameter, values[parameter]);
		}
		stamp->SetState(~static_cast<unsigned int>(STATE_FOCUSED | STATE_VISIBLE), row->GetState(i));
		stamp->SetFixedWidth(m_aiWidths[i]);
		stamp->SetVisible(true);
		stamp->Layout(-1, -1);
		stamp->Pack();
		height = std::max(height, stamp->GetHeight());
	}
	return height;
}

void PGUITableBox::Pack()
{
	if (m_pStyle != nullptr)
	{
		int backWidth = 0;
		int backHeight = 0;
		int forwardWidth = 0;
		int forwardHeight = 0;
		m_pStyle->GetComponentPreferredSize(PART_SCROLL_BACK, m_aParameters.get(), backWidth, backHeight);
		m_pStyle->GetComponentPreferredSize(PART_SCROLL_FORWARD, m_aParameters.get(), forwardWidth, forwardHeight);
		SetComponentBBox(PART_BACKGROUND, 0, 0, m_iWidth, m_iHeight);
		if (m_eOrientation == ORIENTATION_HORIZONTAL)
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
	}
	PGUIPanel::Pack();
	UpdateWidgetWidths();
	RefreshItemList();
	m_bValidated = true;
}

void PGUITableBox::Layout(short width, short height)
{
	PGUIPanel::Layout(width, height);
	if (IsFixedSize(*this))
		return;
	// As in the original, it grows each time if the size isn't fixed.
	ContentSize size(m_iWidth, m_iHeight);
	if (m_pStyle != nullptr)
		for (const Part part : {PART_SCROLL_BACK, PART_SCROLL_FORWARD})
		{
			int partWidth = 0;
			int partHeight = 0;
			if (!m_pStyle->GetComponentPreferredSize(part, m_aParameters.get(), partWidth, partHeight))
				continue;
			if (m_eOrientation == ORIENTATION_HORIZONTAL)
			{
				size.m_iWidth += partWidth;
				size.m_iHeight = std::max(size.m_iHeight, partHeight);
			}
			else
			{
				size.m_iWidth = std::max(size.m_iWidth, partWidth);
				size.m_iHeight += partHeight;
			}
		}
	size.Apply(*this);
}

bool PGUITableBox::OnPaint(TGUIDisplayContext* context)
{
	const bool isDone = PGUIPanel::OnPaint(context);
	if (m_apStamps == nullptr || m_oRows.Count() == 0 || m_pFirstRow == nullptr || GetChildCount() == 0)
		return isDone;
	const int left = m_pStyle != nullptr ? m_pStyle->GetMarginLeft() : 0;
	const TGUIWidget* header = m_oChildren.Begin();
	int y = header->GetHeight() + header->GetYPos();
	PGUIRowData* row = m_pFirstRow;
	for (int i = 0; i < m_iVisibleCount && row != m_oRows.End(); ++i, row = row->Next())
	{
		const int height = UpdateWidgets(row);
		int x = left;
		for (int column = 0; column < std::min(m_iColumnCount, row->GetColumnCount()); ++column)
		{
			TGUIWidget* stamp = m_apStamps[column];
			unsigned int state = row->GetState(column);
			if (row == m_pSelectedRow)
				state |= STATE_SELECTED | (IsFocused() ? STATE_FOCUSED : 0u);
			if (!IsEnabled())
				state &= ~static_cast<unsigned int>(STATE_ENABLED);
			stamp->SetPosition(x, y);
			stamp->SetState(STATE_ENABLED | STATE_FOCUSED | STATE_VISIBLE | STATE_SELECTED, state);
			context->PushClip(stamp->GetXPos(), stamp->GetYPos(), stamp->GetWidth(), stamp->GetHeight());
			stamp->OnPaint(context);
			context->PopClip();
			x += stamp->GetWidth();
		}
		y += height;
	}
	return isDone;
}

void PGUITableBox::RefreshItemList()
{
	m_iVisibleCount = 0;
	m_pLastRow = nullptr;
	if (m_oRows.Count() == 0 || m_pFirstRow == nullptr || m_pStyle == nullptr || GetChildCount() == 0)
	{
		SetScrollableBackward(false);
		SetScrollableForward(false);
		return;
	}
	TGUIRectangle box;
	GetComponentInteriorBBox(PART_BUCKET, box.iX, box.iY, box.iWidth, box.iHeight);
	const int bottom = box.iHeight; // without the top of the box, as in the original
	const TGUIWidget* header = m_oChildren.Begin();
	box.iY = header->GetYPos() + header->GetHeight();
	PGUIRowData* row = m_pFirstRow;
	for (; row != m_oRows.End(); row = row->Next())
	{
		box.iHeight = UpdateWidgets(row);
		if (box.iY + box.iHeight > bottom)
			break;
		if (m_iVisibleCount < m_oRowBoxes.GetNumElements())
			m_oRowBoxes[m_iVisibleCount] = box;
		else
			m_oRowBoxes.Push(box);
		++m_iVisibleCount;
		m_pLastRow = row;
		box.iY += box.iHeight;
	}
	SetScrollableBackward(m_pFirstRow != m_oRows.Begin());
	SetScrollableForward(row != m_oRows.End());
}

bool PGUITableBox::OnButtonPress(TInputInterface::InputEvent* event, int action)
{
	if (PGUIPanel::OnButtonPress(event, action) || DoButtonEvent(event, action))
		return true;
	if ((action & ACTION_SELECT) == 0)
		return false;
	if (m_pSelectedRow == nullptr)
	{
		PlayWidgetSound(*this, CLASS_NAME, "select_fail");
		return true;
	}
	const bool isEnabled = (m_pSelectedRow->GetState() & STATE_ENABLED) != 0;
	if ((m_eSelectionMode & (isEnabled ? SELECTION_ENABLED : SELECTION_DISABLED)) != 0)
	{
		PlayWidgetSound(*this, CLASS_NAME, "select");
		PGUIRowSelectEvent chosen{m_pSelectedRow, -1, 2};
		m_oRowSelectEmitter.Throw(&chosen);
	}
	return true;
}

bool PGUITableBox::OnButtonRepeat(TInputInterface::InputEvent* event, int action)
{
	return PGUIPanel::OnButtonRepeat(event, action) || DoButtonEvent(event, action);
}

bool PGUITableBox::OnPointerMove(int x, int y)
{
	if (m_bHoverSelect)
		SelectItemAtPoint(x, y);
	return false;
}

void PGUITableBox::NotifyFocusLost(TGUIWidget* to, TGUIWidget* from)
{
	PGUIPanel::NotifyFocusLost(to, from);
}

void PGUITableBox::NotifyFocusGained(TGUIWidget* to, TGUIWidget* from)
{
	PGUIPanel::NotifyFocusGained(to, from);
}

bool PGUITableBox::DoButtonEvent(TInputInterface::InputEvent* event, int action)
{
	const bool isVertical = m_eOrientation == ORIENTATION_VERTICAL;
	if ((action & (isVertical ? ACTION_UP : ACTION_LEFT)) != 0)
		return Navigate(event, -1);
	if ((action & (isVertical ? ACTION_DOWN : ACTION_RIGHT)) != 0)
		return Navigate(event, 1);
	if (event->GetDoodad() == DOODAD_WHEEL_UP)
		return Navigate(event, -1);
	if (event->GetDoodad() == DOODAD_WHEEL_DOWN)
		return Navigate(event, 1);
	if ((action & ACTION_POINTER) == 0)
		return false;
	int x = 0;
	int y = 0;
	TransformDeviceToWidget(GetScreen()->GetPointerPositionX(), GetScreen()->GetPointerPositionY(), x, y);
	PGUIRowSelectEvent chosen{nullptr, 0, 0};
	if (Contains(m_aComponentCaches[PART_SCROLL_BACK].GetBBox(), x, y))
		Navigate(event, -1);
	else if (Contains(m_aComponentCaches[PART_SCROLL_FORWARD].GetBBox(), x, y))
		Navigate(event, 1);
	else if (Contains(m_aComponentCaches[PART_BUCKET].GetBBox(), x, y) &&
	         FindItemAtPoint(x, y, chosen.m_pRow, chosen.m_iColumn))
	{
		SelectItemImpl(chosen.m_pRow);
		RefreshItemList();
		PlayWidgetSound(*this, CLASS_NAME, "select");
		m_oRowSelectEmitter.Throw(&chosen);
	}
	return true;
}

bool PGUITableBox::Navigate(TInputInterface::InputEvent* event, int step)
{
	if (step != 1 && step != -1)
		return true;
	const bool isForward = step == 1;
	const auto getNext = [&](const PGUIRowData* row)
	{
		return row == nullptr ? nullptr : isForward ? GetNext(m_oRows, row) : GetPrevious(m_oRows, row);
	};

	if (PGUIRowData* row = getNext(m_pSelectedRow))
	{
		PlayWidgetSound(*this, CLASS_NAME, isForward ? "increment" : "decrement");
		// Keeps a row visible on its other side, if there is one.
		if (row == (isForward ? m_pLastRow : m_pFirstRow) && getNext(row) != nullptr)
			SetFirstItem(isForward ? m_pFirstRow->Next() : getNext(row));
		SelectItemImpl(row);
	}
	else if (getNext(isForward ? m_pLastRow : m_pFirstRow) != nullptr)
	{
		// Nothing to select, but there is more to see.
		PlayWidgetSound(*this, CLASS_NAME, "decrement"); // in both directions
		SetFirstItem(getNext(m_pFirstRow));
	}
	else
	{
		PlayWidgetSound(*this, CLASS_NAME, isForward ? "increment_fail" : "decrement_fail");
		return true;
	}
	RefreshItemList();
	event->GetSource()->StartRepeat(event->GetDoodad(), NAVIGATION_REPEAT_DELAY, NAVIGATION_REPEAT_INTERVAL);
	return true;
}

void PGUITableBox::AddItem(PGUIRowData* row)
{
	AddItemImpl(row);
}

void PGUITableBox::AddItemImpl(PGUIRowData* row)
{
	m_oRows.InsertTail(row);
	if (m_pFirstRow == nullptr)
		m_pFirstRow = row;
	if (m_pSelectedRow == nullptr)
		SelectItemImpl(row);
}

void PGUITableBox::RemoveItem(PGUIRowData* row)
{
	RemoveItemImpl(row);
	RefreshItemList();
}

void PGUITableBox::RemoveItemImpl(PGUIRowData* row)
{
	PGUIRowData* next = GetNext(m_oRows, row);
	PGUIRowData* previous = GetPrevious(m_oRows, row);
	PGUIRowData* neighbour = next != nullptr ? next : previous;
	if (m_pSelectedRow == row)
		SelectItemImpl(neighbour);
	const bool isFirst = m_pFirstRow == row;
	if (isFirst)
		m_pFirstRow = neighbour;
	m_oRows.Remove(row);
	// At the end, one more comes into sight so that the table stays filled. The original does this before it removes
	// the row, and crashes if that is the one.
	if (!isFirst && !IsScrollableForward() && IsScrollableBackward() && GetPrevious(m_oRows, m_pFirstRow) != nullptr)
		m_pFirstRow = GetPrevious(m_oRows, m_pFirstRow);
	delete row;
}

void PGUITableBox::RemoveAllItems()
{
	RemoveAllItemsImpl();
	RefreshItemList();
}

void PGUITableBox::RemoveAllItemsImpl()
{
	m_pFirstRow = nullptr;
	m_pLastRow = nullptr;
	m_pSelectedRow = nullptr;
	m_oRows.DeleteAll();
}

TNodeList<PGUIRowData>* PGUITableBox::GetItemData()
{
	return &m_oRows;
}

PGUIRowData* PGUITableBox::GetSelectedItem()
{
	return m_pSelectedRow;
}

void PGUITableBox::SelectItem(PGUIRowData* row)
{
	SelectItemImpl(row);
	RefreshItemList();
}

void PGUITableBox::SelectItemAtPoint(int x, int y)
{
	PGUIRowData* row = m_pFirstRow;
	PGUIRowData* found = nullptr;
	for (int i = 0; i < m_iVisibleCount && found == nullptr; ++i, row = row->Next())
		if (Contains(m_oRowBoxes[i], x, y))
			found = row;
	SelectItemImpl(found);
	RefreshItemList();
}

bool PGUITableBox::FindItemAtPoint(int x, int y, PGUIRowData*& row, int& column)
{
	PGUIRowData* current = m_pFirstRow;
	for (int i = 0; i < m_iVisibleCount; ++i, current = current->Next())
	{
		if (!Contains(m_oRowBoxes[i], x, y))
			continue;
		int left = 0;
		int top = 0;
		int width = 0;
		int height = 0;
		GetComponentInteriorBBox(PART_BUCKET, left, top, width, height);
		int offset = x - left;
		for (int j = 0; m_aiWidths != nullptr && j < m_iColumnCount; ++j)
		{
			offset -= m_aiWidths[j];
			if (offset < 0)
			{
				row = current;
				column = j;
				return true;
			}
		}
		return false;
	}
	return false;
}

void PGUITableBox::SelectItemImpl(PGUIRowData* row)
{
	if (m_pSelectedRow == row)
		return;
	if (row == m_oRows.End())
		row = nullptr;
	if (m_pSelectedRow != nullptr)
		m_pSelectedRow->RemoveState(STATE_SELECTED);
	m_pSelectedRow = row;
	if (row != nullptr)
	{
		row->AddState(STATE_SELECTED);
		EnsureVisibleImpl(row);
	}
	for (TGUIWidgetAction* action = m_oActions.Head(); action != nullptr; action = m_oActions.Next(action))
		action->SetEnabled(row != nullptr);
	PGUIRowChangeEvent event{m_pSelectedRow};
	m_oRowChangeEmitter.Throw(&event);
	if (TGUIScreen* screen = GetScreen())
		screen->GetInputContext()->UpdateStatusDisplay();
}

void PGUITableBox::EnsureVisible(PGUIRowData* row)
{
	EnsureVisibleImpl(row);
	RefreshItemList();
}

void PGUITableBox::EnsureVisibleImpl(PGUIRowData* row)
{
	if (row != nullptr && !IsItemVisible(row)) // the original never returns for null
		m_pFirstRow = FindFirstVisible(m_oRows, row, m_pFirstRow, m_iVisibleCount);
}

bool PGUITableBox::IsItemVisible(PGUIRowData* row)
{
	PGUIRowData* current = m_pFirstRow;
	for (int i = 0; i < m_iVisibleCount && current != nullptr; ++i, current = GetNext(m_oRows, current))
		if (current == row)
			return true;
	return false;
}

void PGUITableBox::SetFirstItem(PGUIRowData* row)
{
	m_pFirstRow = row;
}

int PGUITableBox::GetColumnCount() const
{
	return m_iColumnCount;
}

void PGUITableBox::SetSelectionMode(SelectionMode mode)
{
	m_eSelectionMode = mode;
}

PGUITableBox::SelectionMode PGUITableBox::GetSelectionMode() const
{
	return m_eSelectionMode;
}

void PGUITableBox::SetHoverSelectMode(bool hoverSelect)
{
	m_bHoverSelect = hoverSelect;
}

bool PGUITableBox::GetHoverSelectMode() const
{
	return m_bHoverSelect;
}

void PGUITableBox::SetScrollableBackward(bool scrollable)
{
	SetState(STATE_SCROLLABLE_BACKWARD, scrollable);
}

void PGUITableBox::SetScrollableForward(bool scrollable)
{
	SetState(STATE_SCROLLABLE_FORWARD, scrollable);
}

bool PGUITableBox::IsScrollableBackward() const
{
	return IsState(STATE_SCROLLABLE_BACKWARD);
}

bool PGUITableBox::IsScrollableForward() const
{
	return IsState(STATE_SCROLLABLE_FORWARD);
}

PGUI_DEFINE_PROPERTY(PGUITableBox, columns, m_iColumnCount)
PGUI_DEFINE_PROPERTY(PGUITableBox, selectionmode, m_eSelectionMode)
