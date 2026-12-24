#include "pguicore/PGUIDialog.h"

#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/WidgetHelpers.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

enum Part : int
{
	PART_BACKGROUND,
	PART_BORDER,
};

} // namespace

PGUI_DEFINE_WIDGET(PGUIDialog, TGUIWindow)

void PGUIDialog::InitialiseStatic()
{
	const PropertyLists<PGUIDialog> properties(ms_oPropertySet, ms_oPropertySetOrdered, TGUIWindow::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("PGUIDialog", "Dialog", ms_oPropertySetOrdered, TGUIWindow::ms_widget_info,
	                                     true, 0, {"background", "border"});
}

PGUIDialog::PGUIDialog()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIDialog::PGUIDialog(const PGUIDialog& other) : TGUIWindow(other)
{
}

PGUIDialog* PGUIDialog::Clone() const
{
	return new PGUIDialog(*this);
}

bool PGUIDialog::AllowsChildren() const
{
	return true;
}

bool PGUIDialog::OnButtonPress(TInputInterface::InputEvent* event, int action)
{
	if ((action & ACTION_POINTER) == 0)
		return TGUIWindow::OnButtonPress(event, action);
	m_bDragging = true;
	GetScreen()->GetPointerPosition(m_iDragX, m_iDragY);
	return true;
}

bool PGUIDialog::OnButtonRelease(TInputInterface::InputEvent* event, int action)
{
	if ((action & ACTION_POINTER) == 0 || !m_bDragging)
		return TGUIWindow::OnButtonPress(event, action); // not OnButtonRelease, as in the original
	m_bDragging = false;
	return true;
}

bool PGUIDialog::OnPointerMove(int x, int y)
{
	return TGUIWindow::OnPointerMove(x, y);
}

void PGUIDialog::Pack()
{
	PackChildren();
	if (m_pStyle != nullptr)
	{
		SetComponentBBox(PART_BACKGROUND, 0, 0, m_iWidth, m_iHeight);
		SetComponentBBox(PART_BORDER, 0, 0, m_iWidth, m_iHeight);
	}
	m_bValidated = true;
}

void PGUIDialog::Layout(short width, short height)
{
	m_bLayoutValid = true;
	LayoutChildren(width, height);
	if (IsFixedSize(*this))
		return;
	ContentSize size(m_iWidth, m_iHeight);
	if (m_pStyle != nullptr)
	{
		int borderWidth = 0;
		int borderHeight = 0;
		bool isKnown = false; // and ignored
		if (m_pStyle->GetComponentPreferredSize(PART_BORDER, m_aParameters.get(), borderWidth, borderHeight, width,
		                                        height, isKnown))
		{
			size.m_iWidth = std::max(size.m_iWidth, borderWidth);
			size.m_iHeight = std::max(size.m_iHeight, borderHeight);
		}
	}
	size.Apply(*this);
}
