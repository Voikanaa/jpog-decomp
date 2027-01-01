#pragma once

#include "game/ASecurityCameraState.h"

class ATurretComponent;

// The player aims and fires a turret's gun (SimJP.exe).
class ATurretControlState : public ASecurityCameraState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit ATurretControlState(Toshi::TManagedPtr<AUnitProxy> owner);
	explicit ATurretControlState(AUnit* owner);
	~ATurretControlState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool OnGUIPaint(Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event) override;

protected:
	bool ProcessInput_View(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	void AttachScopeCamera() override;

private:
	ATurretComponent* GetTurret(); // our name

	static float sm_fBlackoutDuration;
	static const Toshi::TCString sm_sCameraLocatorName;

	float m_fTime = 0.0f; // up to the end of the blackout, while the gun comes out
};
