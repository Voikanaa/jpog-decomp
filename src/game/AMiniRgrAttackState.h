#pragma once

#include "game/AAnimParticleLibrary.h"
#include "game/ACameraMove.h"
#include "game/AMiniGameModeHudElement.h"
#include "game/AMiniGameState.h"
#include "game/ANamedAnimation.h"
#include "game/AParticleSystem.h"
#include "game/ARenderer.h"
#include "game/AUnitHelicopterCommon.h"
#include "game/AUnitManager.h"
#include "game/CameraMovePlayer.h"
#include "toshi/kernel/containers/THashMap.h"

#include <memory>

// The player flies a ranger's helicopter, shoots darts and bullets from it, drives dinosaurs away, drops lures and
// rescues visitors (SimJP.exe). The player either flies, or has one of the modes for that.
class AMiniRgrAttackState : public AMiniGameState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AMiniRgrAttackState(AUnit* owner);
	~AMiniRgrAttackState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	AUnitHelicopterCommon* GetCopter() const;

	// How far away a line gets closer to the ground than `height`; -1 if that isn't within the distance.
	static float TSTDCALL CalcTerrainIntersectDist(const Toshi::TVector3& from, const Toshi::TVector3& direction,
	                                               float maxDistance, float height);
	bool ProcessInput_Shoot(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessInput_UserDriveVehicle(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;

protected:
	enum Mode : int // our names
	{
		MODE_NONE,
		MODE_BUSY, // the helicopter does something on its own
		MODE_FLY,
		MODE_SEDATE, // up to MODE_HEAL for shooting
		MODE_RETIRE,
		MODE_VACCINATE,
		MODE_HEAL,
		MODE_RESCUE, // from here on for what the helicopter itself can do
		MODE_MUSTER,
		MODE_LURE_HERBIVORE,
		MODE_LURE_CARNIVORE,
		MODE_COUNT // also stands for any of them
	};
	enum CameraPosition : int // our names
	{
		CAMERA_POS_ABOVE,
		CAMERA_POS_BEHIND,
		CAMERA_POS_SHOOTER,
		CAMERA_POS_RESCUE,
		CAMERA_POS_LURE,   // nothing uses it
		CAMERA_POS_MOVING, // on its way to another one
		CAMERA_POS_OF_MODE
	};
	// Of the parameters "SetSedateFlags" (only the first two) and "SetRetireFlags"; our names.
	enum TargetFlags : unsigned int
	{
		TARGET_CARNIVORES = 0x1,
		TARGET_HERBIVORES = 0x2,
		TARGET_AVOID_BEACONS = 0x4,
		TARGET_POWER_BOXES = 0x8,
		TARGET_HERBIVORES_TOO = 0x10 // can be shot, but aren't marked
	};

	// From the scripts of missions:
	//   SetModeEnable(mode, bool), InitBulletLimit(count), SetMiniGameExitEnable(bool), LockHintMessage(bool),
	//   SetRetireFlags(flags), SetSedateFlags(flags), SetDinoAvoidance(bool), SetMusterArrowTarget(x, y, z),
	//   LinkMusterArea(trigger, type of dinosaur)
	AParam SetMiniGameParam(const Toshi::TCString& name, const AParams& arguments, AParams& variables) override;
	void SetIsScenario(bool isScenario) override;
	void HideHudElements() override;
	void ShowHudElements() override;
	void SetState_Shoot() override;
	void ClearState_Shoot() override;
	void SetState_UserDriveVehicle() override;
	void ClearState_UserDriveVehicle() override;
	void SetWeapon(AShootingUnitComponent::Weapon weapon) override;
	void UpdateRadar() override;
	ARadarHudElement::Target* AddUnitToRadar(AUnit* unit) override;
	bool ShootWeapon() override;
	void LoadNextRound() override;
	void ReloadWeapon() override;
	bool ShotTarget(AUnit* unit, const Toshi::TVector3& position, UnitShotPosition part) override;
	bool ShowShootAimHud(AUnit* unit) override;
	bool CanShootUnit(AUnit* unit) const override;
	void Imp_UpdateTargets() override;
	bool IsValidTarget(AUnit* unit) const override;

	void SetMode(Mode mode, State state, CameraPosition camera); // does nothing if the mode isn't enabled
	void SetModeEnable(Mode mode, bool isEnabled);               // only if the mission allows it
	Mode GetNextMode(int step, bool(TSTDCALL* isWanted)(Mode)) const;
	void UpdateContextButtons();
	bool IsPossibleTarget(AUnit* unit, Mode mode) const;
	void SetSedateFlags(unsigned int flags);
	void SetRetireFlags(unsigned int flags);

private:
	enum LureType : int // our names
	{
		LURE_CARNIVORE,
		LURE_HERBIVORE
	};
	enum Texture : int // our names
	{
		TEXTURE_RADAR_NORTH,
		TEXTURE_BULLETS_SEDATE,
		TEXTURE_BULLETS_RETIRE,
		TEXTURE_BULLETS_VACCINATE,
		TEXTURE_BULLETS_HEAL,
		TEXTURE_LURE_HERBIVORE,
		TEXTURE_LURE_CARNIVORE,
		TEXTURE_COUNT
	};
	static constexpr int NUM_CAMERA_POSITIONS = 6;

	void ShowHintMessage(const Toshi::TLString& text, float seconds) override;
	void HideHintMessage() override;
	virtual bool OnPreRenderEvent(ARenderer* renderer,
	                              ARenderer::PreRenderEvent* event); // moves the ring on the ground
	virtual bool OnCameraUpdate(ACameraMove::DynamicCameraTransition* transition,
	                            ACameraMove::DynamicCameraUpdateEvent* event);
	virtual bool OnCopterMiniGameEvent(AUnitHelicopterCommon* copter, AUnitHelicopterCommon::MiniGameEvent* event);
	static bool TSTDCALL OnPreRenderEventHandler(AMiniRgrAttackState* state, ARenderer* renderer,
	                                             ARenderer::PreRenderEvent* event);
	static bool TSTDCALL OnCameraUpdateHandler(AMiniRgrAttackState* state,
	                                           ACameraMove::DynamicCameraTransition* transition,
	                                           ACameraMove::DynamicCameraUpdateEvent* event);
	static bool TSTDCALL OnCopterMiniGameEventHandler(AMiniRgrAttackState* state, AUnitHelicopterCommon* copter,
	                                                  AUnitHelicopterCommon::MiniGameEvent* event);

	static bool TSTDCALL IsShootMode(Mode mode);
	static bool TSTDCALL IsUtilMode(Mode mode);
	static bool TSTDCALL IsValidMode(Mode mode); // one that the player can be in
	bool IsAnyShootModeEnabled();
	bool IsAnyUtilModeEnabled();
	void StartShootMode(); // the last one, if possible
	void StartUtilMode();
	void UpdateModeHudElement();
	void CheckUpgrades();

	void CreateBloodParticles(const Toshi::TVector3& position, const Toshi::TVector3& direction);
	int NumPossibleTargets() const;
	AUnit* GetUtilModeTarget(); // the visitor in the ring, or null
	void GetTargetPos(Toshi::TVector3& position);
	void SetUtilModeTargetEnable(bool isEnabled); // shows the ring
	void DropLure(LureType type);
	void DoAvoidancePulse(float angle, float range);
	void UpdateMusterTarget(AUnit* unit);
	void UpdateVaccinateMessage();
	void UpdateItemCount();
	AUnitHelicopterCommon::ItemType GetItemType(Mode mode) const;
	void ShowOutOfItemMsg(AUnitHelicopterCommon::ItemType item);
	bool CanLand() const;

	bool IsCameraMoveRunning() const;
	void StartCameraMove(CameraPosition position);
	void StopCameraMove(); // goes to the end at once
	void SetCameraPos(CameraPosition position);
	void UpdateCamera(ACameraMove::Camera& camera, CameraPosition position);
	void SetStateWithCameraMove(State state, CameraPosition position); // the state begins after the move

	static const ANamedAnimation ms_oBehindToAboveAnim;
	static const ANamedAnimation ms_oAboveToDropLureAnim;
	static const Toshi::TCString ms_coMusterRigLocator;
	static const float ms_cfUtilModeTargetPulseTime;
	static const float ms_cfPosAboveVertAngle;
	static const Toshi::TCString m_aoTextureName[];
	static const Toshi::TCString m_scaModeTextureName[];
	static const Toshi::TCString m_scoScopeLocatorName;
	static const Toshi::TCString ms_oRescueAnimLocator;
	static const ANamedAnimation ms_oAboveToRescueVisitorAnim;
	static const Toshi::TCString ms_oLockOnAnimLocator;
	static const Toshi::TCString ms_coUtilModeTargetFilename;
	static const float ms_cfPosBehindVertAngle;
	static const ANamedAnimation ms_oBehindToShooterAnim;
	static const Texture m_aeItemCountIcon[];
	static const int m_aeOutOfItemMsg[];
	static const int m_scaModeName[];
	static const float m_scfMaxRescueDist;
	static const float ms_cfCameraMoveBlendTime;
	static const float ms_cfUtilModeTargetAmplitude;
	static const float ms_cfUtilModeTargetMinSize;
	static const float ms_cfPosAboveHorizAngle;
	static const float ms_cfPosAboveDist;
	static const float ms_cfPosBehindHorizAngle;
	static const float ms_cfPosBehindDist;
	static const float ms_cfMusterForwardDist;
	static const Mode sm_ceModeOrder[];
	static const AGUICommands::eSimJPCommandEnum sm_ceModeCommand[];
	static const float ms_cfMinLockOnDist;
	static const float ms_cfMinLockOffDist;
	static const int sm_ciRadarMusterPriority;
	static const int sm_ciRadarDepotPriority;
	static const int sm_ciRadarTargetPriority;
	static const int sm_ciRadarUnitPriority;

protected:
	// Our names from here on. The members are private in the original; the tests use them.
	using TransitionPointer = std::unique_ptr<ACameraMove::Transition>;
	void CreateTransitions();
	void Refuse(int text); // says why something isn't possible

	AAnimParticleLibrary::AAnimParticleSetting* m_pBlood = nullptr;
	bool m_bLanding = false;
	Mode m_ePreviousMode = MODE_FLY;
	Mode m_eMode = MODE_FLY;
	Mode m_eLastShootMode = MODE_SEDATE;
	Mode m_eLastUtilMode = MODE_RESCUE;
	bool m_bExitEnabled = true;
	bool m_abAllowed[MODE_COUNT]; // by the mission
	bool m_abEnabled[MODE_COUNT];
	bool m_bModeHudShown = false;
	AMiniGameModeHudElement m_oModeHud;
	bool m_bStatePending = true;
	State m_ePendingState = STATE_NONE; // after the move of the camera
	bool m_bLureForHerbivores = true;
	bool m_bHasMusterPlace = false;
	Toshi::TVector3 m_oMusterPlace = Toshi::TVector3::VEC_ZERO;
	Toshi::THashMap<Toshi::TPCString, Toshi::TVector3, jpog::UnitTypeNameHash>
	    m_oMusterPlaces; // by the dinosaur's type

	ACameraMove::Camera m_oRescueCamera; // from the helicopter
	CameraPosition m_eCameraPosition = CAMERA_POS_BEHIND;
	CameraPosition m_eNextCameraPosition = CAMERA_POS_BEHIND;
	jpog::CameraMovePlayer m_oCameraPlayer;
	ACameraMove::StaticCameraTransition m_oMoveStart;
	ACameraMove::DynamicCameraTransition m_oMoveEnd;
	TransitionPointer m_apTransitions[NUM_CAMERA_POSITIONS][NUM_CAMERA_POSITIONS]; // from, to; they use the two above

	bool m_bRingWanted = false;
	Toshi::TListener<AMiniRgrAttackState, ARenderer, ARenderer::PreRenderEvent> m_oPreRenderListener; // for the ring
	std::unique_ptr<AAnimatableObject> m_pRing;
	Toshi::TVector3 m_oRingPosition = Toshi::TVector3::VEC_ZERO;
	Toshi::TVector3 m_oTargetPosition = Toshi::TVector3::VEC_ZERO;
	float m_fTargetRadius = 1.0f;
	AUnit* m_pUtilTarget = nullptr; // only for a frame
	float m_fRingTime = -1.0f;
	float m_fPulseWait = -1.0f; // until the next one is possible
	int m_iMusterRadarID = 0;
	int m_iDepotRadarID = 0;
	unsigned int m_uiRetireFlags = TARGET_CARNIVORES | TARGET_HERBIVORES;
	unsigned int m_uiSedateFlags = TARGET_CARNIVORES | TARGET_HERBIVORES;
	bool m_bHintLocked = true;
	const Toshi::TClass* m_pAvoidBeaconClass = nullptr;
	const Toshi::TClass* m_pPowerBoxClass = nullptr;
	Toshi::TListener<AMiniRgrAttackState, ACameraMove::DynamicCameraTransition, ACameraMove::DynamicCameraUpdateEvent>
	    m_oCameraListener;
	Toshi::TListener<AMiniRgrAttackState, AUnitHelicopterCommon, AUnitHelicopterCommon::MiniGameEvent>
	    m_oCopterListener;
	Toshi::TGUITextureSection* m_apItemIcons[TEXTURE_COUNT] = {};
};
