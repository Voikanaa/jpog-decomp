#include "pguicore/PGUIGridLayout.h"

#include "pguicore/LayoutHelpers.h"
#include "pguicore/PGUIClassDefinition.h"
#include "toshi/gui/TGUIInterface.h"

#include <algorithm>
#include <limits>
#include <span>

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

// A row or a column.
struct Line
{
	std::int16_t m_iSize = 0;
	// Fixed if one of its widgets is, else free if one of them is.
	TGUIWidget::SizeMode m_eSizeMode = TGUIWidget::SIZE_PREFERRED;
};

// The rows and columns with the sizes their widgets need.
class Grid
{
public:
	// The original writes past its arrays when a program sets more rows or columns than files can.
	Grid(const TGUIWidget& widget, int rows, int columns)
	    : m_aRows(m_aRowData, static_cast<std::size_t>(std::clamp(rows, 0, PGUIGridLayout::MAX_ROWS))),
	      m_aColumns(m_aColumnData, static_cast<std::size_t>(std::clamp(columns, 0, PGUIGridLayout::MAX_COLUMNS)))
	{
		if (m_aRows.empty() || m_aColumns.empty())
			return;
		std::size_t row = 0;
		std::size_t column = 0;
		const TNodeList<TGUIWidget>& children = widget.GetChildren();
		for (const TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
		{
			if (!IsManaged(*child))
				continue;
			if (child->IsLayoutValid())
			{
				Add(m_aRows[row], child->GetHeight(), child->GetSizeModeVert());
				Add(m_aColumns[column], child->GetWidth(), child->GetSizeModeHoriz());
			}
			if (++column == m_aColumns.size())
			{
				column = 0;
				if (++row == m_aRows.size())
					break;
			}
		}
	}

	std::span<Line> m_aRows;
	std::span<Line> m_aColumns;

private:
	static void Add(Line& line, int size, TGUIWidget::SizeMode mode)
	{
		line.m_iSize = static_cast<std::int16_t>(std::max<int>(line.m_iSize, size));
		if (mode == TGUIWidget::SIZE_FIXED ||
		    (mode == TGUIWidget::SIZE_FREE && line.m_eSizeMode != TGUIWidget::SIZE_FIXED))
			line.m_eSizeMode = mode;
	}

	Line m_aRowData[PGUIGridLayout::MAX_ROWS];
	Line m_aColumnData[PGUIGridLayout::MAX_COLUMNS];
};

// Gives all lines the size of the largest one.
void MakeSameSize(std::span<Line> lines)
{
	std::int16_t size = 0;
	for (const Line& line : lines)
		size = std::max(size, line.m_iSize);
	for (Line& line : lines)
		line.m_iSize = size;
}

int GetTotalSize(std::span<const Line> lines)
{
	int size = 0;
	for (const Line& line : lines)
		size += line.m_iSize;
	return size;
}

// Lines of a free size share what is left, if `fill`. Without enough space all get smaller.
void Fit(std::span<Line> lines, int space, bool fill)
{
	const int size = GetTotalSize(lines);
	if (fill && size < space)
	{
		const auto isFree = [](const Line& line) { return line.m_eSizeMode == TGUIWidget::SIZE_FREE; };
		const int count = static_cast<int>(std::count_if(lines.begin(), lines.end(), isFree));
		for (Line& line : lines)
			if (isFree(line))
				line.m_iSize = static_cast<std::int16_t>(line.m_iSize + (space - size) / count);
	}
	else if (space < size)
	{
		const float scale = static_cast<float>(space) / static_cast<float>(size);
		int used = 0;
		for (Line& line : lines.first(lines.size() - 1))
		{
			line.m_iSize = static_cast<std::int16_t>(static_cast<float>(line.m_iSize) * scale);
			used += line.m_iSize;
		}
		lines.back().m_iSize = static_cast<std::int16_t>(space - used);
	}
}

} // namespace

PGUI_DEFINE_CLASS(PGUIGridLayout, PGUILayoutManager, TGUILayoutInfo, ms_layout_info)

void PGUIGridLayout::InitialiseStatic()
{
	using This = PGUIGridLayout;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, PGUILayoutManager::ms_oPropertySet);
	properties.Add("columns", &This::Set_columns_property, &This::Get_columns_property, PPropertyValue::TYPE_INT);
	properties.Add("rows", &This::Set_rows_property, &This::Get_rows_property, PPropertyValue::TYPE_INT);

	ms_layout_info = new TGUILayoutInfo(Name("PGUIGridLayout"), Name("Grid Layout"), ms_oPropertySet);
	TGUIInterface::AddLayoutClass(ms_layout_info);
}

PGUIGridLayout::PGUIGridLayout()
{
	m_pLayoutInfo = ms_layout_info;
}

PGUIGridLayout::PGUIGridLayout(const PGUIGridLayout& other)
    : PGUILayoutManager(other), m_iRows(other.m_iRows), m_iColumns(other.m_iColumns)
{
	m_pLayoutInfo = ms_layout_info;
}

PGUIGridLayout::~PGUIGridLayout()
{
}

bool PGUIGridLayout::Deserialise(const PProperties* properties)
{
	return PGUILayoutManager::Deserialise(properties);
}

bool PGUIGridLayout::Serialise(PProperties* properties)
{
	return PGUILayoutManager::Serialise(properties);
}

PGUIGridLayout* PGUIGridLayout::Clone() const
{
	return new PGUIGridLayout(*this);
}

void PGUIGridLayout::DoLayout(TGUIWidget* widget, int& width, int& height) const
{
	// The original leaves the size as it is if there are no children.
	if (widget->GetChildCount() == 0)
		return;
	Grid grid(*widget, m_iRows, m_iColumns);
	if (m_bSameWidth)
		MakeSameSize(grid.m_aColumns);
	if (m_bSameHeight)
		MakeSameSize(grid.m_aRows);
	const Interior interior(*widget);
	width = m_iPadX * (m_iColumns - 1) + interior.m_iLeft + interior.m_iRight + GetTotalSize(grid.m_aColumns);
	height = m_iPadY * (m_iRows - 1) + interior.m_iTop + interior.m_iBottom + GetTotalSize(grid.m_aRows);
}

void PGUIGridLayout::DoPack(TGUIWidget* widget) const
{
	if (widget->GetChildCount() == 0)
		return;
	Grid grid(*widget, m_iRows, m_iColumns);
	if (m_bSameWidth)
		MakeSameSize(grid.m_aColumns);
	if (m_bSameHeight)
		MakeSameSize(grid.m_aRows);
	if (GetTotalSize(grid.m_aColumns) <= 0 || GetTotalSize(grid.m_aRows) <= 0)
		return;
	const Interior interior(*widget);
	Fit(grid.m_aRows, interior.m_iHeight - (m_iRows - 1) * m_iPadY, m_bFillVertical);
	Fit(grid.m_aColumns, interior.m_iWidth - (m_iColumns - 1) * m_iPadX, m_bFillHorizontal);

	std::size_t row = 0;
	std::size_t column = 0;
	int x = interior.m_iLeft;
	int y = interior.m_iTop;
	const TNodeList<TGUIWidget>& children = widget->GetChildren();
	for (TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!IsManaged(*child))
		{
			child->Pack();
			continue;
		}
		const std::int16_t width = grid.m_aColumns[column].m_iSize;
		const std::int16_t height = grid.m_aRows[row].m_iSize;
		Place(*child, x, y, width, height);
		if (!child->IsLayoutValid())
			child->Layout(width, height);
		child->Pack();
		x += m_iPadX + width;
		if (++column == grid.m_aColumns.size())
		{
			column = 0;
			x = interior.m_iLeft;
			y += m_iPadY + height;
			if (++row == grid.m_aRows.size())
				break;
		}
	}
}

int PGUIGridLayout::GetNumCOls() const
{
	return m_iColumns;
}

int PGUIGridLayout::GetNumRows() const
{
	return m_iRows;
}

void PGUIGridLayout::SetNumCols(int columns)
{
	m_iColumns = static_cast<std::int16_t>(columns);
}

void PGUIGridLayout::SetNumRows(int rows)
{
	m_iRows = static_cast<std::int16_t>(rows);
}

PPropertyValue PGUIGridLayout::Get_columns_property() const
{
	return ToPropertyValue(m_iColumns);
}

void PGUIGridLayout::Set_columns_property(const PPropertyValue& value)
{
	SetNumCols(std::clamp(value.GetInteger(), 1, MAX_COLUMNS));
}

bool PGUIGridLayout::Val_columns_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() > 0;
}

PPropertyValue PGUIGridLayout::Get_rows_property() const
{
	return ToPropertyValue(m_iRows);
}

void PGUIGridLayout::Set_rows_property(const PPropertyValue& value)
{
	SetNumRows(std::clamp(value.GetInteger(), 1, MAX_ROWS));
}

bool PGUIGridLayout::Val_rows_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() > 0;
}
