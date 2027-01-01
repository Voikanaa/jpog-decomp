#pragma once

#include "game/AJeepsLeftHUDElement.h"
#include "game/AMessagePopupState.h"
#include "game/AMiniGameState.h"

class AUnitVehicle;

// The player drives a car of a safari, takes photos and rescues visitors (SimJP.exe).
class AMiniSafariState : public AMiniGameState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum Flag : unsigned short // of the parameter "SafariFlag" in the missions' scripts; our names
	{
		FLAG_ENDLESS = 0x1, // the battery stays full, and the commands are only those of all mini games
		FLAG_PHOTO_SCORES = 0x2,
		FLAG_NO_PHOTOS = 0x4,
		FLAG_CAN_RESCUE = 0x8,
		FLAG_CAN_SHOOT = 0x10, // instead of the photos
		FLAG_CANNOT_LEAVE = 0x20,
		FLAG_HIDE_DEPOT = 0x40, // on the radar
		FLAG_JEEPS_LEFT = 0x80,
		FLAG_ASKS = 0x100 // whether the player wants to leave the car
	};

	explicit AMiniSafariState(Toshi::TManagedPtr<AUnitProxy> owner);
	explicit AMiniSafariState(AUnit* owner);
	~AMiniSafariState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	// Also "SafariFlag", "JeepNotThreat" (dinosaurs don't fear the car), "JeepsMax" and "JeepsRemaining".
	AParam SetMiniGameParam(const Toshi::TCString& name, const AParams& arguments, AParams& variables) override;

	void CheatEnableShootMode(const bool& isEnabled);

protected:
	bool ProcessInput_UserDriveVehicle(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool IsValidTarget(AUnit* unit) const override;
	void UpdateShootStateContextButtons();

private:
	void SetState_Shoot() override;
	void ClearState_Shoot() override;
	void SetState_UserDriveVehicle() override;
	void ClearState_UserDriveVehicle() override;
	void SetState_TakePhoto() override;
	void ClearState_TakePhoto() override;
	void UpdateRadar() override;

	bool IsFlagged(const unsigned short& flag);
	void SetFlag(const unsigned short& flag, bool isSet);
	bool IsJeepStationary();
	void HideAllHUDElements();
	void ResetScenarioScoreHUD();
	void UpdateScenarioScoreHUD();
	void SetCameraToReverseAngle(const Toshi::TInputInterface::EventType& type);
	void ProcessRescueCommand(); // visitors around the car get in
	void ReturnToGame();         // the car is selected; deletes this state
	bool PushOutOfGeometry();    // moves the car out of buildings; whether it did
	bool FindEmptyUISquare(const Toshi::TVector3& position, unsigned int& x, unsigned int& z);
	AUnitVehicle& GetCar() const; // our name

	static bool TSTDCALL OnAbandonMessage(AMiniSafariState* state, AMessagePopupState* popup,
	                                      AMessagePopupState::ResponseEvent* event);

	static float sm_fVisitorsRescueRange;
	static const Toshi::TCString sm_sFlags;
	static const Toshi::TCString sm_sCameraLocatorName;

	// What the HUD shows; our names.
	int m_iPhotoScore = -1;
	int m_iPenalty = -1;
	int m_iScoreNeeded = -1;
	int m_iPhotosLeft = -1;
	unsigned short m_uiFlags = 0;
	AJeepsLeftHUDElement m_oJeepsLeftHud;
	Toshi::TListener<AMiniSafariState, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oAbandonListener;
};
