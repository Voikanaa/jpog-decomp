#pragma once

#include "game/AMiniGameState.h"

class ASecurityCameraComponent;

// The player looks through a security camera (SimJP.exe). It goes on looking around by itself.
class ASecurityCameraState : public AMiniGameState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit ASecurityCameraState(Toshi::TManagedPtr<AUnitProxy> owner);
	explicit ASecurityCameraState(AUnit* owner);
	~ASecurityCameraState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool OnGUIPaint(Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event) override;

protected:
	enum CameraViewState : int // our names
	{
		VIEW_PLAYER, // who turns it
		VIEW_AUTOMATIC
	};

	bool ProcessInput_View(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	virtual void AttachScopeCamera();

	bool IsRecordIconOn();
	bool IsCameraViewState(CameraViewState state);
	void SetCameraViewState(CameraViewState state);
	ASecurityCameraComponent* GetCameraComponent();

private:
	void AutomaticCameraControl(float deltaTime);
	void LoadOverlayTextures();
	void ToggleRecordIcon(); // quirk `camera-icon-hidden`: only hides it, and nothing draws it

	static const char* sm_caOverlayTextureNames[];
	static const Toshi::TCString sm_sCameraLocatorName;
	static const float sm_fFilterAlpha;
	static const float sm_fRecordIconFlashInterval;

	ASecurityCameraComponent* m_pCamera;
	CameraViewState m_eViewState = VIEW_AUTOMATIC;
	bool m_bRecordIconOn = false;
	float m_fRecordIconTime = 0.0f;
	Toshi::TGUITextureSection* m_apOverlay[2] = {}; // only the first is drawn
};
