#include "pguicore/PGUISliderBar.h"

#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/WidgetHelpers.h"
#include "toshi/input/TInputDevice.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr const char* CLASS_NAME = "PGUISliderBar";
constexpr float REPEAT_DELAY = 0.5f;
constexpr float REPEAT_INTERVAL = 0.2f;

enum Part : int
{
	PART_BACKGROUND,
	PART_TRACK,
	PART_TRACK_BEFORE, // the part of the track before the knob
	PART_TRACK_AFTER,
	PART_ICON_BEFORE, // decreases the value
	PART_ICON_AFTER,  // increases it
	PART_KNOB,
	PART_KNOB_LABEL,
	PART_TRACK_LABEL,
	PART_LABEL_BEFORE,
	PART_LABEL_AFTER,
	PART_FOREGROUND,
};

// How far the knob is from the start of its way.
int GetKnobOffset(float value, float minimum, float maximum, int length)
{
	if (maximum == minimum)
		return -1; // what the original gets from dividing by zero
	return static_cast<int>((value - minimum) * (static_cast<float>(length) / (maximum - minimum)));
}

// Where the knob is on its way, from 0 to 1, for the pointer's place.
float GetKnobRatio(int offset, int length)
{
	if (length == 0)
		return 0.0f; // the original gets a value that isn't a number
	return static_cast<float>(std::min(std::max(offset, 0), length)) / static_cast<float>(length);
}

void StartRepeat(TInputInterface::InputEvent* event)
{
	event->GetSource()->StartRepeat(event->GetDoodad(), REPEAT_DELAY, REPEAT_INTERVAL);
}

} // namespace

PGUI_DEFINE_WIDGET(PGUISliderBar, TGUIWidget)

void PGUISliderBar::InitialiseStatic()
{
	using This = PGUISliderBar;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, TGUIWidget::ms_oPropertySet);
	properties.Add("valuemin", &This::Set_valuemin_property, &This::Get_valuemin_property, PPropertyValue::TYPE_FLOAT);
	properties.Add("valuemax", &This::Set_valuemax_property, &This::Get_valuemax_property, PPropertyValue::TYPE_FLOAT);
	properties.Add("valuecurr", &This::Set_valuecurr_property, &This::Get_valuecurr_property,
	               PPropertyValue::TYPE_FLOAT);
	properties.Add("valuestep", &This::Set_valuestep_property, &This::Get_valuestep_property,
	               PPropertyValue::TYPE_FLOAT);
	properties.AddEnum("orientation", &This::Set_orientation_property, &This::Get_orientation_property,
	                   {ms_paOrientationNames, 2});
	ms_widget_info =
	    RegisterWidgetClass(CLASS_NAME, "Slider Bar", ms_oPropertySetOrdered, TGUIWidget::ms_widget_info, true, 0,
	                        {"background", "track", "pretrack", "posttrack", "preicon", "posticon", "knob", "knoblabel",
	                         "tracklabel", "prelabel", "postlabel", "foreground"},
	                        {{"Dragging", STATE_DRAGGING},
	                         {"Incrementing", STATE_INCREMENTING},
	                         {"Decrementing", STATE_DECREMENTING},
	                         {"CanIncrement", STATE_CAN_INCREMENT},
	                         {"CanDecrement", STATE_CAN_DECREMENT}});
}

PGUISliderBar::PGUISliderBar() : m_oValueEmitter(this)
{
	m_pWidgetInfo = ms_widget_info;
}

PGUISliderBar::PGUISliderBar(const PGUISliderBar& other)
    : TGUIWidget(other), m_oValueEmitter(this), m_fMinimum(other.m_fMinimum), m_fMaximum(other.m_fMaximum),
      m_fValue(other.m_fValue), m_fStep(other.m_fStep), m_eOrientation(other.m_eOrientation)
{
}

PGUISliderBar* PGUISliderBar::Clone() const
{
	return new PGUISliderBar(*this);
}

bool PGUISliderBar::AcceptsFocus() const
{
	return true;
}

bool PGUISliderBar::OnButtonPress(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonPress(event, action))
		return true;

	const auto startIncrementing = [&]
	{
		PlayWidgetSound(*this, CLASS_NAME, m_fMaximum <= m_fValue ? "increment_fail" : "increment");
		m_iDoodad = event->GetDoodad();
		SetIncrementing(true);
		SetCurrentValue(m_fValue + m_fStep);
	};
	const auto startDecrementing = [&]
	{
		PlayWidgetSound(*this, CLASS_NAME, m_fValue <= m_fMinimum ? "decrement_fail" : "decrement");
		m_iDoodad = event->GetDoodad();
		SetDecrementing(true);
		SetCurrentValue(m_fValue - m_fStep);
	};

	const bool isVertical = m_eOrientation == ORIENTATION_VERTICAL;
	if ((action & (isVertical ? ACTION_UP : ACTION_RIGHT)) != 0 && !IsDecrementing())
	{
		startIncrementing();
		GetScreen()->GrabFocus(this);
		StartRepeat(event);
		ThrowValueChange();
		return true;
	}
	if ((action & (isVertical ? ACTION_DOWN : ACTION_LEFT)) != 0 && !IsIncrementing())
	{
		startDecrementing();
		GetScreen()->GrabFocus(this);
		StartRepeat(event);
		ThrowValueChange();
		return true;
	}
	if ((action & ACTION_POINTER) == 0)
		return false;

	int x = 0;
	int y = 0;
	TransformDeviceToWidget(GetScreen()->GetPointerPositionX(), GetScreen()->GetPointerPositionY(), x, y);
	const TGUIRectangle& knob = m_aComponentCaches[PART_KNOB].GetBBox();
	const TGUIRectangle& track = m_aComponentCaches[PART_TRACK].GetBBox();
	if (Contains(knob, x, y))
	{
		PlayWidgetSound(*this, CLASS_NAME, "knobdown");
		m_iDoodad = event->GetDoodad();
		SetDragging(true);
		m_iDragX = x - knob.iX - knob.iWidth / 2;
		m_iDragY = y - knob.iY - knob.iHeight / 2;
		GetScreen()->GrabPointer(this);
	}
	else if (Contains(m_aComponentCaches[PART_ICON_AFTER].GetBBox(), x, y))
	{
		startIncrementing();
		GetScreen()->GrabPointer(this);
		StartRepeat(event);
		ThrowValueChange();
	}
	else if (Contains(m_aComponentCaches[PART_ICON_BEFORE].GetBBox(), x, y))
	{
		startDecrementing();
		GetScreen()->GrabPointer(this);
		StartRepeat(event);
		ThrowValueChange();
	}
	else if (m_pStyle->GetRootComponent(PART_KNOB).GetStates().Count() > 0 && Contains(track, x, y))
	{
		// In a vertical slider this goes from the top, although the knob goes from the bottom, as in the original.
		const float ratio = isVertical ? static_cast<float>(y - track.iY) / static_cast<float>(track.iHeight)
		                               : static_cast<float>(x - track.iX) / static_cast<float>(track.iWidth);
		const float value = (m_fMaximum - m_fMinimum) * ratio + m_fMinimum;
		if (value != m_fValue)
		{
			PlayWidgetSound(*this, CLASS_NAME, m_fValue <= value ? "increment" : "decrement");
			SetCurrentValue(value);
		}
		ThrowValueChange();
	}
	return true;
}

bool PGUISliderBar::OnButtonRepeat(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonRepeat(event, action))
		return true;
	if (event->GetDoodad() != m_iDoodad || (!IsIncrementing() && !IsDecrementing()))
		return false;
	const bool isIncrementing = IsIncrementing();
	if ((action & ACTION_POINTER) != 0)
	{
		int x = 0;
		int y = 0;
		TransformDeviceToWidget(GetScreen()->GetPointerPositionX(), GetScreen()->GetPointerPositionY(), x, y);
		if (!Contains(m_aComponentCaches[isIncrementing ? PART_ICON_AFTER : PART_ICON_BEFORE].GetBBox(), x, y))
			return true;
	}
	// Quirk `slider-sounds`: the original has the sounds the wrong way round here.
	if (isIncrementing ? m_fMaximum <= m_fValue : m_fValue <= m_fMinimum)
	{
		PlayWidgetSound(*this, CLASS_NAME, isIncrementing ? "decrement_fail" : "increment_fail");
		event->GetSource()->StopRepeat(event->GetDoodad());
	}
	else
		PlayWidgetSound(*this, CLASS_NAME, isIncrementing ? "decrement" : "increment");
	SetCurrentValue(isIncrementing ? m_fValue + m_fStep : m_fValue - m_fStep);
	ThrowValueChange();
	return true;
}

bool PGUISliderBar::OnButtonRelease(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonRelease(event, action))
		return true;
	if ((action & ACTION_POINTER) != 0)
	{
		SetDragging(false);
		SetIncrementing(false);
		SetDecrementing(false);
		GetScreen()->ReleasePointer(this);
		PlayWidgetSound(*this, CLASS_NAME, "knobup");
		return true;
	}
	if (event->GetDoodad() != m_iDoodad)
		return false;
	if (IsIncrementing())
	{
		GetScreen()->ReleaseFocus(this);
		SetIncrementing(false);
		return true;
	}
	if (IsDecrementing())
	{
		GetScreen()->ReleaseFocus(this);
		SetDecrementing(false);
		return true;
	}
	return false;
}

bool PGUISliderBar::OnPointerMove(int x, int y)
{
	if (!IsDragging())
		return true;
	const TGUIRectangle& knob = m_aComponentCaches[PART_KNOB].GetBBox();
	const TGUIRectangle& track = m_aComponentCaches[PART_TRACK].GetBBox();
	const float range = m_fMaximum - m_fMinimum;
	if (m_eOrientation == ORIENTATION_VERTICAL)
	{
		const int offset = y - m_iDragY - (knob.iHeight / 2 + track.iY);
		m_fValue = m_fMaximum - range * GetKnobRatio(offset, track.iHeight - knob.iHeight);
	}
	else
	{
		const int offset = x - m_iDragX - (knob.iWidth / 2 + track.iX);
		m_fValue = range * GetKnobRatio(offset, track.iWidth - knob.iWidth) + m_fMinimum;
	}
	UpdateKnob();
	ThrowValueChange();
	return true;
}

void PGUISliderBar::NotifyFocusLost(TGUIWidget* to, TGUIWidget* from)
{
	SetIncrementing(false);
	SetDecrementing(false);
	SetDragging(false);
	TGUIWidget::NotifyFocusLost(to, from);
}

void PGUISliderBar::Pack()
{
	PackComponents(); // and doesn't validate it
}

void PGUISliderBar::Layout(short, short)
{
	m_bLayoutValid = true;
	if (IsFixedSize(*this))
		return;
	ContentSize size(0, 0);
	LayoutComponents(size.m_iWidth, size.m_iHeight);
	size.Apply(*this);
}

void PGUISliderBar::PackComponents()
{
	if (m_pStyle == nullptr)
		return;
	const int width = m_iWidth;
	const int height = m_iHeight;
	int knobWidth = 0;
	int knobHeight = 0;
	int iconWidth = 0;
	int iconHeight = 0;
	m_pStyle->GetComponentPreferredSize(PART_KNOB, m_aParameters.get(), knobWidth, knobHeight);
	if (m_eOrientation == ORIENTATION_HORIZONTAL)
	{
		int start = 0;
		int end = width;
		if (m_pStyle->GetComponentPreferredSize(PART_ICON_BEFORE, m_aParameters.get(), iconWidth, iconHeight))
		{
			SetComponentBBox(PART_ICON_BEFORE, 0, 0, iconWidth, height);
			start = iconWidth;
		}
		if (m_pStyle->GetComponentPreferredSize(PART_ICON_AFTER, m_aParameters.get(), iconWidth, iconHeight))
		{
			SetComponentBBox(PART_ICON_AFTER, width - iconWidth, 0, iconWidth, height);
			end = width - iconWidth;
		}
		const int middle =
		    knobWidth / 2 + start + GetKnobOffset(m_fValue, m_fMinimum, m_fMaximum, end - (knobWidth + start));
		SetComponentBBox(PART_TRACK, start, 0, end - start, height);
		SetComponentBBox(PART_BACKGROUND, 0, 0, width, height);
		SetComponentBBox(PART_KNOB, middle - knobWidth / 2, (height - knobHeight) / 2, knobWidth, knobHeight);
		SetComponentBBox(PART_TRACK_BEFORE, start, 0, middle - start, height);
		SetComponentBBox(PART_TRACK_AFTER, middle, 0, end - middle, height);
		SetComponentBBox(PART_FOREGROUND, 0, 0, width, height);
	}
	else if (m_eOrientation == ORIENTATION_VERTICAL)
	{
		int start = 0;
		int end = height;
		if (m_pStyle->GetComponentPreferredSize(PART_ICON_BEFORE, m_aParameters.get(), iconWidth, iconHeight))
		{
			SetComponentBBox(PART_ICON_BEFORE, (width - iconWidth) / 2, height - iconHeight, width, iconHeight);
			end = height - iconHeight;
		}
		if (m_pStyle->GetComponentPreferredSize(PART_ICON_AFTER, m_aParameters.get(), iconWidth, iconHeight))
		{
			SetComponentBBox(PART_ICON_AFTER, (width - iconWidth) / 2, 0, width, iconHeight);
			start = iconHeight;
		}
		const int middle =
		    end - knobHeight / 2 - GetKnobOffset(m_fValue, m_fMinimum, m_fMaximum, end - knobHeight - start);
		SetComponentBBox(PART_TRACK, 0, start, width, end - start);
		SetComponentBBox(PART_BACKGROUND, 0, 0, width, height);
		SetComponentBBox(PART_KNOB, (width - knobWidth) / 2, middle - knobHeight / 2, knobWidth, knobHeight);
		SetComponentBBox(PART_TRACK_BEFORE, 0, middle, width, end - middle);
		SetComponentBBox(PART_TRACK_AFTER, 0, start, width, middle - start);
		SetComponentBBox(PART_FOREGROUND, 0, 0, width, height);
	}
}

void PGUISliderBar::UpdateKnob()
{
	if (m_pStyle == nullptr)
		return;
	SetCanDecrement(m_fValue > m_fMinimum);
	SetCanIncrement(m_fValue < m_fMaximum);
	int knobWidth = 0;
	int knobHeight = 0;
	int iconWidth = 0;
	int iconHeight = 0;
	const auto modify = [this](Part part) -> TGUIRectangle&
	{ return m_aComponentCaches[static_cast<std::size_t>(part)].ModifyBBox(nullptr); };
	m_pStyle->GetComponentPreferredSize(PART_KNOB, m_aParameters.get(), knobWidth, knobHeight);
	if (m_eOrientation == ORIENTATION_HORIZONTAL)
	{
		int start = 0;
		int end = m_iWidth;
		if (m_pStyle->GetComponentPreferredSize(PART_ICON_BEFORE, m_aParameters.get(), iconWidth, iconHeight))
			start = iconWidth;
		if (m_pStyle->GetComponentPreferredSize(PART_ICON_AFTER, m_aParameters.get(), iconWidth, iconHeight))
			end = m_iWidth - iconWidth;
		const int middle =
		    knobWidth / 2 + start + GetKnobOffset(m_fValue, m_fMinimum, m_fMaximum, end - (knobWidth + start));
		modify(PART_TRACK_BEFORE).iWidth = middle - start;
		TGUIRectangle& after = modify(PART_TRACK_AFTER);
		after.iX = middle;
		after.iWidth = end - middle;
		modify(PART_KNOB).iX = middle - knobWidth / 2;
	}
	else if (m_eOrientation == ORIENTATION_VERTICAL)
	{
		int start = 0;
		int end = m_iHeight;
		// Quirk `slider-icons`: the original takes the icons the other way round than in PackComponents.
		if (m_pStyle->GetComponentPreferredSize(PART_ICON_BEFORE, m_aParameters.get(), iconWidth, iconHeight))
			start = iconHeight;
		if (m_pStyle->GetComponentPreferredSize(PART_ICON_AFTER, m_aParameters.get(), iconWidth, iconHeight))
			end = m_iHeight - iconHeight;
		const int middle =
		    end - knobHeight / 2 - GetKnobOffset(m_fValue, m_fMinimum, m_fMaximum, end - (start + knobHeight));
		modify(PART_TRACK_AFTER).iHeight = middle - start;
		TGUIRectangle& before = modify(PART_TRACK_BEFORE);
		before.iY = middle;
		before.iHeight = end - middle;
		modify(PART_KNOB).iY = middle - knobHeight / 2;
	}
}

void PGUISliderBar::LayoutComponents(int& width, int& height)
{
	width = 0;
	height = 0;
	if (m_pStyle == nullptr)
		return;
	// Along the slider and across it.
	int length = 0;
	int breadth = 0;
	const bool isHorizontal = m_eOrientation == ORIENTATION_HORIZONTAL;
	int partLength = 0;
	const auto measure = [&](Part part)
	{
		int partWidth = 0;
		int partHeight = 0;
		if (!m_pStyle->GetComponentPreferredSize(part, m_aParameters.get(), partWidth, partHeight))
			return false;
		partLength = isHorizontal ? partWidth : partHeight;
		breadth = std::max(breadth, isHorizontal ? partHeight : partWidth);
		return true;
	};
	if (measure(PART_TRACK))
		length += std::max(partLength, 0);
	for (const Part icon : {PART_ICON_BEFORE, PART_ICON_AFTER})
		if (measure(icon))
			length += partLength;
	for (const Part area : {PART_BACKGROUND, PART_FOREGROUND})
		if (measure(area))
			length = std::max(length, partLength);
	if (measure(PART_KNOB))
		length = std::max(length, partLength * 3);
	width = isHorizontal ? length : breadth;
	height = isHorizontal ? breadth : length;
}

void PGUISliderBar::ThrowValueChange()
{
	TGUIValueChangeEvent value(m_fValue);
	m_oValueEmitter.Throw(&value);
}

void PGUISliderBar::SetStepValue(float step)
{
	m_fStep = step > 0.0f ? step : 0.0f;
}

void PGUISliderBar::SetMaximumValue(float maximum)
{
	m_fMaximum = maximum >= m_fMinimum ? maximum : m_fMinimum;
	m_fValue = m_fValue <= m_fMaximum ? m_fValue : m_fMaximum;
	UpdateKnob();
}

void PGUISliderBar::SetMinimumValue(float minimum)
{
	m_fMinimum = minimum <= m_fMaximum ? minimum : m_fMaximum;
	m_fValue = m_fValue >= m_fMinimum ? m_fValue : m_fMinimum;
	UpdateKnob();
}

void PGUISliderBar::SetCurrentValue(float value)
{
	const float limited = value < m_fMaximum ? value : m_fMaximum;
	m_fValue = limited > m_fMinimum ? limited : m_fMinimum;
	UpdateKnob();
}

void PGUISliderBar::SetRange(float minimum, float maximum)
{
	m_fMinimum = minimum;
	m_fMaximum = maximum > minimum ? maximum : minimum;
	SetCurrentValue(m_fValue);
}

float PGUISliderBar::GetStepValue() const
{
	return m_fStep;
}

float PGUISliderBar::GetMaximumValue() const
{
	return m_fMaximum;
}

float PGUISliderBar::GetMinimumValue() const
{
	return m_fMinimum;
}

float PGUISliderBar::GetCurrentValue() const
{
	return m_fValue;
}

void PGUISliderBar::SetOrientation(int orientation)
{
	if (orientation == ORIENTATION_HORIZONTAL || orientation == ORIENTATION_VERTICAL)
		m_eOrientation = static_cast<Orientation>(orientation);
}

void PGUISliderBar::SetOrientation(Orientation orientation)
{
	m_eOrientation = orientation;
}

void PGUISliderBar::SetCanIncrement(bool canIncrement)
{
	SetState(STATE_CAN_INCREMENT, canIncrement);
}

void PGUISliderBar::SetCanDecrement(bool canDecrement)
{
	SetState(STATE_CAN_DECREMENT, canDecrement);
}

void PGUISliderBar::SetIncrementing(bool incrementing)
{
	SetState(STATE_INCREMENTING, incrementing);
}

void PGUISliderBar::SetDecrementing(bool decrementing)
{
	SetState(STATE_DECREMENTING, decrementing);
}

void PGUISliderBar::SetDragging(bool dragging)
{
	SetState(STATE_DRAGGING, dragging);
}

bool PGUISliderBar::IsCanIncrement() const
{
	return IsState(STATE_CAN_INCREMENT);
}

bool PGUISliderBar::IsCanDecrement() const
{
	return IsState(STATE_CAN_DECREMENT);
}

bool PGUISliderBar::IsIncrementing() const
{
	return IsState(STATE_INCREMENTING);
}

bool PGUISliderBar::IsDecrementing() const
{
	return IsState(STATE_DECREMENTING);
}

bool PGUISliderBar::IsDragging() const
{
	return IsState(STATE_DRAGGING);
}

PGUI_DEFINE_PROPERTY_WITH_SETTER(PGUISliderBar, valuemin, m_fMinimum, SetMinimumValue)
PGUI_DEFINE_PROPERTY_WITH_SETTER(PGUISliderBar, valuemax, m_fMaximum, SetMaximumValue)
PGUI_DEFINE_PROPERTY_WITH_SETTER(PGUISliderBar, valuecurr, m_fValue, SetCurrentValue)
PGUI_DEFINE_PROPERTY_WITH_SETTER(PGUISliderBar, valuestep, m_fStep, SetStepValue)
PGUI_DEFINE_PROPERTY_IN_RANGE(PGUISliderBar, orientation, m_eOrientation, ORIENTATION_HORIZONTAL, ORIENTATION_VERTICAL)
