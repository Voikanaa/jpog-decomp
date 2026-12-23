#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TEvent.h"

namespace Toshi
{
class TGUIActionEvent;
}

// The buttons of the `.gui` files (PGUICore.dll). Declarations only; the GUI interface creates
// them.
class PGUIButton : public Toshi::TGUIWidget
{
public:
	// Throws when the button is pressed. The original has no exported getter.
	Toshi::TEmitter<PGUIButton, Toshi::TGUIActionEvent>* GetActionEmitter() { return &m_oActionEmitter; }

	TIMPORT_DATA static Toshi::TClass m_sClass;

private:
	Toshi::TEmitter<PGUIButton, Toshi::TGUIActionEvent> m_oActionEmitter;
};

JPOG_ASSERT_SIZE(PGUIButton, 0x98);

class PGUIPushButton : public PGUIButton
{
public:
	TIMPORT_DATA static Toshi::TClass m_sClass;
};
