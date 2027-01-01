#include "pguicore/PGUIDiscLayout.h"

#include "pguicore/LayoutHelpers.h"
#include "pguicore/PGUIClassDefinition.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>
#include <cmath>

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr const char* FLOW_NAMES[] = {"clockwise", "anticlockwise"};
constexpr const char* SLOT_ALLOCATION_NAMES[] = {"sequential", "distributed"};

// Rounded once, like the original's FPU.
float Cos(float angle, float radius)
{
	return static_cast<float>(std::cos(static_cast<double>(angle)) * static_cast<double>(radius));
}

float Sin(float angle, float radius)
{
	return static_cast<float>(std::sin(static_cast<double>(angle)) * static_cast<double>(radius));
}

// The smallest and the largest coordinate.
class Range
{
public:
	void Add(float center, int size)
	{
		const float half = static_cast<float>(size) * 0.5f;
		m_fMin = std::min(m_fMin, center - half);
		m_fMax = std::max(m_fMax, center + half);
	}
	// The original gives nonsense if nothing was added.
	bool IsEmpty() const { return m_fMin > m_fMax; }
	int GetStart() const { return IsEmpty() ? 0 : static_cast<int>(m_fMin); }
	int GetSize() const { return IsEmpty() ? 0 : static_cast<int>(m_fMax - m_fMin); }

private:
	float m_fMin = TMath::MAXFLOAT;
	float m_fMax = -TMath::MAXFLOAT;
};

} // namespace

PGUI_DEFINE_CLASS(PGUIDiscLayout, TGUILayoutManager, TGUILayoutInfo, ms_layout_info)

void PGUIDiscLayout::InitialiseStatic()
{
	using This = PGUIDiscLayout;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, nullptr);
	properties.Add("samewidth", &This::Set_samewidth_property, &This::Get_samewidth_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("sameheight", &This::Set_sameheight_property, &This::Get_sameheight_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("fullwidth", &This::Set_fullwidth_property, &This::Get_fullwidth_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("fullheight", &This::Set_fullheight_property, &This::Get_fullheight_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("radiusx", &This::Set_radiusx_property, &This::Get_radiusx_property, PPropertyValue::TYPE_FLOAT);
	properties.Add("radiusy", &This::Set_radiusy_property, &This::Get_radiusy_property, PPropertyValue::TYPE_FLOAT);
	properties.Add("offsetangle", &This::Set_offsetangle_property, &This::Get_offsetangle_property,
	               PPropertyValue::TYPE_FLOAT);
	properties.Add("slotcount", &This::Set_slotcount_property, &This::Get_slotcount_property, PPropertyValue::TYPE_INT);
	properties.AddEnum("flowdirection", &This::Set_flowdirection_property, &This::Get_flowdirection_property,
	                   FLOW_NAMES);
	properties.AddEnum("slotallocation", &This::Set_slotallocation_property, &This::Get_slotallocation_property,
	                   SLOT_ALLOCATION_NAMES);

	ms_layout_info = new TGUILayoutInfo(Name("PGUIDiscLayout"), Name("Disc Layout"), ms_oPropertySet);
	TGUIInterface::AddLayoutClass(ms_layout_info);
}

PGUIDiscLayout::PGUIDiscLayout()
{
	m_pLayoutInfo = ms_layout_info;
}

PGUIDiscLayout::PGUIDiscLayout(const PGUIDiscLayout& other)
    : TGUILayoutManager(other), m_bSameWidth(other.m_bSameWidth), m_bSameHeight(other.m_bSameHeight),
      m_bFullWidth(other.m_bFullWidth), m_bFullHeight(other.m_bFullHeight), m_fRadiusX(other.m_fRadiusX),
      m_fRadiusY(other.m_fRadiusY), m_fOffsetAngle(other.m_fOffsetAngle), m_iSlotCount(other.m_iSlotCount),
      m_eFlow(other.m_eFlow), m_eSlotAllocation(other.m_eSlotAllocation)
{
	m_pLayoutInfo = ms_layout_info;
}

PGUIDiscLayout::~PGUIDiscLayout()
{
}

bool PGUIDiscLayout::Deserialise(const PProperties* properties)
{
	return TGUILayoutManager::Deserialise(properties);
}

bool PGUIDiscLayout::Serialise(PProperties* properties)
{
	return TGUILayoutManager::Serialise(properties);
}

PGUIDiscLayout* PGUIDiscLayout::Clone() const
{
	return new PGUIDiscLayout(*this);
}

void PGUIDiscLayout::DoLayout(TGUIWidget* widget, int& width, int& height) const
{
	width = 0;
	height = 0;
	if (widget->GetChildCount() == 0)
		return;
	TGUIRectangle box;
	int maxWidth = 0;
	int maxHeight = 0;
	int count = 0;
	CalculateLayoutSizes(widget, box, maxWidth, maxHeight, count);
	width = box.iWidth;
	height = box.iHeight;
}

void PGUIDiscLayout::DoPack(TGUIWidget* widget) const
{
	if (widget->GetChildCount() == 0)
		return;
	const Interior interior(*widget);
	TGUIRectangle box;
	int maxWidth = 0;
	int maxHeight = 0;
	int count = 0;
	CalculateLayoutSizes(widget, box, maxWidth, maxHeight, count);
	// Quirk `disc-half`: the original counts the widgets again without starting at 0. So without a number of slots,
	// widgets are only on one half of the ellipse.
	const int slots = m_iSlotCount > 0 ? m_iSlotCount : 2 * count;
	const float step = (m_eFlow == FLOW_ANTICLOCKWISE ? -TMath::TWO_PI : TMath::TWO_PI) / static_cast<float>(slots);
	int slot = 0;
	const TNodeList<TGUIWidget>& children = widget->GetChildren();
	for (TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (IsManaged(*child))
		{
			int width = child->GetWidth();
			int height = child->GetHeight();
			if (child->GetSizeModeHoriz() == TGUIWidget::SIZE_FREE)
				width = m_bSameWidth ? maxWidth : std::min(width, interior.m_iWidth);
			if (child->GetSizeModeVert() == TGUIWidget::SIZE_FREE)
				height = m_bSameHeight ? maxHeight : std::min(height, interior.m_iHeight);
			const float angle = static_cast<float>(slot) * step + m_fOffsetAngle;
			const float x = static_cast<float>(width) * -0.5f + static_cast<float>(-box.iX) + Cos(angle, m_fRadiusX);
			const float y = Sin(angle, m_fRadiusY) + static_cast<float>(-box.iY) + static_cast<float>(height) * -0.5f;
			Place(*child, static_cast<int>(x), static_cast<int>(y), width, height);
			++slot;
		}
		child->Pack();
	}
}

void PGUIDiscLayout::CalculateLayoutSizes(TGUIWidget* widget, TGUIRectangle& box, int& maxWidth, int& maxHeight,
                                          int& count) const
{
	const Interior interior(*widget);
	const TNodeList<TGUIWidget>& children = widget->GetChildren();
	maxWidth = 0;
	maxHeight = 0;
	count = 0;
	for (const TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!IsManaged(*child))
			continue;
		maxWidth = std::max(maxWidth, child->GetWidth());
		maxHeight = std::max(maxHeight, child->GetHeight());
		++count;
		if (m_iSlotCount > 0 && count > m_iSlotCount)
			break;
	}
	const float step = (m_eFlow == FLOW_ANTICLOCKWISE ? -TMath::TWO_PI : TMath::TWO_PI) /
	                   static_cast<float>(m_iSlotCount > 0 ? m_iSlotCount : count);
	Range horizontal;
	Range vertical;
	int slot = 0;
	for (TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!IsManaged(*child))
		{
			child->Pack();
			continue;
		}
		const bool isMaxWidth = child->GetSizeModeHoriz() == TGUIWidget::SIZE_FREE && m_bSameWidth;
		const bool isMaxHeight = child->GetSizeModeVert() == TGUIWidget::SIZE_FREE && m_bSameHeight;
		const float angle = static_cast<float>(slot) * step + m_fOffsetAngle;
		horizontal.Add(Cos(angle, m_fRadiusX), isMaxWidth ? maxWidth : child->GetWidth());
		vertical.Add(Sin(angle, m_fRadiusY), isMaxHeight ? maxHeight : child->GetHeight());
		++slot;
	}
	for (; slot < m_iSlotCount; ++slot)
	{
		const float angle = static_cast<float>(slot) * step + m_fOffsetAngle;
		if (m_bFullWidth)
			horizontal.Add(Cos(angle, m_fRadiusX), maxWidth);
		if (m_bFullHeight)
			vertical.Add(Sin(angle, m_fRadiusY), maxHeight);
	}
	box.iX = horizontal.GetStart() - interior.m_iLeft;
	box.iY = vertical.GetStart() - interior.m_iTop;
	box.iWidth = horizontal.GetSize() + interior.m_iLeft + interior.m_iRight;
	box.iHeight = vertical.GetSize() + interior.m_iTop + interior.m_iBottom;
}

PGUIDiscLayout::SlotAllocation PGUIDiscLayout::GetSlotAllocation() const
{
	return m_eSlotAllocation;
}

PGUIDiscLayout::FlowDirection PGUIDiscLayout::GetFlowDirection() const
{
	return m_eFlow;
}

int PGUIDiscLayout::GetSlotCount() const
{
	return m_iSlotCount;
}

float PGUIDiscLayout::GetOffsetAngle() const
{
	return m_fOffsetAngle;
}

float PGUIDiscLayout::GetRadiusX() const
{
	return m_fRadiusX;
}

float PGUIDiscLayout::GetRadiusY() const
{
	return m_fRadiusY;
}

bool PGUIDiscLayout::GetForceSameWidth() const
{
	return m_bSameWidth;
}

bool PGUIDiscLayout::GetForceSameHeight() const
{
	return m_bSameHeight;
}

void PGUIDiscLayout::SetSlotAllocation(SlotAllocation allocation)
{
	m_eSlotAllocation = allocation;
}

void PGUIDiscLayout::SetFlowDirection(FlowDirection direction)
{
	m_eFlow = direction;
}

void PGUIDiscLayout::SetSlotCount(int count)
{
	m_iSlotCount = count;
}

void PGUIDiscLayout::SetOffsetAngle(float angle)
{
	m_fOffsetAngle = angle;
}

void PGUIDiscLayout::SetRadiusX(float radius)
{
	m_fRadiusX = radius;
}

void PGUIDiscLayout::SetRadiusY(float radius)
{
	m_fRadiusY = radius;
}

void PGUIDiscLayout::SetForceSameWidth(bool same)
{
	m_bSameWidth = same;
}

void PGUIDiscLayout::SetForceSameHeight(bool same)
{
	m_bSameHeight = same;
}

PPropertyValue PGUIDiscLayout::Get_offsetangle_property() const
{
	return PPropertyValue(180.0f / TMath::PI * m_fOffsetAngle);
}

void PGUIDiscLayout::Set_offsetangle_property(const PPropertyValue& value)
{
	m_fOffsetAngle = TMath::PI * (1.0f / 180.0f) * value.GetFloat();
}

bool PGUIDiscLayout::Val_offsetangle_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_FLOAT);
}

PGUI_DEFINE_PROPERTY(PGUIDiscLayout, samewidth, m_bSameWidth)
PGUI_DEFINE_PROPERTY(PGUIDiscLayout, sameheight, m_bSameHeight)
PGUI_DEFINE_PROPERTY(PGUIDiscLayout, fullwidth, m_bFullWidth)
PGUI_DEFINE_PROPERTY(PGUIDiscLayout, fullheight, m_bFullHeight)
PGUI_DEFINE_PROPERTY(PGUIDiscLayout, radiusx, m_fRadiusX)
PGUI_DEFINE_PROPERTY(PGUIDiscLayout, radiusy, m_fRadiusY)
PGUI_DEFINE_PROPERTY(PGUIDiscLayout, slotcount, m_iSlotCount)
PGUI_DEFINE_PROPERTY_IN_RANGE(PGUIDiscLayout, flowdirection, m_eFlow, 0, FLOW_COUNT - 1)
PGUI_DEFINE_PROPERTY_IN_RANGE(PGUIDiscLayout, slotallocation, m_eSlotAllocation, 0, SLOTS_COUNT - 1)
