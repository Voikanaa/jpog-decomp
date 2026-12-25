#pragma once

#include "common/layout.h"
#include "game/AFollowState.h"

class AUnitStaff;

// The player steers a vehicle (SimJP.exe): the camera follows it, but can only turn a little to the sides.
class ADriveVehicleState : public AFollowState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit ADriveVehicleState(Toshi::TManagedPtr<AUnitProxy> vehicle);
	~ADriveVehicleState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override; // leaves the state if the vehicle can't be steered now
	void OnDeactivate() override;

protected:
	AUnitStaff* GetVehicle();

private:
	AUnitStaff* m_pVehicle;
};

JPOG_ASSERT_SIZE(ADriveVehicleState, 0x70);
