#include "pguicore/PGUIVerticalSplit.h"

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

PGUI_DEFINE_WIDGET(PGUIVerticalSplit, PGUIPanel)

void PGUIVerticalSplit::InitialiseStatic()
{
	using This = PGUIVerticalSplit;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, PGUIPanel::ms_oPropertySet);
	properties.Add("stretchleft", &This::Set_stretchleft_property, &This::Get_stretchleft_property,
	               PPropertyValue::TYPE_FLOAT);
	properties.Add("stretchright", &This::Set_stretchright_property, &This::Get_stretchright_property,
	               PPropertyValue::TYPE_FLOAT);
	ms_widget_info = RegisterWidgetClass("PGUIVerticalSplit", "Vertical Splitter", ms_oPropertySetOrdered,
	                                     PGUIPanel::ms_widget_info, true, 0, {"background", "splitter"});
}

PGUIVerticalSplit::PGUIVerticalSplit()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIVerticalSplit::PGUIVerticalSplit(const PGUIVerticalSplit& other)
    : PGUIPanel(other), m_fStretchLeft(other.m_fStretchLeft), m_fStretchRight(other.m_fStretchRight)
{
}

PGUIVerticalSplit* PGUIVerticalSplit::Clone() const
{
	return new PGUIVerticalSplit(*this);
}

void PGUIVerticalSplit::Pack()
{
	TGUIWidget* left = GetLeftWidget();
	TGUIWidget* right = GetRightWidget();
	const Splitter splitter(m_pStyle, m_aParameters.get(), PART_SPLITTER);
	const int position = GetSplitPosition(left != nullptr ? left->GetWidth() : DEFAULT_SPLIT_SIZE,
	                                      right != nullptr ? right->GetWidth() : DEFAULT_SPLIT_SIZE, splitter.m_iWidth,
	                                      m_iWidth, m_fStretchLeft, m_fStretchRight);
	const int end = position + splitter.m_iWidth;
	if (left != nullptr)
	{
		left->SetSize(position, m_iHeight);
		left->SetPosition(0, 0);
	}
	if (right != nullptr)
	{
		right->SetSize(m_iWidth - end, m_iHeight);
		right->SetPosition(end, 0);
	}
	if (m_pStyle != nullptr)
	{
		SetComponentBBox(PART_BACKGROUND, 0, 0, m_iWidth, m_iHeight);
		SetComponentBBox(PART_SPLITTER, position, 0, splitter.m_iWidth, m_iHeight);
	}
	if (left != nullptr)
		left->Pack();
	if (right != nullptr)
		right->Pack();
}

void PGUIVerticalSplit::Layout(short width, short height)
{
	m_bLayoutValid = true;
	TGUIWidget* left = GetLeftWidget();
	TGUIWidget* right = GetRightWidget();
	for (TGUIWidget* child : {left, right})
		if (child != nullptr)
			child->Layout(width, height);
	const Splitter splitter(m_pStyle, m_aParameters.get(), PART_SPLITTER);
	const int leftWidth = left != nullptr ? left->GetWidth() : DEFAULT_SPLIT_SIZE;
	const int rightWidth = right != nullptr ? right->GetWidth() : DEFAULT_SPLIT_SIZE;
	const int newWidth = splitter.m_iWidth + leftWidth + rightWidth;
	const int newHeight = std::max(left != nullptr ? left->GetHeight() : DEFAULT_SPLIT_SIZE,
	                               right != nullptr ? right->GetHeight() : DEFAULT_SPLIT_SIZE);
	if (left != nullptr)
	{
		left->SetHeight(newHeight);
		left->SetPosition(0, 0);
	}
	if (right != nullptr)
	{
		right->SetHeight(newHeight);
		right->SetPosition(leftWidth + splitter.m_iWidth, 0);
	}
	SetSize(newWidth, newHeight);
	if (m_pStyle != nullptr)
	{
		SetComponentBBox(PART_BACKGROUND, 0, 0, newWidth, newHeight);
		SetComponentBBox(PART_SPLITTER, leftWidth, 0, splitter.m_iWidth, newHeight);
	}
}

TGUIWidget* PGUIVerticalSplit::GetLeftWidget() const
{
	return GetChildCount() > 0 ? m_oChildren.Begin() : nullptr;
}

TGUIWidget* PGUIVerticalSplit::GetRightWidget() const
{
	return GetChildCount() > 1 ? m_oChildren.Begin()->Next() : nullptr;
}

PGUI_DEFINE_PROPERTY_FROM_ZERO(PGUIVerticalSplit, stretchleft, m_fStretchLeft)
PGUI_DEFINE_PROPERTY_FROM_ZERO(PGUIVerticalSplit, stretchright, m_fStretchRight)
