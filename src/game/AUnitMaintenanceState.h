#pragma once

#include "game/AFollowState.h"
#include "game/AMessagePopupState.h"
#include "game/DeclareClass.h"

class AUnitDialog;

// The player repairs, cleans or removes the selected building (SimJP.exe).
class AUnitMaintenanceState : public AFollowState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AUnitMaintenanceState(Toshi::TManagedPtr<AUnitProxy> unit);
	~AUnitMaintenanceState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override; // ends if the unit is gone
	void OnDeactivate() override;

	static bool TSTDCALL OnDemolishResponse(AUnitMaintenanceState* state, AMessagePopupState* popup,
	                                        AMessagePopupState::ResponseEvent* event);

private:
	AUnitDialog* m_pDialog;
	Toshi::TListener<AUnitMaintenanceState, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oPopupListener;
};

JPOG_ASSERT_SIZE(AUnitMaintenanceState, 0x84);
