#include "pguicore/PGUIButton.h"

#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/WidgetHelpers.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr const char* CLASS_NAME = "PGUIButton";

} // namespace

JPOG_DEFINE_CLASS_COMMON(PGUIButton, TGUIWidget)
PGUI_DEFINE_STATICS(PGUIButton, TGUIWidgetInfo, ms_widget_info)
PGUI_DEFINE_WIDGET_FUNCTIONS(PGUIButton, TGUIWidget)

TObject* PGUIButton::CreateObject()
{
	return nullptr;
}

TObject* PGUIButton::CreateObjectInPlace(void*)
{
	return nullptr;
}

void PGUIButton::InitialiseStatic()
{
	const PropertyLists<PGUIButton> properties(ms_oPropertySet, ms_oPropertySetOrdered, TGUIWidget::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass(CLASS_NAME, "Abstract Button", ms_oPropertySetOrdered,
	                                     TGUIWidget::ms_widget_info, false, 0, {}, {{"Pressed", STATE_PRESSED}});
}

PGUIButton::PGUIButton() : m_oActionEmitter(this)
{
}

PGUIButton::PGUIButton(const PGUIButton& other) : TGUIWidget(other), m_oActionEmitter(this)
{
}

bool PGUIButton::AcceptsFocus() const
{
	return true;
}

bool PGUIButton::OnButtonPress(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonPress(event, action))
		return true;
	if ((action & (ACTION_SELECT | ACTION_POINTER)) == 0)
		return false;
	if ((action & ACTION_SELECT) == 0 && !IsRollover())
	{
		DoButtonAction();
		return true;
	}
	PlayWidgetSound(*this, CLASS_NAME, "down");
	SetPressed(true);
	GetScreen()->GrabPointer(this);
	GetScreen()->GrabFocus(this);
	return true;
}

bool PGUIButton::OnButtonRelease(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonRelease(event, action))
		return true;
	if ((action & (ACTION_SELECT | ACTION_POINTER)) == 0)
		return false;
	if (!IsPressed())
		return true;
	PlayWidgetSound(*this, CLASS_NAME, "up");
	SetPressed(false);
	GetScreen()->ReleaseFocus(this);
	GetScreen()->ReleasePointer(this);
	if ((action & ACTION_SELECT) != 0 || IsRollover())
		DoButtonAction();
	return true;
}

void PGUIButton::SetPressed(bool pressed)
{
	SetState(STATE_PRESSED, pressed);
}

bool PGUIButton::IsPressed() const
{
	return IsState(STATE_PRESSED);
}
