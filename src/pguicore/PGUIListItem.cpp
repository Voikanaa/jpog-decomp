#include "pguicore/PGUIListItem.h"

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

PGUI_DEFINE_WIDGET(PGUIListItem, TGUIWidget)

void PGUIListItem::InitialiseStatic()
{
	const PropertyLists<PGUIListItem> properties(ms_oPropertySet, ms_oPropertySetOrdered, TGUIWidget::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("PGUIListItem", "List Item", ms_oPropertySetOrdered,
	                                     TGUIWidget::ms_widget_info, true, 0, {"background", "foreground"});
}

PGUIListItem::PGUIListItem()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIListItem::PGUIListItem(const PGUIListItem& other) : TGUIWidget(other)
{
}

PGUIListItem* PGUIListItem::Clone() const
{
	return new PGUIListItem(*this);
}

bool PGUIListItem::AcceptsFocus() const
{
	return true;
}

void PGUIListItem::Pack()
{
	if (m_pStyle != nullptr)
	{
		SetComponentBBox(PART_BACKGROUND, 0, 0, m_iWidth, m_iHeight);
		SetComponentBBox(PART_FOREGROUND, 0, 0, m_iWidth, m_iHeight);
	}
	m_bValidated = true;
}

void PGUIListItem::Layout(short, short)
{
	m_bLayoutValid = true;
	if (IsFixedSize(*this))
		return;
	ContentSize size(0, 0);
	if (m_pStyle != nullptr)
		for (const Part part : {PART_BACKGROUND, PART_FOREGROUND})
			size.Add(m_pStyle, m_aParameters.get(), part);
	size.Apply(*this);
}

void PGUIListItem::SetIndex(int index)
{
	m_iIndex = index;
}

int PGUIListItem::GetIndex() const
{
	return m_iIndex;
}

void PGUIListItem::SetData(PGUIItemData* item)
{
	m_pItem = item;
}
