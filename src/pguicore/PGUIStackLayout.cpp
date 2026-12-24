#include "pguicore/PGUIStackLayout.h"

#include "pguicore/LayoutHelpers.h"
#include "pguicore/PGUIClassDefinition.h"
#include "toshi/gui/TGUIInterface.h"

#include <algorithm>

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr const char* FLOW_NAMES[] = {"horizontal", "vertical"};

} // namespace

PGUI_DEFINE_CLASS(PGUIStackLayout, PGUILayoutManager, TGUILayoutInfo, ms_layout_info)

void PGUIStackLayout::InitialiseStatic()
{
	using This = PGUIStackLayout;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, PGUILayoutManager::ms_oPropertySet);
	properties.AddEnum("justifyhoriz", &This::Set_justifyhoriz_property, &This::Get_justifyhoriz_property,
	                   HORIZONTAL_ALIGNMENTS);
	properties.AddEnum("justifyvert", &This::Set_justifyvert_property, &This::Get_justifyvert_property,
	                   VERTICAL_ALIGNMENTS);
	properties.AddEnum("flow", &This::Set_flow_property, &This::Get_flow_property, FLOW_NAMES);

	ms_layout_info = new TGUILayoutInfo(Name("PGUIStackLayout"), Name("Stack Layout"), ms_oPropertySet);
	TGUIInterface::AddLayoutClass(ms_layout_info);
}

PGUIStackLayout::PGUIStackLayout()
{
	m_pLayoutInfo = ms_layout_info;
}

PGUIStackLayout::PGUIStackLayout(const PGUIStackLayout& other)
    : PGUILayoutManager(other), m_eFlow(other.m_eFlow), m_eJustifyHoriz(other.m_eJustifyHoriz),
      m_eJustifyVert(other.m_eJustifyVert)
{
	m_pLayoutInfo = ms_layout_info;
}

PGUIStackLayout::~PGUIStackLayout()
{
}

bool PGUIStackLayout::Deserialise(const PProperties* properties)
{
	return PGUILayoutManager::Deserialise(properties);
}

bool PGUIStackLayout::Serialise(PProperties* properties)
{
	return PGUILayoutManager::Serialise(properties);
}

PGUIStackLayout* PGUIStackLayout::Clone() const
{
	return new PGUIStackLayout(*this);
}

void PGUIStackLayout::DoLayout(TGUIWidget* widget, int& width, int& height) const
{
	width = 0;
	height = 0;
	if (widget->GetChildCount() == 0)
		return;
	int maxWidth = 0;
	int maxHeight = 0;
	int count = 0;
	const TNodeList<TGUIWidget>& children = widget->GetChildren();
	for (const TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!IsManaged(*child))
			continue;
		++count;
		const int childWidth = child->GetWidth();
		const int childHeight = child->GetHeight();
		if (childWidth < 0 || childHeight < 0)
			continue;
		maxWidth = std::max(maxWidth, childWidth);
		maxHeight = std::max(maxHeight, childHeight);
		width = m_eFlow == FLOW_HORIZONTAL ? width + childWidth : maxWidth;
		height = m_eFlow == FLOW_HORIZONTAL ? maxHeight : height + childHeight;
	}
	if (m_bSameWidth && m_eFlow == FLOW_HORIZONTAL)
		width = maxWidth * count;
	else if (m_bSameHeight && m_eFlow == FLOW_VERTICAL)
		height = maxHeight * count;

	const Interior interior(*widget);
	width += interior.m_iLeft + interior.m_iRight;
	height += interior.m_iTop + interior.m_iBottom;
	if (m_eFlow == FLOW_HORIZONTAL)
		width += (count - 1) * m_iPadX;
	else
		height += (count - 1) * m_iPadY;
}

void PGUIStackLayout::DoPack(TGUIWidget* widget) const
{
	if (widget->GetChildCount() == 0)
		return;
	const bool isHorizontal = m_eFlow == FLOW_HORIZONTAL;
	const bool sameSize = isHorizontal ? m_bSameWidth : m_eFlow == FLOW_VERTICAL && m_bSameHeight;
	const int right = widget->GetWidth();
	const int bottom = widget->GetHeight();
	const TNodeList<TGUIWidget>& children = widget->GetChildren();

	int maxWidth = 0;
	int maxHeight = 0;
	int extraWidth = 0; // for each child of a free size
	int extraHeight = 0;
	int restWidth = 0; // that no child gets
	int restHeight = 0;
	Interior interior(*widget);
	// Again after children whose sizes weren't valid yet have been laid out.
	for (int pass = 0; pass < 2; ++pass)
	{
		int fixedWidth = 0;
		int fixedHeight = 0;
		int freeWidth = 0;
		int freeHeight = 0;
		int freeCount = 0;
		int count = 0;
		int invalidCount = 0;
		CalculateLayoutSizes(widget, sameSize, maxWidth, maxHeight, fixedWidth, fixedHeight, freeWidth, freeHeight,
		                     freeCount, count, invalidCount);
		interior = Interior(*widget);
		interior.m_iWidth = std::max(interior.m_iWidth, 0);
		interior.m_iHeight = std::max(interior.m_iHeight, 0);
		if (isHorizontal)
			interior.m_iWidth -= m_iPadX * (widget->GetChildCount() - 1);
		else
			interior.m_iHeight -= m_iPadY * (widget->GetChildCount() - 1);
		restWidth = interior.m_iWidth - fixedWidth - freeWidth;
		restHeight = interior.m_iHeight - fixedHeight - freeHeight;

		// Children without a valid size share the space, else those of a free size.
		int invalidSize = 0;
		int& rest = isHorizontal ? restWidth : restHeight;
		int& extra = isHorizontal ? extraWidth : extraHeight;
		if (isHorizontal ? fixedWidth <= interior.m_iWidth : fixedHeight <= interior.m_iHeight)
		{
			if (invalidCount > 0 && rest > 0)
			{
				invalidSize = rest / invalidCount;
				rest = 0;
			}
			else if ((isHorizontal ? m_bFillHorizontal : m_bFillVertical) && rest != 0 && freeCount > 0)
			{
				extra = rest / freeCount;
				rest = 0;
			}
		}
		// The original divides the width for the height too. Without children to place it divides by zero.
		if (sameSize && count > 0)
			(isHorizontal ? maxWidth : maxHeight) = interior.m_iWidth / count;
		if (invalidCount == 0)
			break;

		for (TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
		{
			if (!IsManaged(*child) || child->IsLayoutValid())
				continue;
			if (isHorizontal && child->GetSizeModeHoriz() != TGUIWidget::SIZE_FIXED)
				child->Layout(static_cast<short>(invalidSize), static_cast<short>(interior.m_iHeight));
			if (m_eFlow == FLOW_VERTICAL && child->GetSizeModeVert() != TGUIWidget::SIZE_FIXED)
				child->Layout(static_cast<short>(interior.m_iWidth), static_cast<short>(invalidSize));
		}
		int width = 0;
		int height = 0;
		DoLayout(widget, width, height);
		if (widget->GetSizeModeHoriz() != TGUIWidget::SIZE_FIXED)
			widget->SetWidth(width);
		if (widget->GetSizeModeVert() != TGUIWidget::SIZE_FIXED)
			widget->SetHeight(height);
	}

	int x = 0;
	int y = 0;
	if (isHorizontal)
		x = Align(m_eJustifyHoriz, interior.m_iLeft, interior.m_iLeft + std::max(restWidth, 0), std::max(restWidth, 0),
		          0);
	else
		y = Align(m_eJustifyVert, interior.m_iTop, interior.m_iTop + std::max(restHeight, 0), std::max(restHeight, 0),
		          0);
	for (TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!IsManaged(*child))
		{
			child->Pack();
			continue;
		}
		int width = child->GetWidth();
		int height = child->GetHeight();
		if (child->GetSizeModeHoriz() == TGUIWidget::SIZE_FREE)
			width = m_bSameWidth ? maxWidth : isHorizontal ? width + extraWidth : interior.m_iWidth;
		if (child->GetSizeModeVert() == TGUIWidget::SIZE_FREE)
			height = m_bSameHeight ? maxHeight : isHorizontal ? interior.m_iHeight : height + extraHeight;
		if (isHorizontal)
			y = Align(m_eJustifyVert, interior.m_iTop, bottom - interior.m_iBottom, interior.m_iHeight, height);
		else
			x = Align(m_eJustifyHoriz, interior.m_iLeft, right - interior.m_iRight, interior.m_iWidth, width);
		Place(*child, x, y, width, height);
		child->Pack();
		if (isHorizontal)
			x += m_iPadX + width;
		else
			y += m_iPadY + height;
	}
}

void PGUIStackLayout::CalculateLayoutSizes(TGUIWidget* widget, bool sameSize, int& maxWidth, int& maxHeight,
                                           int& fixedWidth, int& fixedHeight, int& freeWidth, int& freeHeight,
                                           int& freeCount, int& count, int& invalidCount) const
{
	for (int* result :
	     {&maxWidth, &maxHeight, &fixedWidth, &fixedHeight, &freeWidth, &freeHeight, &freeCount, &count, &invalidCount})
		*result = 0;
	const TNodeList<TGUIWidget>& children = widget->GetChildren();
	for (const TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!IsManaged(*child))
			continue;
		++count;
		if (!child->IsLayoutValid())
			++invalidCount;
		const int width = child->GetWidth();
		const int height = child->GetHeight();
		maxWidth = std::max(maxWidth, width);
		maxHeight = std::max(maxHeight, height);
		if (sameSize)
			continue;
		const bool isFree = (m_eFlow == FLOW_HORIZONTAL ? child->GetSizeModeHoriz() : child->GetSizeModeVert()) ==
		                    TGUIWidget::SIZE_FREE;
		if (isFree)
			++freeCount;
		if (m_eFlow == FLOW_HORIZONTAL)
			(isFree ? freeWidth : fixedWidth) += width;
		else
			(isFree ? freeHeight : fixedHeight) += height;
	}
	if (sameSize && m_eFlow == FLOW_HORIZONTAL)
		fixedWidth = count * maxWidth;
	else if (sameSize)
		fixedHeight = count * maxHeight;
}

PGUIStackLayout::FlowDirection PGUIStackLayout::GetFlowDirection() const
{
	return m_eFlow;
}

TGUILayoutManager::Alignment PGUIStackLayout::GetJustifyHoriz() const
{
	return m_eJustifyHoriz;
}

TGUILayoutManager::Alignment PGUIStackLayout::GetJustifyVert() const
{
	return m_eJustifyVert;
}

void PGUIStackLayout::SetFlowDirection(FlowDirection direction)
{
	m_eFlow = direction;
}

void PGUIStackLayout::SetJustifyHoriz(Alignment alignment)
{
	m_eJustifyHoriz = alignment;
}

void PGUIStackLayout::SetJustifyVert(Alignment alignment)
{
	m_eJustifyVert = alignment;
}

PGUI_DEFINE_PROPERTY_IN_RANGE(PGUIStackLayout, justifyhoriz, m_eJustifyHoriz, 0, JUSTIFY_COUNT - 1)
PGUI_DEFINE_PROPERTY_IN_RANGE(PGUIStackLayout, justifyvert, m_eJustifyVert, 0, JUSTIFY_COUNT - 1)
PGUI_DEFINE_PROPERTY_IN_RANGE(PGUIStackLayout, flow, m_eFlow, 0, FLOW_COUNT - 1)
