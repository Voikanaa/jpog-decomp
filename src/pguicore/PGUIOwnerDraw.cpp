#include "pguicore/PGUIOwnerDraw.h"

#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/WidgetHelpers.h"

#include <utility>

using namespace jpog::pguicore;
using namespace Toshi;

PGUI_DEFINE_WIDGET(PGUIOwnerDraw, PGUIPanel)

void PGUIOwnerDraw::InitialiseStatic()
{
	const PropertyLists<PGUIOwnerDraw> properties(ms_oPropertySet, ms_oPropertySetOrdered, PGUIPanel::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("PGUIOwnerDraw", "Owner-Draw Panel", ms_oPropertySetOrdered,
	                                     PGUIPanel::ms_widget_info, true, 0, {});
}

PGUIOwnerDraw::PGUIOwnerDraw()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIOwnerDraw::PGUIOwnerDraw(const PGUIOwnerDraw& other) : PGUIPanel(other)
{
}

PGUIOwnerDraw* PGUIOwnerDraw::Clone() const
{
	return new PGUIOwnerDraw(*this);
}

void PGUIOwnerDraw::Pack()
{
	if (m_pCallBack != nullptr)
		m_pCallBack->Pack(this);
	m_bValidated = true;
}

void PGUIOwnerDraw::Layout(short, short)
{
	m_bLayoutValid = true;
	if (!IsFixedSize(*this) && m_pCallBack != nullptr)
		m_pCallBack->Layout(this);
}

void PGUIOwnerDraw::Paint(TGUIDisplayContext* context)
{
	if (m_pCallBack != nullptr)
		m_pCallBack->Paint(this, context);
}

PGUIOwnerDraw::CallBack* PGUIOwnerDraw::SetCallBack(CallBack* callback)
{
	return std::exchange(m_pCallBack, callback);
}

PGUIOwnerDraw::CallBack* PGUIOwnerDraw::GetCallBack()
{
	return m_pCallBack;
}
