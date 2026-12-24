#pragma once

#include "pguicore/PGUIClass.h"
#include "toshi/gui/TGUIWidget.h"

// A group of widgets (PGUICore.dll).
class PGUIPanel : public Toshi::TGUIWidget
{
	PGUI_DECLARE_WIDGET(PGUIPanel)

public:
	static constexpr unsigned int STATE_EDITING = 0x20; // our name

	PGUIPanel* Clone() const override;
	bool AllowsChildren() const override;
	void Pack() override;
	void Layout(short width, short height) override;

	void SetEditing(bool editing);
	bool IsEditing() const;
};

JPOG_ASSERT_SIZE(PGUIPanel, 0x8C);
