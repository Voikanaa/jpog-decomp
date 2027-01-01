#include "pguicore/PGUIToggleButton.h"

#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/WidgetHelpers.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

enum Part : int
{
	PART_BACKGROUND,
	PART_FOREGROUND,
	PART_ICON_LEFT,
	PART_ICON_RIGHT,
};

} // namespace

PGUI_DEFINE_WIDGET(PGUIToggleButton, PGUIButton)

void PGUIToggleButton::InitialiseStatic()
{
	using This = PGUIToggleButton;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, PGUIButton::ms_oPropertySet);
	properties.Add("test", &This::Set_test_property, &This::Get_test_property, PPropertyValue::TYPE_BOOL);
	ms_widget_info = RegisterWidgetClass(
	    "PGUIToggleButton", "Toggle Button", ms_oPropertySetOrdered, PGUIButton::ms_widget_info, true, 0x10000,
	    {"background", "foreground", "iconleft", "iconright"}, {{"Toggled", STATE_TOGGLED}});
}

PGUIToggleButton::PGUIToggleButton()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIToggleButton::PGUIToggleButton(const PGUIToggleButton& other) : PGUIButton(other)
{
}

PGUIToggleButton* PGUIToggleButton::Clone() const
{
	return new PGUIToggleButton(*this);
}

void PGUIToggleButton::Pack()
{
	if (m_pStyle != nullptr)
	{
		int left = 0;
		int right = 0;
		int height = 0;
		m_pStyle->GetComponentPreferredSize(PART_ICON_LEFT, m_aParameters.get(), left, height);
		m_pStyle->GetComponentPreferredSize(PART_ICON_RIGHT, m_aParameters.get(), right, height);
		SetComponentBBox(PART_BACKGROUND, 0, 0, m_iWidth, m_iHeight);
		SetComponentBBox(PART_FOREGROUND, left, 0, m_iWidth - (right + left), m_iHeight);
		SetComponentBBox(PART_ICON_LEFT, 0, 0, left, m_iHeight);
		SetComponentBBox(PART_ICON_RIGHT, m_iWidth - right, 0, right, m_iHeight);
	}
	m_bValidated = true;
}

void PGUIToggleButton::Layout(short, short)
{
	m_bLayoutValid = true;
	if (IsFixedSize(*this))
		return;
	ContentSize size(0, 0);
	if (m_pStyle != nullptr)
	{
		m_pStyle->GetComponentPreferredSize(PART_BACKGROUND, m_aParameters.get(), size.m_iWidth, size.m_iHeight);
		// Quirk `toggle-icon`: the original takes the left icon's size for the right one too.
		int total = 0;
		for (const Part part : {PART_FOREGROUND, PART_ICON_LEFT, PART_ICON_LEFT})
		{
			int width = 0;
			int height = 0;
			if (m_pStyle->GetComponentPreferredSize(part, m_aParameters.get(), width, height))
				size.m_iHeight = std::max(size.m_iHeight, height);
			total += width;
		}
		size.m_iWidth = std::max(size.m_iWidth, total);
	}
	size.Apply(*this);
}

void PGUIToggleButton::DoButtonAction()
{
	SetToggled(!IsToggled());
	TGUIActionEvent event;
	m_oActionEmitter.Throw(&event);
}

void PGUIToggleButton::SetToggled(bool toggled)
{
	SetState(STATE_TOGGLED, toggled);
}

bool PGUIToggleButton::IsToggled() const
{
	return IsState(STATE_TOGGLED);
}

PPropertyValue PGUIToggleButton::Get_test_property() const
{
	return PPropertyValue(true);
}

void PGUIToggleButton::Set_test_property(const PPropertyValue&)
{
}

bool PGUIToggleButton::Val_test_property(const PPropertyValue&)
{
	return true;
}
