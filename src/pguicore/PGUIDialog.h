#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIWidget.h"

// A dialog of the `.gui` files (PGUICore.dll). Declaration only; the GUI interface creates them.
class PGUIDialog : public Toshi::TGUIWindow
{
public:
	Toshi::TClass& GetClass() const override;

	TIMPORT_DATA static Toshi::TClass m_sClass;

private:
	unsigned char m_aUnknownA4[0xC];
};

JPOG_ASSERT_SIZE(PGUIDialog, 0xB0);
