#pragma once

#include "common/abi.h"
#include "game/AGUIRenderModel.h"
#include "game/AGameState.h"
#include "game/AMiniGameMouseHudElement.h"
#include "game/AMiniGameMsgHudElement.h"
#include "game/AMiniGameStatsHudElement.h"
#include "game/ARadarHudElement.h"
#include "game/AScoreHudElement.h"
#include "game/AShootingUnitComponent.h"
#include "game/ATimeLeftHudElement.h"
#include "game/AUnitProxy.h"
#include "game/AUnitSelectionHudElement.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

#include <array>
#include <iterator>

namespace Toshi
{
class TGUIDisplayContext;
class TGUIRectangle;
class TGUIScreen;
class TGUIScreenPaintEvent;
class TGUITextureSection;
class TMatrix44;
} // namespace Toshi

class AFreeCamera;
class ALocator;
class AMiniGameFollowCamera;
class AParam;
class AParams;
class APhotoAlbum;
class AScopeCamera;
class AUnit;
class AUnitStaff;

// A game with the dinosaurs in which the player has a vehicle or its gun (SimJP.exe), such as shooting them from a
// helicopter. This is what those games have in common: what the player does now, the camera for it, the targets around
// the vehicle, the weapon, the photos and the HUD.
class AMiniGameState : public AGameState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	struct MiniGameEvent
	{
		enum Type : int // our names
		{
			MINI_GAME_ACTIVATED = 0,
			MINI_GAME_ENDED = 1 // or another state is in front of it
		};

		Type m_eType;
	};

	explicit AMiniGameState(Toshi::TManagedPtr<AUnitProxy> owner);
	explicit AMiniGameState(AUnit* owner);
	~AMiniGameState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	// From the scripts of missions. This class only has "IsScenario", with a bool. Returns whether it knows the name.
	virtual AParam SetMiniGameParam(const Toshi::TCString& name, const AParams& arguments, AParams& variables);

	Toshi::TEmitter<AMiniGameState, MiniGameEvent>& GetMiniGameEvent();
	AUnit* GetOwner() const; // the car or the helicopter
	AUnitStaff* GetVehicle() const;
	bool IsShooting();
	bool IsTakingPhoto();
	void EnableFadeIn();                   // from black
	void EnableDinoPhotoScores(bool isOn); // whether the player is told what each dinosaur in a photo is worth
	void SetGenericDestinationTarget(const Toshi::TManagedPtr<AUnitProxy>& target); // blinks on the radar
	void RemoveGenericDestinationTarget();

	// The square on the screen in which the unit is. False if its middle can't be seen.
	static bool TSTDCALL GetScreenBBox(const Toshi::TManagedPtr<AUnitProxy>& unit, Toshi::TGUIRectangle& rectangle);
	static bool TSTDCALL GetScreenBBox(AUnit* unit, Toshi::TGUIRectangle& rectangle);
	// The sphere in which something hits a unit.
	static void TSTDCALL GetUnitCollisionCentre(AUnit* unit, Toshi::TVector3& centre);
	static float TSTDCALL GetUnitCollisionRadius(AUnit* unit); // -1 without one

protected:
	enum State : int // what the player does; our names after the functions
	{
		STATE_NONE,
		STATE_SHOOT,
		STATE_CAMERA,
		STATE_USER_DRIVE_VEHICLE,
		STATE_START_GAME,
		STATE_END_GAME,
		STATE_VIEW,
		STATE_TAKE_PHOTO
	};
	enum CameraType : int // our names
	{
		CAMERA_NONE,
		CAMERA_FOLLOW,
		CAMERA_SCOPE,
		CAMERA_SCOPE_TOO, // the same
		CAMERA_FREE
	};
	enum UnitShotPosition : int // our names
	{
		SHOT_NOTHING,
		SHOT_HEAD,
		SHOT_BODY,
		SHOT_OTHER = 5
	};
	class ProxUnit // near the vehicle; the members' names are ours
	{
	public:
		Toshi::TManagedPtr<AUnitProxy> m_pUnit;
		float m_fDistance = 0.0f;
	};
	// A unit that the player can aim at. The names of the members are ours.
	class Target : public Toshi::TNodeList<Target>::TNode
	{
	public:
		enum Colour : int
		{
			COLOUR_NONE,
			COLOUR_CARNIVORE,
			COLOUR_HERBIVORE,
			COLOUR_VISITOR,
			COLOUR_OTHER
		};
		enum Mark : int // what the mark around it does
		{
			MARK_HIDDEN,
			MARK_FADES_IN,
			MARK_SHOWN,
			MARK_FADES_OUT
		};

		virtual ~Target() = default;
		void Reset();
		void SetMark(Mark mark);
		bool IsOnScreen() const;
		void Draw(float deltaTime, Toshi::TGUIDisplayContext& context, const Toshi::TGUITextureSection* picture,
		          bool isCurrent);

		Toshi::TManagedPtr<AUnitProxy> m_pUnit;
		float m_fDistance = 0.0f;
		Colour m_eColour = COLOUR_NONE;
		int m_iFrame = -1; // when it was last a target
		bool m_bCurrent = false;
		Mark m_eMark = MARK_HIDDEN;
		float m_fMarkTime = 0.0f;
	};

	virtual void SetIsScenario(bool isScenario);
	virtual void HideHudElements();
	virtual void ShowHudElements();
	virtual void SetState_Shoot();
	virtual void ClearState_Shoot();
	virtual void SetState_UserDriveVehicle();
	virtual void ClearState_UserDriveVehicle();
	virtual void SetState_Camera();
	virtual void ClearState_Camera();
	virtual void SetState_StartGame();
	virtual void ClearState_StartGame();
	virtual void SetState_EndGame();
	virtual void ClearState_EndGame();
	virtual void SetState_View();
	virtual void ClearState_View();
	virtual void SetState_TakePhoto();
	virtual void ClearState_TakePhoto();
	virtual bool ProcessInput_Shoot(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);
	virtual bool ProcessInput_UserDriveVehicle(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);
	virtual bool ProcessInput_View(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);
	virtual bool ProcessInput_TakePhoto(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);
	virtual void BonusScore(int score);
	virtual void ScorePenalty(int score);
	virtual void BonusTime(float seconds);
	virtual void TimePenalty(float seconds);
	virtual void SetWeapon(AShootingUnitComponent::Weapon weapon);
	virtual void UpdateRadar();
	virtual ARadarHudElement::Target* AddUnitToRadar(AUnit* unit); // null if it isn't shown there
	virtual void ScopeZoomToggle();
	virtual bool ShootWeapon(); // false if it isn't loaded
	virtual void LoadNextRound();
	virtual void ReloadWeapon();
	virtual bool ShotTarget(AUnit* unit, const Toshi::TVector3& position, UnitShotPosition part); // whether it hurt
	virtual bool ShowShootAimHud(AUnit* unit);
	virtual bool CanShootUnit(AUnit* unit) const;
	virtual void Imp_UpdateTargets(); // adds the targets of this frame
	// Overloads in this order: the compiler puts them into the virtual table in reverse.
	virtual void SetCurrentTarget(const Toshi::TManagedPtr<AUnitProxy>& unit);
	virtual void SetCurrentTarget(Target* target);
	virtual bool IsValidTarget(AUnit* unit) const;
	virtual void TakePhoto();
	virtual void ShowHintMessage(const Toshi::TLString& text, float seconds); // less than 0 for the usual time
	virtual void UpdateHintMessage(float deltaTime);
	virtual void HideHintMessage();
	virtual bool OnGUIPaint(Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event);

	AMiniGameStatsHudElement* GetMiniGameStatsHud();
	AMiniGameMouseHudElement* GetMouseContextHud();
	ARadarHudElement* GetRadarHud();
	ATimeLeftHudElement* GetTimeLeftHud();
	AScoreHudElement* GetScoreHud();
	AMiniGameMsgHudElement* GetMessageHUD();

	State GetState() const;
	void SetState(State state);
	bool IsScenario() const;
	bool IsCapturingPhoto(); // while there is the flash
	void UpdatePhotosLeftMessage();
	void ResetMoneyPaidHUD();
	void UpdateMoneyPaidHUD(float deltaTime);
	bool IsHintMessageShowing() const;

	// A weapon has one bullet loaded, those in its magazine, and extra ones to fill that; -1 is without an end.
	void EnableWeaponSelection(AShootingUnitComponent::Weapon weapon, bool isEnabled); // does nothing
	AShootingUnitComponent::Weapon GetWeapon() const;
	void SetExtraBulletsLeft(int count);
	int GetBulletsPerMag() const;
	int GetTotalBulletsLeft() const;
	int GetExtraBulletsLeft() const;
	int GetBulletsLeftInMag() const;
	bool IsBulletLoaded() const;
	void SetExtraBulletsLeft(AShootingUnitComponent::Weapon weapon, int count);
	int GetBulletsPerMag(AShootingUnitComponent::Weapon weapon) const;
	int GetTotalBulletsLeft(AShootingUnitComponent::Weapon weapon) const;
	int GetExtraBulletsLeft(AShootingUnitComponent::Weapon weapon) const;
	int GetBulletsLeftInMag(AShootingUnitComponent::Weapon weapon) const;
	void ClearChamber(AShootingUnitComponent::Weapon weapon); // its bullet is an extra one again
	bool IsBulletLoaded(AShootingUnitComponent::Weapon weapon) const;
	// What the player aims at, and where that is hit.
	UnitShotPosition GetShotInfo(Toshi::TVector3& position) const;
	AUnit* GetShootAimUnit();

	// How far the input moves the view, in angles per second.
	Toshi::TVector2 TransformMouseInput_MoveScopeCamera(const Toshi::TInputInterface::InputEvent* event,
	                                                    AInputMap* map) const;
	Toshi::TVector2 TransformStickInput_MoveScopeCamera(const Toshi::TInputInterface::InputEvent* event,
	                                                    AInputMap* map) const;
	void DoScopeCameraMove(const Toshi::TVector2& speed, AScopeCamera& camera, bool isView);
	void DoScopeCameraZoom(float speed, AScopeCamera& camera);
	// Where the scope camera is on a unit, as far as that is visible; null for no unit.
	void SetScopeCameraAttachPoint(AUnit* unit, const Toshi::TCString& locator, bool isFollowed);
	// From 0 to 1. The cursor is locked in the middle while there is a zoom, unless `isCursorFree`.
	void SetScopeZoomLevel(float level, bool isSmooth, bool isCursorFree);
	void SetScopeZoomScale(float scale);
	bool IsScopeZoomedIn() const;
	float GetScopeZoomLevel() const;
	AScopeCamera* GetScopeCamera() const; // null if there is another one, as the next
	AMiniGameFollowCamera* GetFollowCamera() const;
	void SetFollowCameraAngle_Vertical(const float& angle);
	void SetFollowCameraAngle_Horizontal(const float& angle);
	void SetCameraType(CameraType type);
	void UpdateCameraSettings();

	void UpdateViewerInfo();
	void UpdateArrow();
	void AddProxUnitsToRadar();
	void AddValidTargetsToRadar();

	// Units within the range of the vehicle.
	void UpdateProxUnits();
	Toshi::TArray<ProxUnit>& GetProxList();
	float GetProxRange() const;
	void SetProxRange(float range);
	// A target only stays if it is added in each frame.
	Target* AddTarget(ProxUnit& unit); // null if it isn't a valid one
	Target* AddTarget(AUnit* unit);
	Target* AddTarget(const Toshi::TManagedPtr<AUnitProxy>& unit);
	void RemoveTarget(const Toshi::TManagedPtr<AUnitProxy>& unit);
	void AddVisibleTargets(float angle, float distance); // from the scope camera's place
	void AddAllProxTargets();
	// Without a target they begin at the first one. Null if there are none.
	Target* NextVisibleTarget(Target* target) const;
	Target* PrevVisibleTarget(Target* target) const;
	Target* FindNextTarget(Target* target) const;
	Target* FindPrevTarget(Target* target) const;
	Target* FindPrevNearestTarget(Target* target) const;
	Target* FindNextNearestTarget(Target* target) const;
	Target* NearestTarget() const;
	Target* GetCurrentTarget();
	int NumTargets() const;
	void EnableTargettingRectical(bool isEnabled); // the marks around the targets
	void SetOtherTargetDrawDist(float distance);   // not used
	void SetCurrTargetDrawDist(float distance);    // of all targets

	// What the arrow points at while the player drives.
	void SetArrowTargetNone();
	void SetArrowTargetCurrTarget();
	void SetArrowTargetPos(const Toshi::TVector3& position);
	void SetArrowTargetUnit(const Toshi::TManagedPtr<AUnitProxy>& unit);

	float GetCurTime() const; // of the park
	void SetEndTime(float time);
	float GetEndTime() const;
	float GetTimeLeft() const; // not below 0
	void SetTimeLeft(float seconds);
	void SetScore(int score);
	int GetScore() const;

	static const char* sm_cazAimCursorTextureNames[];
	static const char* sm_cazZoomScopeTextureNames[];
	static const char* sm_cazArrowTextureNames[];
	static const char* sm_caScopeOverlayTextureNames[];
	static const Toshi::TCString sm_coHighlightRecticalTextureName;
	static const Toshi::TCString sm_coBlankTexture;
	static const int sm_caiZoomScopeOffsetX[];
	static const int sm_caiZoomScopeOffsetY[];
	static const float sm_caiZoomScopeScaleX[];
	static const float sm_caiZoomScopeScaleY[];
	static const float sm_fFlashDuration;
	static const int sm_iMoneyFloatHeight;
	static const int sm_ciBlackoutArrayIndex;
	static const int sm_ciZoomScopeArrayIndex;

	// Our names from here on.
	AGUICommands::eSimJPCommandEnum m_eLeftMouseCommand = AGUICommands::COMMAND_NONE;
	AGUICommands::eSimJPCommandEnum m_eRightMouseCommand = AGUICommands::COMMAND_NONE;
	float m_fFollowCameraYaw = 0.0f;
	float m_fFollowCameraPitch;
	float m_fFollowCameraExtraDistance = 0.0f;
	bool m_bScoreShown = false;
	bool m_bTimeShown = false;
	bool m_bRadarShown = false;
	bool m_bMouseContextShown = true;
	bool m_bStatsShown = false; // and the messages at first
	bool m_bMessageShown = false;
	bool m_bMoneyPaidShown = false; // what the last photo was worth
	APhotoAlbum* m_pPhotoAlbum = nullptr;
	Toshi::TGUITextureSection* m_apZoomScope[8] = {};

private:
	static constexpr int MAX_TARGETS = 70;
	static constexpr int NUM_MONEY_HUDS = 4;

	enum ArrowTarget : int
	{
		ARROW_NONE,
		ARROW_CURRENT_TARGET,
		ARROW_POSITION,
		ARROW_UNIT
	};
	// What the player isn't allowed to open during the game, and whether it was before.
	struct Features
	{
		static constexpr const char* NAMES[] = {
		    "Path", "Build", "AResearchDialog", "AFossilHuntDialog", "AFossilMarketDialog", "ADNAInventoryDialog",
		    "Mail"};
		void Forbid();
		void Restore();

		std::array<bool, std::size(NAMES)> m_abAllowed;
	};
	// A model that points at something.
	class Arrow : public AGUIRenderModel
	{
	public:
		Arrow() = default;
		~Arrow() override = default;

		bool OnUpdate(float deltaTime) override;
		// Quirk `game-arrow-model`: nothing calls it, so the arrow has no model and is never seen.
		virtual void LoadModel(const Toshi::TGUIRectangle& box);
		void PointAt(const Toshi::TVector3& viewer, const Toshi::TVector3& facing, const Toshi::TVector3& target);

	private:
		float m_fAngle = 0.0f;
		AAnimatableObject* m_pModel = nullptr;
	};

	virtual bool Imp_SetState(State state); // false if it can't be that
	virtual bool Imp_ClearState(State state);

	void Initialise();
	void UpdatePhotoCapture();
	void UpdateFlash(float deltaTime);
	void UpdateMoneySlide(float deltaTime);
	void UpdateShootAim(float deltaTime);
	void ShowPhotoScores();
	void CountShot(bool isHit);
	bool ProcessZoomButton(const Toshi::TInputInterface::InputEvent& event, AScopeCamera& camera);

	void SelectNearestUnitAsTarget();
	void InitTargetFromUnitProxy(Target& target, const Toshi::TManagedPtr<AUnitProxy>& unit);
	void UpdateTarget(Target* target);
	void UpdateTargets();
	Target* FindTarget(AUnit* unit) const;
	Target* NewTargetPtr(); // null if there are too many
	void DeleteTargetFromList(Target* target);
	Target* FindDistTarget(Target* target, bool isNearer) const;
	AFreeCamera* GetFreeCamera() const;
	void UpdateScopeZoom(float deltaTime);
	void SetShootAimHudVisible(bool isVisible);
	void PlayShootingVoiceOver(AUnit* unit, UnitShotPosition part);
	void SetWaitToShoot(float seconds);
	void SetBulletsLeftInMag(int count);
	void SetBulletsLeftInMag(AShootingUnitComponent::Weapon weapon, int count);

	static bool TSTDCALL OnGUIPaintHandler(AMiniGameState* state, Toshi::TGUIScreen* screen,
	                                       Toshi::TGUIScreenPaintEvent* event);
	bool OnGUIPaint_Shoot(Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event);
	bool OnGUIPaint_TakePhoto(Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event);
	void PaintFadeIn(Toshi::TGUIScreen& screen);
	void PaintScope(Toshi::TGUIScreen& screen, const Toshi::TVector2& cursor);
	void DrawTargets(Toshi::TGUIDisplayContext* context, float deltaTime);
	void DrawArrowToTarget(Toshi::TGUIDisplayContext& context, const Target& target);
	bool ClipArrowTargetPos(Toshi::TVector2& position, const Toshi::TVector2& centre, const Toshi::TVector2& lineStart,
	                        const Toshi::TVector2& lineEnd);

	static const Toshi::TMatrix44 sm_oArrowLightDir;
	static const Toshi::TMatrix44 sm_oLightColour;

	bool m_bLoadAllowed = true;
	bool m_bSaveAllowed = true;
	Features m_oFeatures;
	Toshi::TManagedPtr<AUnitProxy> m_pOwner;
	CameraType m_eCameraType = CAMERA_NONE;
	CameraType m_ePreviousCameraType = CAMERA_NONE;
	State m_eState = STATE_NONE;
	bool m_bScenario = false;
	int m_iScore = 0;
	float m_fEndTime = -1.0f;
	float m_fHintTime = -1.0f;
	Toshi::TLString m_sHint;

	AShootingUnitComponent::Weapon m_eWeapon = AShootingUnitComponent::WEAPON_NONE;
	int m_aiBulletsPerMag[AShootingUnitComponent::WEAPON_COUNT] = {};
	int m_aiExtraBullets[AShootingUnitComponent::WEAPON_COUNT] = {};
	int m_aiBulletsInMag[AShootingUnitComponent::WEAPON_COUNT] = {};
	bool m_abLoaded[AShootingUnitComponent::WEAPON_COUNT] = {};

	float m_fZoomFrom = 0.0f;
	float m_fZoomTo = 0.0f;
	float m_fZoomProgress = 0.0f;
	float m_fZoomSpeed = 4.0f;
	bool m_bZooming = false;
	float m_fZoomLevel = 0.0f;
	float m_fZoomScale = 1.0f;
	Toshi::TCString m_sScopeLocator;
	Toshi::TManagedPtr<AUnitProxy> m_pScopeUnit;
	ALocator* m_pScopeLocator = nullptr;
	bool m_bScopeFollowed = true;

	float m_fWaitToShoot = 0.0f; // until then the next shot isn't possible
	float m_fReloadStart = 0.0f; // these four aren't used
	float m_fReloadEnd = 0.0f;
	float m_fShotTime = 0.0f;
	float m_fRecoilEnd = 0.0f;
	float m_fAimTime = 0.0f; // for how long the player has aimed at units
	float m_fTimeSinceMiss = 0.0f;
	int m_iMisses = 0; // since the last hit
	float m_fTimeSinceHit = 0.0f;
	int m_iHits = 0;
	Toshi::TManagedPtr<AUnitProxy> m_pAimUnit;
	UnitShotPosition m_eAimPart = SHOT_NOTHING;
	Toshi::TVector3 m_oAimPosition = Toshi::TVector3::VEC_ZERO;
	float m_fShootAimHudTime = -1.0f;

	Toshi::TVector3 m_oViewerFacing = Toshi::TVector3::VEC_POSX;
	Toshi::TVector3 m_oViewerPosition = Toshi::TVector3::VEC_ZERO;
	int m_iFrame = 0;
	Toshi::TArray<ProxUnit> m_oProxUnits{10, 0};
	Toshi::TVector3 m_oProxCentre = Toshi::TVector3::VEC_ZERO;
	float m_fProxRange = 90.0f;

	std::array<Target, MAX_TARGETS> m_aTargets;
	Toshi::TManagedPtr<AUnitProxy> m_pCurrentUnit;
	Target* m_pCurrentTarget = nullptr;
	float m_fCurrTargetDrawDistance;
	float m_fOtherTargetDrawDistance;

	ArrowTarget m_eArrowTarget = ARROW_NONE;
	Toshi::TVector3 m_oArrowPosition = Toshi::TVector3::VEC_ZERO;
	Toshi::TManagedPtr<AUnitProxy> m_pArrowUnit;
	Arrow m_oArrow;

	AMiniGameStatsHudElement m_oStatsHud;
	AScoreHudElement m_oScoreHud;
	ATimeLeftHudElement m_oTimeLeftHud;
	ARadarHudElement m_oRadarHud;
	AMiniGameMouseHudElement m_oMouseHud;
	AUnitSelectionHudElement m_oUnitSelectionHud;
	AMiniGameMsgHudElement m_oMessageHud;
	AMiniGameMsgHudElement m_aMoneyHuds[NUM_MONEY_HUDS]; // what was paid for each dinosaur; the last one stays empty

	bool m_bTargetMarks = true;
	bool m_bFadingIn = false;
	float m_fFadeTime = -1.0f;
	float m_fFadeDelay = 0.0f; // the original leaves it undefined
	float m_fFadeDuration = 0.0f;
	Toshi::TGUITextureSection* m_apAimCursor[13] = {};
	Toshi::TGUITextureSection* m_apArrows[4] = {}; // up, right, down, left
	Toshi::TGUITextureSection* m_apPhotoFrame[12] = {};
	Toshi::TGUITextureSection* m_pTargetMark = nullptr;
	Toshi::TGUITextureSection* m_pBlank = nullptr; // not used
	bool m_bCapturing = false;                     // waits for the picture of the photo
	float m_fFlashTime = 0.0f;
	float m_fMoneyTime = 0.0f; // since the last photo
	float m_fMoneySlide = 0.0f;
	bool m_bDinoPhotoScores = true;

	Toshi::TGUIColour m_oDestinationColour;
	float m_fBlinkSpeed = 8.0f;
	float m_fBlinkStrength = 255.0f;
	float m_fBlinkAngle = 0.0f;
	Toshi::TManagedPtr<AUnitProxy> m_pDestination;
	bool m_bHasDestination = false;

	bool m_bPaused = false; // for the tactical map
	bool m_bActive = false;
	Toshi::TListener<AMiniGameState, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oPaintListener;
	Toshi::TEmitter<AMiniGameState, MiniGameEvent> m_oMiniGameEmitter{this};

	// After the targets.
	Toshi::TNodeList<Target> m_oTargets;
	Toshi::TNodeList<Target> m_oFreeTargets;
};

namespace jpog
{

// A new AMiniRgrAttackState, AMiniSafariState or AMiniBalloonState, by AMiniGameController::EnumeratedMiniGameType.
// Only the safari has the cheat of shooting.
AMiniGameState* CreateMiniGameState(AUnit* unit, int type, bool canShoot);

} // namespace jpog
