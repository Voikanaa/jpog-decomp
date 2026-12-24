#pragma once

#include "pguicore/PGUIMenuDialog.h"

// A menu whose items are around an ellipse, for the sticks of a controller (PGUICore.dll). Its "_MenuBucket" has a
// PGUIDiscLayout.
class PGUIDiscMenuDialog : public PGUIMenuDialog
{
	PGUI_DECLARE_WIDGET(PGUIDiscMenuDialog)

public:
	PGUIDiscMenuDialog* Clone() const override;
	bool OnButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRelease(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnAxisMove(Toshi::TInputInterface::InputEvent* event, int action) override;
	void Pack() override;
	void Layout(short width, short height) override;
	void UpdatePosition(int& x, int& y) override; // here the middle of the menu

protected:
	void UpdateSelection() override;

private:
	int m_iUnused = 0; // always 0
};

JPOG_ASSERT_SIZE(PGUIDiscMenuDialog, 0xF8);
