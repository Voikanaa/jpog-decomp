#pragma once

#include "pguicore/PGUIClass.h"
#include "toshi/gui/TGUIWidget.h"

// A text or a picture (PGUICore.dll).
class PGUILabel : public Toshi::TGUIWidget
{
	PGUI_DECLARE_WIDGET(PGUILabel)

public:
	PGUILabel* Clone() const override;
	void Pack() override;
	void Layout(short width, short height) override;
};

JPOG_ASSERT_SIZE(PGUILabel, 0x8C);
