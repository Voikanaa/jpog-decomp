#include "pguicore/PGUIHorizontalSplit.h"

#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/WidgetHelpers.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

enum Part : int
{
	PART_BACKGROUND,
	PART_SPLITTER,
};

} // namespace

PGUI_DEFINE_WIDGET(PGUIHorizontalSplit, PGUIPanel)

void PGUIHorizontalSplit::InitialiseStatic()
{
	using This = PGUIHorizontalSplit;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, PGUIPanel::ms_oPropertySet);
	properties.Add("stretchtop", &This::Set_stretchtop_property, &This::Get_stretchtop_property,
	               PPropertyValue::TYPE_FLOAT);
	properties.Add("stretchbottom", &This::Set_stretchbottom_property, &This::Get_stretchbottom_property,
	               PPropertyValue::TYPE_FLOAT);
	ms_widget_info = RegisterWidgetClass("PGUIHorizontalSplit", "Horizontal Splitter", ms_oPropertySetOrdered,
	                                     PGUIPanel::ms_widget_info, true, 0, {"background", "splitter"});
}

PGUIHorizontalSplit::PGUIHorizontalSplit()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIHorizontalSplit::PGUIHorizontalSplit(const PGUIHorizontalSplit& other)
    : PGUIPanel(other), m_fStretchTop(other.m_fStretchTop), m_fStretchBottom(other.m_fStretchBottom)
{
}

PGUIHorizontalSplit* PGUIHorizontalSplit::Clone() const
{
	return new PGUIHorizontalSplit(*this);
}

void PGUIHorizontalSplit::Pack()
{
	TGUIWidget* top = GetTopWidget();
	TGUIWidget* bottom = GetBottomWidget();
	const Splitter splitter(m_pStyle, m_aParameters.get(), PART_SPLITTER);
	const int position = GetSplitPosition(top != nullptr ? top->GetHeight() : DEFAULT_SPLIT_SIZE,
	                                      bottom != nullptr ? bottom->GetHeight() : DEFAULT_SPLIT_SIZE,
	                                      splitter.m_iHeight, m_iHeight, m_fStretchTop, m_fStretchBottom);
	const int end = position + splitter.m_iHeight;
	if (top != nullptr)
	{
		top->SetSize(m_iWidth, position);
		top->SetPosition(0, 0);
	}
	if (bottom != nullptr)
	{
		bottom->SetSize(m_iWidth, m_iHeight - end);
		bottom->SetPosition(0, end);
	}
	if (m_pStyle != nullptr)
	{
		SetComponentBBox(PART_BACKGROUND, 0, 0, m_iWidth, m_iHeight);
		SetComponentBBox(PART_SPLITTER, 0, position, m_iWidth, splitter.m_iHeight);
	}
	if (top != nullptr)
		top->Pack();
	if (bottom != nullptr)
		bottom->Pack();
}

void PGUIHorizontalSplit::Layout(short width, short)
{
	m_bLayoutValid = true;
	TGUIWidget* top = GetTopWidget();
	TGUIWidget* bottom = GetBottomWidget();
	for (TGUIWidget* child : {top, bottom})
		if (child != nullptr)
		{
			child->Layout(width, -1);
			if (!child->IsLayoutValid())
				m_bLayoutValid = false;
		}
	if (!m_bLayoutValid)
	{
		ContentSize(0, 0).Apply(*this);
		return;
	}
	const Splitter splitter(m_pStyle, m_aParameters.get(), PART_SPLITTER);
	const int topHeight = top != nullptr ? top->GetHeight() : 0;
	const int bottomHeight = bottom != nullptr ? bottom->GetHeight() : 0;
	const int newWidth = std::max(top != nullptr ? top->GetWidth() : 0, bottom != nullptr ? bottom->GetWidth() : 0);
	const int newHeight = splitter.m_iHeight + topHeight + bottomHeight;
	if (top != nullptr)
	{
		top->SetWidth(newWidth);
		top->SetPosition(0, 0);
	}
	if (bottom != nullptr)
	{
		bottom->SetWidth(newWidth);
		bottom->SetPosition(0, topHeight + splitter.m_iHeight);
	}
	SetSize(newWidth, newHeight);
	if (m_pStyle != nullptr)
	{
		SetComponentBBox(PART_BACKGROUND, 0, 0, newWidth, newHeight);
		SetComponentBBox(PART_SPLITTER, 0, topHeight, newWidth, splitter.m_iHeight);
	}
}

TGUIWidget* PGUIHorizontalSplit::GetTopWidget() const
{
	return GetChildCount() > 0 ? m_oChildren.Begin() : nullptr;
}

TGUIWidget* PGUIHorizontalSplit::GetBottomWidget() const
{
	return GetChildCount() > 1 ? m_oChildren.Begin()->Next() : nullptr;
}

PGUI_DEFINE_PROPERTY_FROM_ZERO(PGUIHorizontalSplit, stretchtop, m_fStretchTop)
PGUI_DEFINE_PROPERTY_FROM_ZERO(PGUIHorizontalSplit, stretchbottom, m_fStretchBottom)
