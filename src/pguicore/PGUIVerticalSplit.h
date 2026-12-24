#pragma once

#include "pguicore/PGUIPanel.h"

// Two widgets next to each other, with a bar between them (PGUICore.dll).
class PGUIVerticalSplit : public PGUIPanel
{
	PGUI_DECLARE_WIDGET(PGUIVerticalSplit)

public:
	PGUIVerticalSplit* Clone() const override;
	void Pack() override;
	void Layout(short width, short height) override;

	Toshi::TGUIWidget* GetLeftWidget() const; // null if it isn't there
	Toshi::TGUIWidget* GetRightWidget() const;

	// The parts of the space left that the widgets get. If both are 0 they get half of it each.
	PGUI_DECLARE_PROPERTY(stretchleft)
	PGUI_DECLARE_PROPERTY(stretchright)

private:
	float m_fStretchLeft = 0.0f;
	float m_fStretchRight = 0.0f;
};

JPOG_ASSERT_SIZE(PGUIVerticalSplit, 0x94);
