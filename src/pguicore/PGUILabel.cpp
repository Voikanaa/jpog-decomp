#include "pguicore/PGUILabel.h"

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
};

} // namespace

PGUI_DEFINE_WIDGET(PGUILabel, TGUIWidget)

void PGUILabel::InitialiseStatic()
{
	const PropertyLists<PGUILabel> properties(ms_oPropertySet, ms_oPropertySetOrdered, TGUIWidget::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("PGUILabel", "Label", ms_oPropertySetOrdered, TGUIWidget::ms_widget_info, true,
	                                     0, {"background", "foreground"});
}

PGUILabel::PGUILabel()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUILabel::PGUILabel(const PGUILabel& other) : TGUIWidget(other)
{
}

PGUILabel* PGUILabel::Clone() const
{
	return new PGUILabel(*this);
}

void PGUILabel::Pack()
{
	if (m_pStyle != nullptr)
	{
		SetComponentBBox(PART_BACKGROUND, 0, 0, m_iWidth, m_iHeight);
		SetComponentBBox(PART_FOREGROUND, 0, 0, m_iWidth, m_iHeight);
	}
	m_bValidated = true;
}

void PGUILabel::Layout(short width, short height)
{
	const short maxWidth = m_eSizeModeHoriz == SIZE_FIXED ? m_iWidth : width;
	const short maxHeight = m_eSizeModeVert == SIZE_FIXED ? m_iHeight : height;
	m_bLayoutValid = true;
	if (IsFixedSize(*this))
		return;
	ContentSize size(0, 0);
	if (m_pStyle != nullptr)
		for (const Part part : {PART_BACKGROUND, PART_FOREGROUND})
			if (!size.Add(m_pStyle, m_aParameters.get(), part, maxWidth, maxHeight))
				m_bLayoutValid = false;
	size.Apply(*this);
}
