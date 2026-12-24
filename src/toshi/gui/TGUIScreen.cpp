#include "toshi/gui/TGUIScreen.h"

#include "ppropertyparser/PPropertyName.h"
#include "toshi/gui/TGUIActionMap.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIInputContext.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cstdlib>

namespace Toshi
{

JPOG_DEFINE_CLASS_COMMON(TGUIScreen, TGUIWidget)

TGUIWidgetInfo* TGUIScreen::ms_widget_info = nullptr;
TArray<TGUIPropertySpec*>* TGUIScreen::ms_oPropertySet = nullptr;
TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIScreen::ms_oPropertySetOrdered = nullptr;

namespace
{

// Bits of the TGUIActionMap; our names.
enum Action : unsigned int
{
	ACTION_NAVIGATE_NORTH = 1u << 9,
	ACTION_NAVIGATE_EAST = 1u << 10,
	ACTION_NAVIGATE_SOUTH = 1u << 11,
	ACTION_NAVIGATE_WEST = 1u << 12,
	ACTION_NAVIGATE = ACTION_NAVIGATE_NORTH | ACTION_NAVIGATE_EAST | ACTION_NAVIGATE_SOUTH | ACTION_NAVIGATE_WEST,
	ACTION_POINTER = 1u << 13,
	ACTION_POINTER_BUTTON = 1u << 14,
};

constexpr unsigned int STATE_REACHABLE = TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE;

bool IsNavigation(int action)
{
	return (static_cast<unsigned int>(action) & ACTION_NAVIGATE) != 0;
}

TGUIWidget::NeighbourDirection GetDirection(int action)
{
	const auto bits = static_cast<unsigned int>(action);
	if ((bits & ACTION_NAVIGATE_NORTH) != 0)
		return TGUIWidget::NEIGHBOUR_UP;
	if ((bits & ACTION_NAVIGATE_EAST) != 0)
		return TGUIWidget::NEIGHBOUR_RIGHT;
	if ((bits & ACTION_NAVIGATE_SOUTH) != 0)
		return TGUIWidget::NEIGHBOUR_DOWN;
	return TGUIWidget::NEIGHBOUR_LEFT;
}

bool IsInTree(const TGUIWidget* widget, const TGUIWidget* root)
{
	return widget != nullptr && (widget == root || widget->IsDescendantOf(root));
}

// Those the widget is, or is in.
void RemoveFromTree(TArray<TGUIWidget*>& widgets, const TGUIWidget* root)
{
	for (int i = widgets.GetNumElements() - 1; i >= 0; --i)
	{
		if (IsInTree(widgets[i], root))
			widgets.RemoveAt(i);
	}
}

int Accelerate(int distance, int threshold, int accel)
{
	if (std::abs(distance) > threshold && accel != TGUIScreen::POINTER_ACCEL_NONE)
		distance *= 2;
	if (std::abs(distance) > threshold && accel == TGUIScreen::POINTER_ACCEL_QUADRUPLE)
		distance *= 2;
	return distance;
}

} // namespace

TObject* TGUIScreen::CreateObject()
{
	return nullptr;
}

TObject* TGUIScreen::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TGUIScreen::InitialiseStatic()
{
	TCStringPool* pool = TSystem::GetCStringPool();
	ms_oPropertySet = new PropertySet(4, 0);
	ms_oPropertySetOrdered = new OrderedPropertySet(4);
	// With copies of those of all widgets.
	for (int i = 0; i < TGUIWidget::ms_oPropertySet->GetNumElements(); ++i)
	{
		TGUIPropertySpec* spec = (*TGUIWidget::ms_oPropertySet)[i]->Clone();
		ms_oPropertySet->Push(spec);
		ms_oPropertySetOrdered->Insert(spec);
	}
	ms_widget_info = new TGUIWidgetInfo();
	ms_widget_info->SetWidgetName(pool->Get("TGUIScreen"));
	ms_widget_info->SetWidgetLabel(pool->Get("Screen"));
	ms_widget_info->SetProperties(ms_oPropertySetOrdered);
	ms_widget_info->AddStateVars(TGUIWidget::ms_widget_info->GetStateVarSet());
	ms_widget_info->SetConcrete(false);
	TGUIInterface::AddWidgetClass(*ms_widget_info);
}

void TGUIScreen::DeinitialiseStatic()
{
	delete ms_widget_info;
	for (int i = 0; i < ms_oPropertySet->GetNumElements(); ++i)
		delete (*ms_oPropertySet)[i];
	delete ms_oPropertySet;
	delete ms_oPropertySetOrdered;
	ms_widget_info = nullptr;
	ms_oPropertySet = nullptr;
	ms_oPropertySetOrdered = nullptr;
}

TGUIScreen::TGUIScreen() : m_oFocusChangeEmitter(this), m_oRolloverEmitter(this), m_oPaintEmitter(this)
{
	m_oFocusGrabWidgets.Push(nullptr);
	m_apInputManagers[0] = this;
	m_pWidgetInfo = ms_widget_info;
}

// Without the focus and the pointer's place. The original leaves the sounds, the hot spot and the acceleration
// undefined.
TGUIScreen::TGUIScreen(const TGUIScreen& other)
    : TGUIWidget(other), TGUIInputManager(), m_oFocusChangeEmitter(this), m_oRolloverEmitter(this),
      m_oPaintEmitter(this), m_pDisplayContext(other.m_pDisplayContext), m_pAudioContext(other.m_pAudioContext),
      m_pInputContext(other.m_pInputContext), m_bWidgetUnderPointerValid(false), m_fPointerSpeed(other.m_fPointerSpeed),
      m_iNavigateSound(other.m_iNavigateSound), m_iNavigateFailSound(other.m_iNavigateFailSound),
      m_pPointerImage(other.m_pPointerImage), m_iPointerHotSpotX(other.m_iPointerHotSpotX),
      m_iPointerHotSpotY(other.m_iPointerHotSpotY), m_bPointerVisible(other.m_bPointerVisible),
      m_iPointerAccelThreshold(other.m_iPointerAccelThreshold),
      m_iPointerAccelThreshold2(other.m_iPointerAccelThreshold2), m_ePointerAccel(other.m_ePointerAccel)
{
	m_oFocusGrabWidgets.Push(nullptr);
	m_apInputManagers[0] = this;
}

// The children stay with whoever added them.
TGUIScreen::~TGUIScreen()
{
	if (m_pInterface != nullptr)
		m_pInterface->Error(TCString("Attempt to delete a TGUIScreen by entity other than TGUIInterface!"));
	RemoveAllWidgets();
}

bool TGUIScreen::Deserialise(const PProperties*)
{
	return false;
}

bool TGUIScreen::Serialise(PProperties*)
{
	return false;
}

void TGUIScreen::SetInterface(TGUIInterface* interface_)
{
	TGUIWidget::SetInterface(interface_);
	if (m_pInterface == nullptr || m_pInterface->GetSoundFactory() == nullptr) // the original needs the factory
		return;
	TCStringPool* pool = TSystem::GetCStringPool();
	const TPCString name = pool->Get("TGUIScreen");
	TGUISoundFactory* sounds = m_pInterface->GetSoundFactory();
	m_iNavigateSound = sounds->GetSoundID(PPropertyName(name, pool->Get("navigate")));
	m_iNavigateFailSound = sounds->GetSoundID(PPropertyName(name, pool->Get("navigate_fail")));
}

const TArray<TGUIPropertySpec*>* TGUIScreen::GetPropertyInfoSet() const
{
	return ms_oPropertySet;
}

const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIScreen::GetPropertyInfoOrderedSet() const
{
	return ms_oPropertySetOrdered;
}

TGUIScreen* TGUIScreen::Clone() const
{
	return new TGUIScreen(*this);
}

TGUIWidget* TGUIScreen::AllowsFocus(TGUIWidget* widget)
{
	return widget;
}

void TGUIScreen::NotifyDescendantAddition(TGUIWidget* widget)
{
	TGUIWidget::NotifyDescendantAddition(widget);
}

void TGUIScreen::NotifyDescendantRemoval(TGUIWidget* widget)
{
	RemoveFromTree(m_oFocusGrabWidgets, widget);
	if (IsInTree(m_pFocusedWidget, widget))
		ChangeWidgetFocus(widget->GetParentWidget(), false);
	if (IsInTree(m_pPointerGrabWidget, widget))
		ReleasePointer(m_pPointerGrabWidget);
	if (IsInTree(m_pWidgetUnderPointer, widget))
	{
		WalkUpDownTree(m_pWidgetUnderPointer, widget->GetParentWidget(), pointer_out_callback, pointer_in_callback);
		TGUIRolloverEvent event{m_pWidgetUnderPointer, widget}; // not the parent, as in the original
		m_pWidgetUnderPointer = widget->GetParentWidget();
		m_oRolloverEmitter.Throw(&event);
	}
	TGUIWidget::NotifyDescendantRemoval(widget);
}

void TGUIScreen::NotifyDescendantRemoved(TGUIWidget* widget, TGUIWidget* parent)
{
	if (IsInTree(m_pWidgetUnderPointer, widget))
	{
		int x;
		int y;
		TGUIWidget* under = HitTestDeepest(m_iPointerX, m_iPointerY, x, y, STATE_REACHABLE, STATE_REACHABLE);
		TGUIRolloverEvent event{m_pWidgetUnderPointer, under != nullptr ? under : this};
		m_pWidgetUnderPointer = event.m_pTo;
		m_oRolloverEmitter.Throw(&event);
		WalkUpDownTree(parent, m_pWidgetUnderPointer, pointer_out_callback, pointer_in_callback);
	}
	TGUIWidget::NotifyDescendantRemoved(widget, parent);
}

void TGUIScreen::NotifyDescendantCanFocus(TGUIWidget*)
{
}

void TGUIScreen::NotifyDescendantCantFocus(TGUIWidget* widget)
{
	RemoveFromTree(m_oFocusGrabWidgets, widget);
	if (IsInTree(m_pFocusedWidget, widget))
		ChangeWidgetFocus(widget->GetParentWidget(), false);
	if (IsInTree(m_pWidgetUnderPointer, widget))
	{
		WalkUpDownTree(m_pWidgetUnderPointer, widget->GetParentWidget(), pointer_out_callback, pointer_in_callback);
		TGUIRolloverEvent event{m_pWidgetUnderPointer, widget}; // not the parent, as in the original
		m_pWidgetUnderPointer = widget->GetParentWidget();
		m_oRolloverEmitter.Throw(&event);
	}
}

bool TGUIScreen::OnButtonPress(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonPress(event, action))
		return true;
	if (!IsNavigation(action) || m_pFocusedWidget == this || m_pFocusedWidget == nullptr)
		return false;
	event->GetSource()->StartRepeat(event->GetDoodad(), 0.5f, 0.25f);
	return MoveFocus(GetDirection(action));
}

bool TGUIScreen::OnButtonRepeat(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonRepeat(event, action))
		return true;
	if (!IsNavigation(action) || m_pFocusedWidget == this || m_pFocusedWidget == nullptr)
		return false;
	return MoveFocus(GetDirection(action));
}

bool TGUIScreen::OnButtonRelease(TInputInterface::InputEvent* event, int action)
{
	return IsNavigation(action) || TGUIWidget::OnButtonRelease(event, action);
}

void TGUIScreen::Pack()
{
	PackChildren();
}

void TGUIScreen::Layout(short, short)
{
	m_bLayoutValid = true;
}

bool TGUIScreen::DoButtonPress(TInputInterface::InputEvent* event, int action)
{
	if ((static_cast<unsigned int>(action) & ACTION_POINTER_BUTTON) != 0)
		ChangeWidgetFocus(GetWidgetUnderPointer(), true);
	for (TGUIWidget* widget = m_pFocusedWidget; widget != nullptr; widget = widget->GetParentWidget())
	{
		if (widget->OnButtonPress(event, action))
			return true;
	}
	return false;
}

bool TGUIScreen::DoButtonRepeat(TInputInterface::InputEvent* event, int action)
{
	for (TGUIWidget* widget = m_pFocusedWidget; widget != nullptr; widget = widget->GetParentWidget())
	{
		if (widget->OnButtonRepeat(event, action))
			return true;
	}
	return false;
}

bool TGUIScreen::DoButtonRelease(TInputInterface::InputEvent* event, int action)
{
	for (TGUIWidget* widget = m_pFocusedWidget; widget != nullptr; widget = widget->GetParentWidget())
	{
		if (widget->OnButtonRelease(event, action))
			return true;
	}
	return false;
}

bool TGUIScreen::DoAxisMove(TInputInterface::InputEvent* event, int action)
{
	for (TGUIWidget* widget = m_pFocusedWidget; widget != nullptr; widget = widget->GetParentWidget())
	{
		if (widget->OnAxisMove(event, action))
			return true;
	}
	return false;
}

bool TGUIScreen::DoPointerMove(TInputInterface::InputEvent* event, int action)
{
	return UpdatePointerPosition(event, action);
}

void TGUIScreen::DoRolloverUpdate()
{
	int x = 0;
	int y = 0;
	TGUIWidget* widget = HitTestDeepest(m_iPointerX, m_iPointerY, x, y, STATE_REACHABLE, STATE_REACHABLE);
	RefreshPointerPosition(widget, x, y);
}

const TGUIWidgetInfo* TGUIScreen::GetStaticWidgetInfo()
{
	return ms_widget_info;
}

TGUIDisplayContext* TGUIScreen::GetDisplayContext() const
{
	return m_pDisplayContext;
}

void TGUIScreen::SetDisplayContext(TGUIDisplayContext* context)
{
	m_pDisplayContext = context;
}

TGUIAudioContext* TGUIScreen::GetAudioContext() const
{
	return m_pAudioContext;
}

void TGUIScreen::SetAudioContext(TGUIAudioContext* context)
{
	m_pAudioContext = context;
}

TGUIInputContext* TGUIScreen::GetInputContext() const
{
	return m_pInputContext;
}

void TGUIScreen::SetInputContext(TGUIInputContext* context)
{
	if (m_pInputContext != nullptr)
		m_pInputContext->SetScreen(nullptr);
	m_pInputContext = context;
	if (context != nullptr)
		context->SetScreen(this);
}

TEmitter<TGUIScreen, TGUIFocusChangeEvent>* TGUIScreen::GetFocusChangeEmitter()
{
	return &m_oFocusChangeEmitter;
}

TEmitter<TGUIScreen, TGUIRolloverEvent>* TGUIScreen::GetRolloverEmitter()
{
	return &m_oRolloverEmitter;
}

TEmitter<TGUIScreen, TGUIScreenPaintEvent>* TGUIScreen::GetPaintEmitter()
{
	return &m_oPaintEmitter;
}

bool TGUIScreen::IsPaintContinued()
{
	return m_pPaintContinued != nullptr;
}

void TGUIScreen::RestartPaint()
{
	Paint(nullptr);
}

void TGUIScreen::ContinuePaint()
{
	if (m_pPaintContinued != nullptr)
		Paint(m_pPaintContinued);
}

void TGUIScreen::Paint(TGUIWidget* start)
{
	if (!IsVisible())
		return;
	if (start == nullptr)
	{
		m_pDisplayContext->PushClip(0, 0, m_iWidth, m_iHeight);
		TGUIScreenPaintEvent event{TGUIScreenPaintEvent::PHASE_BEGIN};
		m_oPaintEmitter.Throw(&event);
	}
	m_pPaintContinued = TGUIWidget::Paint(m_pDisplayContext, start);
	if (m_pPaintContinued != nullptr)
		return;
	TGUIScreenPaintEvent event{TGUIScreenPaintEvent::PHASE_END};
	m_oPaintEmitter.Throw(&event);
	if (m_pPointerImage != nullptr && m_bPointerVisible)
		m_pDisplayContext->DrawTextureSection(m_pPointerImage, TGUIColour(), m_iPointerX - m_iPointerHotSpotX,
		                                      m_iPointerY - m_iPointerHotSpotY, m_pPointerImage->GetWidth(),
		                                      m_pPointerImage->GetHeight(), ALIGN_START, ALIGN_START);
	m_pDisplayContext->PopClip();
}

TGUIInputManager* TGUIScreen::GetInputManager()
{
	return m_apInputManagers[std::min(m_iInputManager, MAX_INPUT_MANAGERS - 1)];
}

// Those that don't fit are counted only. The original then uses what is behind the array.
void TGUIScreen::PushInputManager(TGUIInputManager* manager)
{
	++m_iInputManager;
	if (m_iInputManager < MAX_INPUT_MANAGERS)
		m_apInputManagers[m_iInputManager] = manager;
}

void TGUIScreen::PopInputManager(TGUIInputManager*)
{
	if (m_iInputManager > 0)
		--m_iInputManager;
}

bool TGUIScreen::NotifyInputEvent(TInputInterface::InputEvent* event)
{
	const unsigned int actions = GetInterface()->GetActionMap()->TranslateDoodadToAction(event->GetDoodad());
	const int action = static_cast<int>(actions);
	if ((actions & ACTION_POINTER) != 0)
	{
		const bool handled = GetInputManager()->DoPointerMove(event, action);
		InvalidateWidgetUnderPointer();
		return handled;
	}
	switch (event->GetEventType())
	{
	case TInputInterface::EVENT_BUTTON_DOWN:
		return GetInputManager()->DoButtonPress(event, action);
	case TInputInterface::EVENT_BUTTON_REPEAT:
		return GetInputManager()->DoButtonRepeat(event, action);
	case TInputInterface::EVENT_BUTTON_UP:
		return GetInputManager()->DoButtonRelease(event, action);
	case TInputInterface::EVENT_AXIS_ABSOLUTE:
	case TInputInterface::EVENT_AXIS_RELATIVE:
		return GetInputManager()->DoAxisMove(event, action);
	default:
		return false;
	}
}

void TGUIScreen::NotifyFocusGained()
{
}

void TGUIScreen::NotifyFocusLost()
{
}

TGUIWidget* TGUIScreen::GetFocusedWidget() const
{
	return m_pFocusedWidget;
}

TGUIWindow* TGUIScreen::GetFocusedWindow() const
{
	return m_pFocusedWindow;
}

void TGUIScreen::ChangeWidgetFocus(TGUIWidget* widget, bool noAutoFocus)
{
	TGUIWidget* const grab = GetFocusGrabWidget();
	if (grab != nullptr && !IsInTree(widget, grab))
		widget = grab;
	if (widget == nullptr)
		widget = this;

	if (widget != this)
	{
		widget = widget->GetParentWidget()->AllowsFocus(widget);
		if (!widget->AcceptsFocus())
		{
			widget = widget->GetWindow();
			// Without a window, the frontmost child but for the one that has the focus.
			for (TGUIWidget* child = m_oChildren.Last(); widget == nullptr; child = child->Prev())
			{
				if (child == m_oChildren.End())
					widget = this;
				else if (child != m_pFocusedWindow && child->AcceptsFocus() && child->CanFocus())
					widget = child;
			}
		}
	}
	if (!widget->CanFocus())
		widget = this;
	if (!noAutoFocus && widget->IsA(TGUIWindow::m_sClass))
		widget = static_cast<TGUIWindow*>(widget)->GetAutoFocus();
	if (widget == m_pFocusedWidget)
		return;

	TGUIWidget* const old = m_pFocusedWidget;
	TGUIWidget* const ancestor = old != nullptr ? FindCommonAncestor(old, widget) : this;
	for (TGUIWidget* lost = old; lost != nullptr && lost != ancestor; lost = lost->GetParentWidget())
	{
		lost->SetState(STATE_FOCUSED, 0u);
		lost->NotifyFocusLost(widget, old);
	}
	m_pFocusedWidget = widget;
	m_pFocusedWindow = widget->GetWindow();

	// From the top down. The common ancestor only if it is the one that gets the focus.
	TArray<TGUIWidget*> gained(16, 0);
	gained.Push(widget);
	if (widget != ancestor)
	{
		for (TGUIWidget* parent = widget->GetParentWidget(); parent != nullptr && parent != ancestor;
		     parent = parent->GetParentWidget())
			gained.Push(parent);
	}
	for (int i = gained.GetNumElements() - 1; i >= 0; --i)
	{
		gained[i]->SetState(STATE_FOCUSED, STATE_FOCUSED);
		gained[i]->NotifyFocusGained(widget, old);
	}
	if (m_pInputContext != nullptr)
		m_pInputContext->UpdateStatusDisplay();
	TGUIFocusChangeEvent event{old, m_pFocusedWidget};
	m_oFocusChangeEmitter.Throw(&event);
}

bool TGUIScreen::MoveFocus(NeighbourDirection direction)
{
	// The original crashes without a window.
	if (m_pFocusedWidget == nullptr || m_pFocusedWidget == this || m_pFocusedWindow == nullptr)
		return false;
	TGUIWidget* neighbour = m_pFocusedWindow->FindFocusNeighbour(m_pFocusedWidget, direction);
	if (neighbour == nullptr || neighbour == m_pFocusedWidget)
		return false;
	if (m_pAudioContext != nullptr) // or without this
		m_pAudioContext->PlaySound(m_iNavigateSound);
	ChangeWidgetFocus(neighbour, true);
	return true;
}

void TGUIScreen::GrabFocus(TGUIWidget* widget)
{
	if (!widget->AcceptsFocus() || !widget->CanFocus())
		return;
	m_oFocusGrabWidgets.Push(widget);
	ChangeWidgetFocus(widget, false);
}

void TGUIScreen::ReleaseFocus(TGUIWidget* widget)
{
	for (int i = m_oFocusGrabWidgets.GetNumElements() - 1; i > 0; --i)
	{
		if (m_oFocusGrabWidgets[i] == widget)
		{
			m_oFocusGrabWidgets.RemoveAt(i);
			return;
		}
	}
}

TGUIWidget* TGUIScreen::GetFocusGrabWidget() const
{
	return m_oFocusGrabWidgets[m_oFocusGrabWidgets.GetNumElements() - 1];
}

TGUIWidget* TGUIScreen::GetWidgetUnderPointer()
{
	if (!m_bWidgetUnderPointerValid)
		GetInputManager()->DoRolloverUpdate();
	return m_pWidgetUnderPointer;
}

void TGUIScreen::InvalidateWidgetUnderPointer()
{
	if (m_bRolloverUpdateAllowed)
		GetInputManager()->DoRolloverUpdate();
}

void TGUIScreen::AllowRolloverUpdate(bool allow)
{
	if (allow == m_bRolloverUpdateAllowed)
		return;
	m_bRolloverUpdateAllowed = allow;
	InvalidateWidgetUnderPointer();
}

void TGUIScreen::GrabPointer(TGUIWidget* widget)
{
	m_pPointerGrabWidget = widget;
}

void TGUIScreen::ReleasePointer(TGUIWidget* widget)
{
	if (widget == nullptr || m_pPointerGrabWidget != widget)
		return;
	WalkUpDownTree(widget->GetParentWidget(), GetWidgetUnderPointer(), pointer_out_callback, pointer_in_callback);
	m_pPointerGrabWidget = nullptr;
}

int TGUIScreen::GetPointerPositionX() const
{
	return m_iPointerX;
}

int TGUIScreen::GetPointerPositionY() const
{
	return m_iPointerY;
}

void TGUIScreen::GetPointerPosition(int& x, int& y) const
{
	x = m_iPointerX;
	y = m_iPointerY;
}

bool TGUIScreen::SetPointerPosition(int x, int y)
{
	x = std::max(std::min(x, m_iWidth - 1), 0);
	y = std::max(std::min(y, m_iHeight - 1), 0);
	if (x == m_iPointerX && y == m_iPointerY)
		return false;
	m_iPointerX = x;
	m_iPointerY = y;
	return true;
}

bool TGUIScreen::UpdatePointerPosition(TInputInterface::InputEvent* event, int)
{
	const auto scale = [this](float distance) { return static_cast<int>(distance * m_fPointerSpeed); };
	if (event->GetEventType() == TInputInterface::EVENT_AXIS_RELATIVE)
	{
		int x = event->IsMagnitudeFloat() ? static_cast<int>(event->GetMagnitudeFloat(0)) : event->GetMagnitudeInt(0);
		int y = event->IsMagnitudeFloat() ? static_cast<int>(event->GetMagnitudeFloat(1)) : event->GetMagnitudeInt(1);
		ApplyPointerAccel(x, y);
		return SetPointerPosition(m_iPointerX + scale(static_cast<float>(x)),
		                          m_iPointerY + scale(static_cast<float>(y)));
	}
	if (event->GetEventType() != TInputInterface::EVENT_AXIS_ABSOLUTE)
		return false;
	const int y = scale(static_cast<float>(event->GetMagnitudeInt(1))); // -1, 0 or 1 for a stick, as in the original
	if (event->IsMagnitudeFloat())
		return SetPointerPosition(m_iPointerX + scale(event->GetMagnitudeFloat(0)), m_iPointerY + y);
	return SetPointerPosition(scale(static_cast<float>(event->GetMagnitudeInt(0))), y);
}

bool TGUIScreen::RefreshPointerPosition(TGUIWidget* widget, int x, int y)
{
	if (m_pPointerGrabWidget != nullptr)
	{
		if (widget != m_pWidgetUnderPointer)
		{
			if (widget == m_pPointerGrabWidget)
				m_pPointerGrabWidget->OnPointerEnter();
			else if (m_pWidgetUnderPointer == m_pPointerGrabWidget)
				m_pPointerGrabWidget->OnPointerExit();
			TGUIRolloverEvent event{m_pWidgetUnderPointer, widget};
			m_pWidgetUnderPointer = widget;
			m_oRolloverEmitter.Throw(&event);
		}
		if (m_pPointerGrabWidget != nullptr) // the original doesn't check whether a listener released it
		{
			m_pPointerGrabWidget->TransformDeviceToWidget(m_iPointerX, m_iPointerY, x, y);
			m_pPointerGrabWidget->OnPointerMove(x, y);
		}
		return true;
	}

	const TGUIWidget* const focusGrab = GetFocusGrabWidget();
	if (focusGrab != nullptr && !focusGrab->IsAncestorOf(widget))
		widget = this;
	if (widget != m_pWidgetUnderPointer)
	{
		WalkUpDownTree(m_pWidgetUnderPointer, widget, pointer_out_callback, pointer_in_callback);
		TGUIRolloverEvent event{m_pWidgetUnderPointer, widget};
		m_pWidgetUnderPointer = widget;
		m_oRolloverEmitter.Throw(&event);
	}
	for (TGUIWidget* under = m_pWidgetUnderPointer; under != nullptr; under = under->GetParentWidget())
	{
		if (under->OnPointerMove(x, y))
			return true;
		x += under->GetXPos();
		y += under->GetYPos();
	}
	return false;
}

void TGUIScreen::ApplyPointerAccel(int& x, int& y)
{
	x = Accelerate(x, m_iPointerAccelThreshold, m_ePointerAccel);
	y = Accelerate(y, m_iPointerAccelThreshold, m_ePointerAccel);
}

void TGUIScreen::SetPointerSpeed(float speed)
{
	m_fPointerSpeed = speed;
}

void TGUIScreen::SetPointerAccel(int threshold, int, int accel)
{
	m_iPointerAccelThreshold = threshold;
	m_iPointerAccelThreshold2 = threshold;
	m_ePointerAccel = accel;
}

bool TGUIScreen::IsPointerVisible() const
{
	return m_bPointerVisible;
}

void TGUIScreen::SetPointerVisible(bool visible)
{
	m_bPointerVisible = visible;
}

void TGUIScreen::SetPointerImage(TGUITextureSection* image, int hotSpotX, int hotSpotY)
{
	m_pPointerImage = image;
	m_iPointerHotSpotX = hotSpotX;
	m_iPointerHotSpotY = hotSpotY;
}

void TGUIScreen::pointer_in_callback(TGUIWidget* widget)
{
	widget->OnPointerEnter();
}

void TGUIScreen::pointer_out_callback(TGUIWidget* widget)
{
	widget->OnPointerExit();
}

} // namespace Toshi
