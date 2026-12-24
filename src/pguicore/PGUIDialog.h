#pragma once

#include "pguicore/PGUIClass.h"
#include "toshi/gui/TGUIWindow.h"

// A window with other widgets (PGUICore.dll).
class PGUIDialog : public Toshi::TGUIWindow
{
	PGUI_DECLARE_WIDGET(PGUIDialog)

public:
	PGUIDialog* Clone() const override;
	bool AllowsChildren() const override;

protected:
	bool OnButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRelease(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnPointerMove(int x, int y) override;

public:
	void Pack() override;
	void Layout(short width, short height) override;

private:
	// Dragging, which the original starts but doesn't do anything with.
	bool m_bDragging = false;
	int m_iDragX = 0; // the original leaves these two undefined
	int m_iDragY = 0;
};

JPOG_ASSERT_SIZE(PGUIDialog, 0xB0);
