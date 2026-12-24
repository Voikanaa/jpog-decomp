#pragma once

#include "pguicore/PGUIButton.h"

// A button with a picture or a text (PGUICore.dll).
class PGUIPushButton : public PGUIButton
{
	PGUI_DECLARE_WIDGET(PGUIPushButton)

public:
	PGUIPushButton* Clone() const override;
	void Pack() override;
	void Layout(short width, short height) override;

protected:
	void DoButtonAction() override;
};

JPOG_ASSERT_SIZE(PGUIPushButton, 0x98);
