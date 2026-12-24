#include "pguicore/PGUIPushButton.h"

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
	PART_EFFECT,
};

} // namespace

PGUI_DEFINE_WIDGET(PGUIPushButton, PGUIButton)

void PGUIPushButton::InitialiseStatic()
{
	const PropertyLists<PGUIPushButton> properties(ms_oPropertySet, ms_oPropertySetOrdered,
	                                               PGUIButton::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("PGUIPushButton", "Push Button", ms_oPropertySetOrdered,
	                                     PGUIButton::ms_widget_info, true, 1, {"background", "foreground", "effect"});
}

PGUIPushButton::PGUIPushButton()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIPushButton::PGUIPushButton(const PGUIPushButton& other) : PGUIButton(other)
{
}

PGUIPushButton* PGUIPushButton::Clone() const
{
	return new PGUIPushButton(*this);
}

void PGUIPushButton::Pack()
{
	if (m_pStyle != nullptr)
		for (const Part part : {PART_BACKGROUND, PART_FOREGROUND, PART_EFFECT})
			SetComponentBBox(part, 0, 0, m_iWidth, m_iHeight);
	m_bValidated = true;
}

void PGUIPushButton::Layout(short width, short height)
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

void PGUIPushButton::DoButtonAction()
{
	TGUIActionEvent event; // the original leaves it undefined
	m_oActionEmitter.Throw(&event);
}
