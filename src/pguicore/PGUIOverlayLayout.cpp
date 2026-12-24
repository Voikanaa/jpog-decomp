#include "pguicore/PGUIOverlayLayout.h"

#include "pguicore/LayoutHelpers.h"
#include "pguicore/PGUIClassDefinition.h"
#include "toshi/gui/TGUIInterface.h"

#include <algorithm>

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

// The size of a child of a free size.
int GetFreeSize(int size, int maxSize, int space, bool same, bool fill)
{
	if (same)
		return maxSize;
	return fill ? space : std::min(size, space);
}

} // namespace

PGUI_DEFINE_CLASS(PGUIOverlayLayout, TGUILayoutManager, TGUILayoutInfo, ms_layout_info)

void PGUIOverlayLayout::InitialiseStatic()
{
	using This = PGUIOverlayLayout;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, nullptr);
	properties.Add("samewidth", &This::Set_samewidth_property, &This::Get_samewidth_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("sameheight", &This::Set_sameheight_property, &This::Get_sameheight_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("fillhorizontal", &This::Set_fillhorizontal_property, &This::Get_fillhorizontal_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("fillvertical", &This::Set_fillvertical_property, &This::Get_fillvertical_property,
	               PPropertyValue::TYPE_BOOL);
	properties.AddEnum("justifyhoriz", &This::Set_justifyhoriz_property, &This::Get_justifyhoriz_property,
	                   HORIZONTAL_ALIGNMENTS);
	properties.AddEnum("justifyvert", &This::Set_justifyvert_property, &This::Get_justifyvert_property,
	                   VERTICAL_ALIGNMENTS);

	ms_layout_info = new TGUILayoutInfo(Name("PGUIOverlayLayout"), Name("Overlay Layout"), ms_oPropertySet);
	TGUIInterface::AddLayoutClass(ms_layout_info);
}

PGUIOverlayLayout::PGUIOverlayLayout()
{
	m_pLayoutInfo = ms_layout_info;
}

PGUIOverlayLayout::PGUIOverlayLayout(const PGUIOverlayLayout& other)
    : TGUILayoutManager(other), m_bSameWidth(other.m_bSameWidth), m_bSameHeight(other.m_bSameHeight),
      m_bFillHorizontal(other.m_bFillHorizontal), m_bFillVertical(other.m_bFillVertical),
      m_eJustifyHoriz(other.m_eJustifyHoriz), m_eJustifyVert(other.m_eJustifyVert)
{
	m_pLayoutInfo = ms_layout_info;
}

PGUIOverlayLayout::~PGUIOverlayLayout()
{
}

bool PGUIOverlayLayout::Deserialise(const PProperties* properties)
{
	return TGUILayoutManager::Deserialise(properties);
}

bool PGUIOverlayLayout::Serialise(PProperties* properties)
{
	return TGUILayoutManager::Serialise(properties);
}

PGUIOverlayLayout* PGUIOverlayLayout::Clone() const
{
	return new PGUIOverlayLayout(*this);
}

void PGUIOverlayLayout::DoLayout(TGUIWidget* widget, int& width, int& height) const
{
	width = 0;
	height = 0;
	if (widget->GetChildCount() == 0)
		return;
	const TNodeList<TGUIWidget>& children = widget->GetChildren();
	for (const TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!IsManaged(*child) || child->GetWidth() < 0 || child->GetHeight() < 0)
			continue;
		width = std::max(width, child->GetWidth());
		height = std::max(height, child->GetHeight());
	}
	const Interior interior(*widget);
	width += interior.m_iLeft + interior.m_iRight;
	height += interior.m_iTop + interior.m_iBottom;
}

void PGUIOverlayLayout::DoPack(TGUIWidget* widget) const
{
	if (widget->GetChildCount() == 0)
		return;
	const Interior interior(*widget);
	const int right = widget->GetWidth() - interior.m_iRight;
	const int bottom = widget->GetHeight() - interior.m_iBottom;
	const TNodeList<TGUIWidget>& children = widget->GetChildren();
	int maxWidth = 0;
	int maxHeight = 0;
	for (TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!IsManaged(*child))
		{
			child->Pack(); // and again below, as in the original
			continue;
		}
		maxWidth = std::max(maxWidth, child->GetWidth());
		maxHeight = std::max(maxHeight, child->GetHeight());
	}
	for (TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (IsManaged(*child))
		{
			int width = child->GetWidth();
			int height = child->GetHeight();
			if (child->GetSizeModeHoriz() == TGUIWidget::SIZE_FREE)
				width = GetFreeSize(width, maxWidth, interior.m_iWidth, m_bSameWidth, m_bFillHorizontal);
			if (child->GetSizeModeVert() == TGUIWidget::SIZE_FREE)
				height = GetFreeSize(height, maxHeight, interior.m_iHeight, m_bSameHeight, m_bFillVertical);
			Place(*child, Align(m_eJustifyHoriz, interior.m_iLeft, right, interior.m_iWidth, width),
			      Align(m_eJustifyVert, interior.m_iTop, bottom, interior.m_iHeight, height), width, height);
		}
		child->Pack();
	}
}

TGUILayoutManager::Alignment PGUIOverlayLayout::GetJustifyHoriz() const
{
	return m_eJustifyHoriz;
}

TGUILayoutManager::Alignment PGUIOverlayLayout::GetJustifyVert() const
{
	return m_eJustifyVert;
}

void PGUIOverlayLayout::SetJustifyHoriz(Alignment alignment)
{
	m_eJustifyHoriz = alignment;
}

void PGUIOverlayLayout::SetJustifyVert(Alignment alignment)
{
	m_eJustifyVert = alignment;
}

bool PGUIOverlayLayout::GetForceSameWidth() const
{
	return m_bSameWidth;
}

bool PGUIOverlayLayout::GetForceSameHeight() const
{
	return m_bSameHeight;
}

void PGUIOverlayLayout::SetForceSameWidth(bool same)
{
	m_bSameWidth = same;
}

void PGUIOverlayLayout::SetForceSameHeight(bool same)
{
	m_bSameHeight = same;
}

PGUI_DEFINE_PROPERTY(PGUIOverlayLayout, samewidth, m_bSameWidth)
PGUI_DEFINE_PROPERTY(PGUIOverlayLayout, sameheight, m_bSameHeight)
PGUI_DEFINE_PROPERTY(PGUIOverlayLayout, fillhorizontal, m_bFillHorizontal)
PGUI_DEFINE_PROPERTY(PGUIOverlayLayout, fillvertical, m_bFillVertical)
PGUI_DEFINE_PROPERTY_IN_RANGE(PGUIOverlayLayout, justifyhoriz, m_eJustifyHoriz, 0, JUSTIFY_COUNT - 1)
PGUI_DEFINE_PROPERTY_IN_RANGE(PGUIOverlayLayout, justifyvert, m_eJustifyVert, 0, JUSTIFY_COUNT - 1)
