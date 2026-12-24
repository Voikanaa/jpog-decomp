#pragma once

#include "pguicore/PGUIButton.h"

// A button that stays on until it is pressed again, with an icon on either side (PGUICore.dll).
class PGUIToggleButton : public PGUIButton
{
	PGUI_DECLARE_WIDGET(PGUIToggleButton)

public:
	static constexpr unsigned int STATE_TOGGLED = 0x40; // our name

	PGUIToggleButton* Clone() const override;
	void Pack() override;
	void Layout(short width, short height) override;

protected:
	void DoButtonAction() override;

public:
	void SetToggled(bool toggled);
	bool IsToggled() const;

	PGUI_DECLARE_PROPERTY(test) // always true
};

JPOG_ASSERT_SIZE(PGUIToggleButton, 0x98);
