#pragma once

#include "pguicore/PGUIClass.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TEvent.h"

namespace Toshi
{

// Thrown when the player moves a slider: its value.
class TGUIValueChangeEvent : public PPropertyValue
{
public:
	using PPropertyValue::PPropertyValue;
};

} // namespace Toshi

// Sets a number, with a knob on a track and a button at either end (PGUICore.dll).
class PGUISliderBar : public Toshi::TGUIWidget
{
	PGUI_DECLARE_WIDGET(PGUISliderBar)

public:
	enum State : unsigned int // our name
	{
		STATE_DRAGGING = 0x20,
		STATE_INCREMENTING = 0x40,
		STATE_DECREMENTING = 0x80,
		STATE_CAN_INCREMENT = 0x100,
		STATE_CAN_DECREMENT = 0x200,
	};

	PGUISliderBar* Clone() const override;
	bool AcceptsFocus() const override;
	bool OnButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRepeat(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRelease(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnPointerMove(int x, int y) override;
	void Pack() override;
	void Layout(short width, short height) override;

protected:
	void NotifyFocusLost(Toshi::TGUIWidget* to, Toshi::TGUIWidget* from) override;

public:
	// The value stays in the range.
	void SetStepValue(float step);
	void SetMaximumValue(float maximum);
	void SetMinimumValue(float minimum);
	void SetCurrentValue(float value);
	void SetRange(float minimum, float maximum);
	float GetStepValue() const;
	float GetMaximumValue() const;
	float GetMinimumValue() const;
	float GetCurrentValue() const;
	void SetOrientation(int orientation);
	void SetOrientation(Orientation orientation);

	void SetCanIncrement(bool canIncrement);
	void SetCanDecrement(bool canDecrement);
	void SetIncrementing(bool incrementing);
	void SetDecrementing(bool decrementing);
	void SetDragging(bool dragging);
	bool IsCanIncrement() const;
	bool IsCanDecrement() const;
	bool IsIncrementing() const;
	bool IsDecrementing() const;
	bool IsDragging() const;

	// Throws the new value when the player changes it. The original has it inline only.
	Toshi::TEmitter<PGUISliderBar, Toshi::TGUIValueChangeEvent>* GetValueEmitter() { return &m_oValueEmitter; }

	PGUI_DECLARE_PROPERTY(valuemin)
	PGUI_DECLARE_PROPERTY(valuemax)
	PGUI_DECLARE_PROPERTY(valuecurr)
	PGUI_DECLARE_PROPERTY(valuestep)
	PGUI_DECLARE_PROPERTY(orientation)

protected:
	void PackComponents();
	void LayoutComponents(int& width, int& height);
	void UpdateKnob(); // after a change of the value or the range
	void ThrowValueChange();

private:
	Toshi::TEmitter<PGUISliderBar, Toshi::TGUIValueChangeEvent> m_oValueEmitter;
	int m_iDragX = 0; // where the pointer holds the knob, from its middle
	int m_iDragY = 0;
	float m_fMinimum = 0.0f;
	float m_fMaximum = 10.0f;
	float m_fValue = 5.0f;
	float m_fStep = 1.0f;
	Orientation m_eOrientation = ORIENTATION_HORIZONTAL;
	int m_iDoodad = 0; // the button that changes the value; the original leaves it undefined
};

JPOG_ASSERT_SIZE(PGUISliderBar, 0xB8);
