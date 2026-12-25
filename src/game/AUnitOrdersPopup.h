#pragma once

#include "common/layout.h"
#include "game/AUnitDialog.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

class AUnitOrder;
class PGUIButton;

// The orders the player can give the selected unit, as buttons (SimJP.exe).
class AUnitOrdersPopup : public AUnitDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitOrdersPopup();
	~AUnitOrdersPopup() override;

	void AttachUnit(Toshi::TManagedPtr<AUnitProxy> unit) override;

	bool OnActionEvent(PGUIButton* button, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnActionEvent(AUnitOrdersPopup* popup, PGUIButton* button, Toshi::TGUIActionEvent* event);

private:
	static constexpr int BUTTON_COUNT = 8;

	int m_iOrderCount = 0;
	const AUnitOrder* m_apOrders[BUTTON_COUNT] = {};
	PGUIButton* m_apButtons[BUTTON_COUNT]; // the dialog owns them
	Toshi::TListener<AUnitOrdersPopup, PGUIButton, Toshi::TGUIActionEvent> m_aoListeners[BUTTON_COUNT];
};

JPOG_ASSERT_SIZE(AUnitOrdersPopup, 0x150);
