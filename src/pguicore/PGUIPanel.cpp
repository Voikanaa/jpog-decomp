#include "pguicore/PGUIPanel.h"

#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/WidgetHelpers.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr int PART_BACKGROUND = 0;

} // namespace

PGUI_DEFINE_WIDGET(PGUIPanel, TGUIWidget)

void PGUIPanel::InitialiseStatic()
{
	const PropertyLists<PGUIPanel> properties(ms_oPropertySet, ms_oPropertySetOrdered, TGUIWidget::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("PGUIPanel", "Panel", ms_oPropertySetOrdered, TGUIWidget::ms_widget_info, true,
	                                     0, {"background"});
}

PGUIPanel::PGUIPanel()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIPanel::PGUIPanel(const PGUIPanel& other) : TGUIWidget(other)
{
}

PGUIPanel* PGUIPanel::Clone() const
{
	return new PGUIPanel(*this);
}

bool PGUIPanel::AllowsChildren() const
{
	return true;
}

void PGUIPanel::Pack()
{
	PackChildren();
	if (m_pStyle != nullptr)
		SetComponentBBox(PART_BACKGROUND, 0, 0, m_iWidth, m_iHeight);
	m_bValidated = true;
}

void PGUIPanel::Layout(short width, short height)
{
	m_bLayoutValid = true;
	LayoutChildren(width, height);
	if (IsFixedSize(*this))
		return;
	ContentSize size(m_iWidth, m_iHeight);
	if (m_pStyle != nullptr)
		size.Add(m_pStyle, m_aParameters.get(), PART_BACKGROUND);
	size.Apply(*this);
}

void PGUIPanel::SetEditing(bool editing)
{
	SetState(STATE_EDITING, editing);
}

bool PGUIPanel::IsEditing() const
{
	return IsState(STATE_EDITING);
}
