#pragma once

#include "pguicore/PGUIPanel.h"

// Two widgets on top of each other, with a bar between them (PGUICore.dll).
class PGUIHorizontalSplit : public PGUIPanel
{
	PGUI_DECLARE_WIDGET(PGUIHorizontalSplit)

public:
	PGUIHorizontalSplit* Clone() const override;
	void Pack() override;
	void Layout(short width, short height) override;

	Toshi::TGUIWidget* GetTopWidget() const; // null if it isn't there
	Toshi::TGUIWidget* GetBottomWidget() const;

	// The parts of the space left that the widgets get. If both are 0 they get half of it each.
	PGUI_DECLARE_PROPERTY(stretchtop)
	PGUI_DECLARE_PROPERTY(stretchbottom)

private:
	float m_fStretchTop = 0.0f;
	float m_fStretchBottom = 0.0f;
};

JPOG_ASSERT_SIZE(PGUIHorizontalSplit, 0x94);
