#pragma once

#include "pguicore/PGUIClass.h"
#include "toshi/gui/TGUIActionEvent.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TEvent.h"

// What the player can press (PGUICore.dll).
class PGUIButton : public Toshi::TGUIWidget
{
	PGUI_DECLARE_WIDGET(PGUIButton)

public:
	static constexpr unsigned int STATE_PRESSED = 0x20; // our name

	bool AcceptsFocus() const override;
	bool OnButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRelease(Toshi::TInputInterface::InputEvent* event, int action) override;

protected:
	virtual void DoButtonAction() = 0;

public:
	void SetPressed(bool pressed);
	bool IsPressed() const;
	// Throws when the player presses the button. The original has it inline only.
	Toshi::TEmitter<PGUIButton, Toshi::TGUIActionEvent>* GetActionEmitter() { return &m_oActionEmitter; }

protected:
	Toshi::TEmitter<PGUIButton, Toshi::TGUIActionEvent> m_oActionEmitter;
};

JPOG_ASSERT_SIZE(PGUIButton, 0x98);
