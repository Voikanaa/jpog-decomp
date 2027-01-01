#include "game/AMiniRgrAttackState.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationState.h"
#include "game/AAreaTrigger.h"
#include "game/AArtifactPlacementState.h"
#include "game/AConstants.h"
#include "game/ADiseaseManager.h"
#include "game/AGUISystem.h"
#include "game/AHelicopterSteer.h"
#include "game/ALocale.h"
#include "game/ALocator.h"
#include "game/AMiniGameFollowCamera.h"
#include "game/AModel.h"
#include "game/AMusicManager.h"
#include "game/AParam.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARangerControllerList.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/AStartMenuState.h"
#include "game/ATriggerManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitNNPerception.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TInputInterface;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TSystem;
using Toshi::TVector2;
using Toshi::TVector3;
using Toshi::TWString;
using Commands = AGUICommands;
using Copter = AUnitHelicopterCommon;
using Types = AConstantTypes;
using Weapons = AShootingUnitComponent;

JPOG_DEFINE_ABSTRACT_CLASS(AMiniRgrAttackState, AMiniGameState)

const TCString AMiniRgrAttackState::m_aoTextureName[] = {"radar_north", "BulletsLeft", "BulletsLeft", "BulletsLeft",
                                                         "BulletsLeft", "LureLeft",    "LureLeft"};
const TCString AMiniRgrAttackState::m_scaModeTextureName[] = {
    "dinotype_2",        "dinotype_2",           "dinotype_2",      "RangerMode_Sedate",
    "RangerMode_Retire", "RangerMode_Vaccinate", "RangerMode_Heal", "RangerMode_Rescue",
    "RangerMode_Muster", "RangerMode_LureHerb",  "RangerMode_Lure"};
const TCString AMiniRgrAttackState::m_scoScopeLocatorName("bld_camera1");
const AMiniRgrAttackState::Texture AMiniRgrAttackState::m_aeItemCountIcon[] = {
    TEXTURE_RADAR_NORTH,  TEXTURE_BULLETS_SEDATE, TEXTURE_BULLETS_RETIRE, TEXTURE_BULLETS_VACCINATE,
    TEXTURE_BULLETS_HEAL, TEXTURE_LURE_HERBIVORE, TEXTURE_LURE_CARNIVORE};
const int AMiniRgrAttackState::m_aeOutOfItemMsg[] = {0x145A, 0x145C, 0x145A, 0x145D, 0x145B, 0x145E, 0x145F};
const int AMiniRgrAttackState::m_scaModeName[] = {0x1421, 0x1421, 0x1421, 0x1422, 0x1424, 0x1425,
                                                  0x1426, 0x1428, 0x1429, 0x142D, 0x142C};
const AMiniRgrAttackState::Mode AMiniRgrAttackState::sm_ceModeOrder[] = {
    MODE_SEDATE,         MODE_RESCUE,         MODE_MUSTER, MODE_VACCINATE, MODE_RETIRE, MODE_HEAL,
    MODE_LURE_HERBIVORE, MODE_LURE_CARNIVORE, MODE_COUNT,  MODE_COUNT,     MODE_COUNT};
const Commands::eSimJPCommandEnum AMiniRgrAttackState::sm_ceModeCommand[] = {Commands::COMMAND_NOT_FOUND,
                                                                             Commands::COMMAND_NOT_FOUND,
                                                                             Commands::COMMAND_NOT_FOUND,
                                                                             Commands::COMMAND_RGR_MODE_SEDATE,
                                                                             Commands::COMMAND_RGR_MODE_RETIRE,
                                                                             Commands::COMMAND_RGR_MODE_VACCINATE,
                                                                             Commands::COMMAND_RGR_MODE_HEAL,
                                                                             Commands::COMMAND_RGR_MODE_RESCUE_VISITOR,
                                                                             Commands::COMMAND_RGR_MODE_MUSTER,
                                                                             Commands::COMMAND_RGR_MODE_DINO_LURE_HERB,
                                                                             Commands::COMMAND_RGR_MODE_DINO_LURE_CARN};
const float AMiniRgrAttackState::ms_cfMinLockOnDist = 120.0f;
const float AMiniRgrAttackState::ms_cfMinLockOffDist = 120.0f;

namespace
{

constexpr int SOUND_NOT_POSSIBLE = 0xB;
constexpr auto MUSIC_1 = static_cast<AMusic::MUSICID>(0xD);
constexpr auto MUSIC_2 = static_cast<AMusic::MUSICID>(0xE);
constexpr float MUSIC_FADE = 0.25f;

constexpr int TEXT_VACCINATE = 0x1432; // the disease and why it can't be healed
constexpr int TEXT_NO_VACCINE = 0x1435;
constexpr int TEXT_NOT_SICK = 0x1437;
constexpr int TEXT_CAN_LAND = 0x1450;
constexpr int TEXT_NO_SHOOT_MODE = 0x1456;
constexpr int TEXT_NO_UTIL_MODE = 0x1457;
constexpr int TEXT_OUT_OF_ITEM = 0x1461;
constexpr int TEXT_REFUELING = 0x2446;
constexpr int TEXT_REFUELED = 0x2447;

constexpr float USUAL_TIME = -1.0f; // of hints
constexpr float VACCINATE_TIME = 0.5f;
constexpr float LOW_FUEL = 0.3f;
constexpr float LANDING_RANGE = 33.0f;

} // namespace

AMiniRgrAttackState::AMiniRgrAttackState(AUnit* owner) : AMiniGameState(owner)
{
	std::fill(std::begin(m_abAllowed), std::end(m_abAllowed), true);
	std::fill(std::begin(m_abEnabled), std::end(m_abEnabled), true);
	m_pRing.reset(AAnimatableObject::LoadAnimatableObject(ms_coUtilModeTargetFilename, AFadeDist::TYPE_VEHICLE, true));
	m_pRing->SetUpdateModel(false);
	m_pRing->SetVisible(false);
	CreateTransitions();
	m_fFollowCameraYaw = 0.0f;
	m_fFollowCameraPitch = ms_cfPosBehindVertAngle;
	m_fFollowCameraExtraDistance = 0.0f;
}

AMiniRgrAttackState::~AMiniRgrAttackState()
{
	m_oCopterListener.Disconnect();
	m_oCameraListener.Disconnect();
}

AUnitHelicopterCommon* AMiniRgrAttackState::GetCopter() const
{
	return static_cast<Copter*>(GetOwner());
}

void AMiniRgrAttackState::Refuse(int text)
{
	ShowHintMessage(TSystem::GetLocale()->Get(text), USUAL_TIME);
	ASoundManager::GetInstance()->PlaySound(SOUND_NOT_POSSIBLE);
}

// What missions set

AParam AMiniRgrAttackState::SetMiniGameParam(const TCString& name, const AParams& arguments, AParams& variables)
{
	const auto isNamed = [&name](const char* other) { return name.CompareNoCase(other, -1) == 0; };
	if (isNamed("SetModeEnable"))
	{
		const int mode = arguments.GetParam(1).GetInt32();
		const bool isEnabled = arguments.GetParam(2).GetBool();
		if (mode >= 0 && mode < MODE_COUNT) // the original doesn't check it
		{
			m_abAllowed[mode] = isEnabled;
			m_abEnabled[mode] = isEnabled;
		}
	}
	else if (isNamed("SetRetireFlags"))
	{
		SetRetireFlags(static_cast<unsigned int>(arguments.GetParam(1).GetInt32()));
	}
	else if (isNamed("SetSedateFlags"))
	{
		SetSedateFlags(static_cast<unsigned int>(arguments.GetParam(1).GetInt32()));
	}
	else if (isNamed("SetDinoAvoidance"))
	{
		// Of all helicopters of its type, as the net belongs to that.
		auto* inputs = const_cast<float*>(GetOwner()->GetNNPerception()->GetInputs());
		inputs[1] = arguments.GetParam(1).GetBool() ? 1.0f : 0.0f;
	}
	else if (isNamed("SetMusterArrowTarget"))
	{
		m_oMusterPlace = TVector3(arguments.GetParam(1).GetFloat(), arguments.GetParam(2).GetFloat(),
		                          arguments.GetParam(3).GetFloat());
		m_bHasMusterPlace = true;
	}
	else if (isNamed("SetMiniGameExitEnable"))
	{
		m_bExitEnabled = arguments.GetParam(1).GetBool();
	}
	else if (isNamed("LinkMusterArea"))
	{
		const int index = arguments.GetParam(1).GetInt32();
		const Toshi::TPCString type = TSystem::GetCStringPool()->Get(arguments.GetParam(2).GetString());
		if (ATrigger* trigger = AParkManager::GetTriggerManager()->GetTriggerFromIndex(index))
		{
			constexpr int NUM_CORNERS = 4;
			auto& area = static_cast<AAreaTrigger&>(*trigger);
			TVector2 centre = TVector2::VEC_ZERO;
			for (int i = 0; i < NUM_CORNERS; ++i)
				centre.Add(area.GetTriggerPosition(i));
			centre.Multiply(0.25f);
			m_oMusterPlaces.Insert(type, TVector3(centre.x, 0.0f, centre.y));
		}
	}
	else if (isNamed("InitBulletLimit"))
	{
		const int count = arguments.GetParam(1).GetInt32();
		for (const Copter::ItemType item :
		     {Copter::ITEM_SEDATIVE, Copter::ITEM_BULLET, Copter::ITEM_VACCINE, Copter::ITEM_HEALING})
			GetCopter()->SetDefaultItemCount(item, count);
	}
	else if (isNamed("LockHintMessage"))
	{
		m_bHintLocked = arguments.GetParam(1).GetBool();
	}
	return AMiniGameState::SetMiniGameParam(name, arguments, variables);
}

void AMiniRgrAttackState::SetRetireFlags(unsigned int flags)
{
	m_uiRetireFlags = flags;
}

void AMiniRgrAttackState::SetSedateFlags(unsigned int flags)
{
	m_uiSedateFlags = flags;
}

// The scripts of a mission choose the modes, and there the tank is always full.
void AMiniRgrAttackState::SetIsScenario(bool isScenario)
{
	AMiniGameState::SetIsScenario(isScenario);
	if (isScenario)
		GetCopter()->SetFuelTankSize(-1.0f);
	else
		GetCopter()->SetDefaultFuelTankSize();
	for (int mode = 0; mode < MODE_COUNT; ++mode)
	{
		const bool isEnabled = !isScenario || mode == MODE_BUSY || mode == MODE_FLY;
		m_abEnabled[mode] = isEnabled;
		m_abAllowed[mode] = isEnabled;
	}
}

// The state

void AMiniRgrAttackState::OnInsertion()
{
	AMiniGameState::OnInsertion();

	// The view of a rescue, as the animation begins with it.
	AAnimatableObject& object = *GetCopter()->GetAnimatableObject();
	const AAnimationState* state =
	    object.GetObjectType() ? object.GetObjectType()->GetState(ms_oAboveToRescueVisitorAnim.m_eState) : nullptr;
	const int animation =
	    state ? static_cast<int>(state->GetAnimationID(ms_oAboveToRescueVisitorAnim.m_sName)) - 1 : -1;
	ALocator* locator = object.GetLocatorSet()->GetLocator(ms_oRescueAnimLocator);
	if (locator && animation >= 0) // the original doesn't check them
	{
		Toshi::TMatrix44 transform;
		object.GetModelInstance()
		    ->GetSequence()
		    ->GetModelInstance()
		    ->GetSkeletonInstance()
		    ->GetSkeleton()
		    ->GetBoneTransform(locator->GetID(), animation, 0.0f, transform);
		transform.RotateY(TMath::HALF_PI);
		m_oRescueCamera.SetFrom(transform);
	}

	SetProxRange(ms_cfMinLockOnDist);
	m_oCopterListener.Disconnect();
	m_oCopterListener.Connect(&GetCopter()->GetMiniGameEmitter(), this, OnCopterMiniGameEventHandler, 0);
	m_pBlood = jpog::FindParticleSetting(TCString("Blood_Impact"));
	SetCurrTargetDrawDist(ms_cfMinLockOnDist);
	SetOtherTargetDrawDist(ms_cfMinLockOffDist);
	m_pAvoidBeaconClass = TClass::Find("AUnitAvoidBeacon", &AUnit::m_sClass);
	m_pPowerBoxClass = TClass::Find("AUnitHatcheryPowerBox", &AUnit::m_sClass);
	m_bStatsShown = true;
	m_bRadarShown = true;
	m_bMessageShown = false;
	m_bModeHudShown = true;
	m_oModeHud.Init();
	AGUISystem::GetGUISystem()->AddHudElement(&m_oModeHud);
	GetMiniGameStatsHud()->SetLowFuelLevel(LOW_FUEL);
	EnableWeaponSelection(Weapons::WEAPON_TRANQUILISER, true);
	EnableWeaponSelection(Weapons::WEAPON_SNIPER_RIFLE, true);

	const auto findTexture = [](const TCString& name)
	{ return jpog::FindTextureSection(TSystem::GetCStringPool()->Get(name)); };
	for (int i = 0; i < TEXTURE_COUNT; ++i)
		m_apItemIcons[i] = findTexture(m_aoTextureName[i]);
	for (const Mode mode : sm_ceModeOrder)
		if (mode != MODE_COUNT)
			m_oModeHud.AddMode(mode, TSystem::GetLocale()->Get(m_scaModeName[mode]),
			                   findTexture(m_scaModeTextureName[mode]), true, sm_ceModeCommand[mode]);
	m_iMusterRadarID = GetRadarHud()->GetNewTargetID();
	m_iDepotRadarID = GetRadarHud()->GetNewTargetID();
	SetScopeCameraAttachPoint(GetOwner(), m_scoScopeLocatorName, true);
	CheckUpgrades();

	// Begins with the first mode from flying on.
	int mode = m_eMode;
	do
	{
		if (m_abEnabled[mode])
		{
			m_eMode = static_cast<Mode>(mode);
			break;
		}
		mode = (mode + 1) % MODE_COUNT;
	} while (mode != m_eMode);
	m_ePreviousMode = m_eMode;
	SetMode(m_eMode, STATE_USER_DRIVE_VEHICLE, CAMERA_POS_OF_MODE);
	UpdateModeHudElement();
	m_oModeHud.SetCurrentMode(m_eMode);

	if (!jpog::IsMissionRunning() || !jpog::IsMissionAction(-1))
		AMusicManager::GetInstance()->PlayTrack(jpog::GetGameRandom().GetInt(2) == 0 ? MUSIC_1 : MUSIC_2,
		                                        AMusicManager::FLAG_AMBIENT_AFTER, MUSIC_FADE, true);
}

void AMiniRgrAttackState::OnRemoval()
{
	m_oCopterListener.Disconnect();
	AGUISystem::GetGUISystem()->RemoveHudElement(&m_oModeHud);
	if (GetOwner())
		GetCopter()->NotifyMiniGameFinished();
	AMusicManager& music = *AMusicManager::GetInstance();
	if (music.GetCurrentTrack() == MUSIC_1 || music.GetCurrentTrack() == MUSIC_2)
		music.EndCurrentTrack();
	AMiniGameState::OnRemoval();
}

void AMiniRgrAttackState::OnActivate()
{
	AMiniGameState::OnActivate();
	const Toshi::TGUIScreen& screen = *AGUISystem::GetGUISystem()->GetScreen();
	m_oModeHud.SetPosition(screen.GetWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - m_oModeHud.GetWidth(),
	                       screen.GetHeight() - AGUISystem::SCREEN_MARGIN_BOTTOM - m_oModeHud.GetHeight());
	m_oModeHud.Update(0.0f);
	GetMiniGameStatsHud()->Update(0.0f);
}

void AMiniRgrAttackState::OnDeactivate()
{
	AMiniGameState::OnDeactivate();
}

void AMiniRgrAttackState::HideHudElements()
{
	AMiniGameState::HideHudElements();
	m_oCameraListener.Disconnect();
	m_oModeHud.SetVisible(false);
	SetUtilModeTargetEnable(false);
}

void AMiniRgrAttackState::ShowHudElements()
{
	AMiniGameState::ShowHudElements();
	GetMiniGameStatsHud()->ShowFuel(!GetCopter()->IsInfiniteFuel());
	GetMiniGameStatsHud()->ShowVisitors(GetCopter()->GetMaxPassengerCount() > 0);
	m_oModeHud.SetVisible(m_bModeHudShown);
	m_oCameraListener.Disconnect();
	m_oCameraListener.Connect(&m_oMoveEnd.m_oUpdateEmitter, this, OnCameraUpdateHandler, 0);
	SetUtilModeTargetEnable(m_bRingWanted);
}

void AMiniRgrAttackState::SetState_Shoot()
{
	AMiniGameState::SetState_Shoot();
	m_bMessageShown = true;
	if (!GetVehicle() || !GetVehicle()->CmdRequestUserControl())
		return;
	GetCopter()->SetInCopterView(true);
	SetScopeZoomLevel(0.0f, false, false);
}

void AMiniRgrAttackState::ClearState_Shoot()
{
	constexpr float FRAME = 0.1f;
	AMiniGameState::ClearState_Shoot();
	m_bMessageShown = false;
	Copter& copter = *GetCopter();
	if (copter.UserHasControl())
		copter.CmdRemoveUserControl();
	copter.SetInCopterView(false);
	SetScopeZoomLevel(0.0f, false, false);
	copter.UpdateAesthetics(FRAME);
}

void AMiniRgrAttackState::SetState_UserDriveVehicle()
{
	constexpr float FORWARDS = 8.0f;
	AMiniGameState::SetState_UserDriveVehicle();
	GetFollowCamera()->EnableShaking(false);
	GetFollowCamera()->SetForwardsOffsetHack(m_eCameraPosition == CAMERA_POS_ABOVE ? FORWARDS : 0.0f);
}

void AMiniRgrAttackState::ClearState_UserDriveVehicle()
{
	AMiniGameState::ClearState_UserDriveVehicle();
}

// The modes

bool AMiniRgrAttackState::IsShootMode(Mode mode)
{
	return mode >= MODE_SEDATE && mode <= MODE_HEAL;
}

bool AMiniRgrAttackState::IsUtilMode(Mode mode)
{
	return mode >= MODE_RESCUE && mode <= MODE_LURE_CARNIVORE;
}

bool AMiniRgrAttackState::IsValidMode(Mode mode)
{
	return IsUtilMode(mode) || IsShootMode(mode) || mode == MODE_FLY;
}

bool AMiniRgrAttackState::IsAnyShootModeEnabled()
{
	for (int mode = 0; mode < MODE_COUNT; ++mode)
		if (IsShootMode(static_cast<Mode>(mode)) && m_abEnabled[mode])
			return true;
	return false;
}

bool AMiniRgrAttackState::IsAnyUtilModeEnabled()
{
	for (int mode = 0; mode < MODE_COUNT; ++mode)
		if (IsUtilMode(static_cast<Mode>(mode)) && m_abEnabled[mode])
			return true;
	return false;
}

void AMiniRgrAttackState::SetModeEnable(Mode mode, bool isEnabled)
{
	isEnabled = isEnabled && m_abAllowed[mode];
	m_abEnabled[mode] = isEnabled;
	m_oModeHud.SetModeEnabled(mode, isEnabled);
	if (!isEnabled)
		return;
	if (IsUtilMode(mode))
		m_eLastUtilMode = mode;
	else if (IsShootMode(mode))
		m_eLastShootMode = mode;
}

void AMiniRgrAttackState::CheckUpgrades()
{
	const ARangerControllerList& rangers = *AParkManager::GetParkManager()->GetRangerControllerList();
	if (!IsScenario())
		SetModeEnable(MODE_RETIRE, rangers.HaveUpgrade(ARangerControllerList::UPGRADE_RETIRE));
}

void AMiniRgrAttackState::StartShootMode()
{
	if (!IsAnyShootModeEnabled())
	{
		ShowHintMessage(TSystem::GetLocale()->Get(TEXT_NO_SHOOT_MODE), USUAL_TIME);
		return;
	}
	int first = MODE_SEDATE;
	while (!m_abEnabled[first])
		++first;
	SetMode(m_abEnabled[m_eLastShootMode] ? m_eLastShootMode : static_cast<Mode>(first), STATE_USER_DRIVE_VEHICLE,
	        CAMERA_POS_OF_MODE);
}

void AMiniRgrAttackState::StartUtilMode()
{
	if (!IsAnyUtilModeEnabled())
	{
		ShowHintMessage(TSystem::GetLocale()->Get(TEXT_NO_UTIL_MODE), USUAL_TIME);
		return;
	}
	int first = MODE_RESCUE;
	while (!m_abEnabled[first])
		++first;
	SetMode(m_abEnabled[m_eLastUtilMode] ? m_eLastUtilMode : static_cast<Mode>(first), STATE_USER_DRIVE_VEHICLE,
	        CAMERA_POS_OF_MODE);
}

AMiniRgrAttackState::Mode AMiniRgrAttackState::GetNextMode(int step, bool(TSTDCALL* isWanted)(Mode)) const
{
	const int start = static_cast<int>(std::find(std::begin(sm_ceModeOrder), std::end(sm_ceModeOrder), m_eMode) -
	                                   std::begin(sm_ceModeOrder));
	int index = start;
	while (true)
	{
		index += step;
		if (index >= MODE_COUNT)
			index = 0;
		else if (index < 0)
			index = MODE_COUNT - 1;
		const Mode mode = sm_ceModeOrder[index];
		if (index == start)
			return m_eMode;
		if (isWanted(mode) && m_abEnabled[mode])
			return mode;
	}
}

void AMiniRgrAttackState::SetMode(Mode mode, State state, CameraPosition camera)
{
	if (!m_abEnabled[mode])
		return;
	m_ePreviousMode = m_eMode;
	m_eMode = mode;
	m_bLanding = false;
	if (camera == CAMERA_POS_OF_MODE)
		camera = IsUtilMode(mode) ? CAMERA_POS_ABOVE : IsShootMode(mode) ? CAMERA_POS_SHOOTER : CAMERA_POS_BEHIND;
	if (!IsUtilMode(mode) && IsUtilMode(m_ePreviousMode))
		m_eLastUtilMode = m_ePreviousMode;
	if (!IsShootMode(mode) && IsShootMode(m_ePreviousMode))
		m_eLastShootMode = m_ePreviousMode;
	if (mode != MODE_MUSTER && m_ePreviousMode == MODE_MUSTER)
		EnableTargettingRectical(true);
	if (mode != MODE_RESCUE && m_ePreviousMode == MODE_RESCUE)
	{
		m_bRingWanted = false;
		SetUtilModeTargetEnable(false);
	}
	m_bModeHudShown = mode != MODE_FLY;
	if (IsShootMode(mode))
		state = STATE_SHOOT;
	UpdateItemCount();

	switch (mode)
	{
	case MODE_SEDATE:
	case MODE_VACCINATE:
	case MODE_HEAL:
		SetWeapon(Weapons::WEAPON_TRANQUILISER);
		ReloadWeapon();
		break;
	case MODE_RETIRE:
		SetWeapon(Weapons::WEAPON_SNIPER_RIFLE);
		ReloadWeapon();
		break;
	case MODE_RESCUE:
		m_bRingWanted = true;
		SetUtilModeTargetEnable(true);
		break;
	case MODE_MUSTER:
		EnableTargettingRectical(false);
		break;
	case MODE_LURE_HERBIVORE:
		m_bLureForHerbivores = true;
		break;
	case MODE_LURE_CARNIVORE:
		m_bLureForHerbivores = false;
		break;
	default:
		break;
	}

	if (camera != m_eCameraPosition)
		SetStateWithCameraMove(state, camera);
	else if (state != GetState())
		SetState(state);
	HideHintMessage();
	if (m_eMode != MODE_BUSY)
		m_oModeHud.SetCurrentMode(m_eMode);
}

// Each frame

bool AMiniRgrAttackState::OnUpdate(float deltaTime)
{
	AMiniGameState::OnUpdate(deltaTime);
	Copter& copter = *GetCopter();
	const Mode lastShootMode = m_eLastShootMode;
	SetModeEnable(MODE_VACCINATE, AUnitManager::GetUnitManager()->GetDiseaseManager()->NumVaccinesFound() > 0);
	m_eLastShootMode = lastShootMode;

	m_pUtilTarget = nullptr;
	if (!m_oCameraPlayer.IsPlaying())
	{
		if (m_eCameraPosition == CAMERA_POS_MOVING)
			StopCameraMove();
		m_fPulseWait -= deltaTime;
		if (m_eMode == MODE_RESCUE)
			m_pUtilTarget = GetUtilModeTarget();
		else if (m_eMode == MODE_VACCINATE)
			UpdateVaccinateMessage();
		else if (m_eMode == MODE_BUSY)
		{
			if (!copter.IsRescuingVisitor() && m_eCameraPosition == CAMERA_POS_RESCUE)
				StartCameraMove(CAMERA_POS_ABOVE);
			else if (!copter.UserHasControl() && copter.IsUserControlAllowed() && !m_bLanding)
				SetMode(MODE_FLY, STATE_USER_DRIVE_VEHICLE, CAMERA_POS_OF_MODE);
			else if (m_bLanding && copter.IsMiniGameRefuelingFinished())
				ShowHintMessage(TSystem::GetLocale()->Get(TEXT_REFUELED), USUAL_TIME);
			else if (m_bLanding && copter.IsMiniGameRefueling())
				ShowHintMessage(TSystem::GetLocale()->Get(TEXT_REFUELING), USUAL_TIME);
		}
	}

	UpdateContextButtons();
	m_oModeHud.SetVisible(m_bModeHudShown);
	if (m_bModeHudShown)
	{
		UpdateModeHudElement();
		m_oModeHud.Update(deltaTime);
	}
	UpdateItemCount();
	AMiniGameStatsHudElement& stats = *GetMiniGameStatsHud();
	stats.ShowTargets(IsShootMode(m_eMode));
	if (IsShootMode(m_eMode))
		stats.SetNumTargets(NumPossibleTargets());
	stats.ShowVisitors(copter.GetMaxPassengerCount() > 0 &&
	                   (m_abEnabled[MODE_RESCUE] || copter.GetPassengerCount() > 0));
	stats.SetNumVisitors(copter.GetPassengerCount());
	GetTimeLeftHud()->SetTime(copter.GetFuelRemaining());
	stats.SetFuel(copter.GetFuelRemaining(), copter.GetFuelTankSize());
	if (m_eMode == MODE_FLY && CanLand())
		ShowHintMessage(ALocale::FormatTags(TEXT_CAN_LAND), USUAL_TIME);

	// Deviation: the original does these two before each picture, which nothing tells us yet (ARenderer).
	m_oCameraPlayer.Update(deltaTime);
	if (m_bRingShown)
		OnPreRenderEventHandler(this, nullptr, nullptr);
	return true;
}

void AMiniRgrAttackState::UpdateContextButtons()
{
	Commands::eSimJPCommandEnum commands[AGUIGameHUD::CONTEXT_BUTTON_COUNT] = {};
	TLString texts[AGUIGameHUD::CONTEXT_BUTTON_COUNT];
	const Commands::eSimJPCommandEnum leave = m_bExitEnabled ? Commands::COMMAND_BACK : Commands::COMMAND_NONE;
	bool isChanged = true;
	switch (m_eMode)
	{
	case MODE_NONE:
		commands[0] = leave;
		break;
	case MODE_BUSY:
		commands[0] = leave;
		if (m_bLanding)
			commands[2] = Commands::COMMAND_TAKE_OFF;
		break;
	case MODE_FLY:
	{
		commands[0] = leave;
		commands[1] = Commands::COMMAND_LAND;
		const auto& steer = static_cast<AHelicopterSteer&>(GetCopter()->GetSteer());
		const bool isFlying = !steer.IsLanding() && !steer.IsTakingOff() && steer.IsFlying();
		if (IsAnyShootModeEnabled() && isFlying)
			commands[2] = Commands::COMMAND_SHOOT_MODE;
		if (IsAnyUtilModeEnabled() && isFlying)
			commands[3] = Commands::COMMAND_UTIL_MODE;
		break;
	}
	case MODE_RESCUE:
		commands[0] = Commands::COMMAND_FLY_MODE;
		commands[2] = Commands::COMMAND_RESCUE_VISITOR;
		break;
	case MODE_MUSTER:
		commands[0] = Commands::COMMAND_FLY_MODE;
		commands[2] = Commands::COMMAND_USE_MUSTER_AVOID_BEACON;
		break;
	case MODE_LURE_HERBIVORE:
	case MODE_LURE_CARNIVORE:
		commands[0] = Commands::COMMAND_FLY_MODE;
		commands[2] = Commands::COMMAND_DROP_LURE;
		break;
	default:
		commands[0] = Commands::COMMAND_FLY_MODE;
		if (GetState() == STATE_SHOOT)
		{
			commands[2] = Commands::COMMAND_SHOOT;
			texts[2] = TSystem::GetLocale()->Get(m_scaModeName[m_eMode]);
			commands[3] = IsScopeZoomedIn() ? Commands::COMMAND_ZOOM_OUT : Commands::COMMAND_ZOOM_IN;
		}
		else
		{
			isChanged = GetState() == STATE_USER_DRIVE_VEHICLE || GetState() == STATE_END_GAME;
		}
		break;
	}
	if (m_eCameraPosition == CAMERA_POS_MOVING)
	{
		isChanged = true;
		std::fill(std::begin(commands), std::end(commands), Commands::COMMAND_NONE);
	}
	if (!isChanged)
		return;

	// What the third button costs.
	int cost = -1;
	if (m_eMode == MODE_LURE_HERBIVORE)
		cost = AConstants::GetIntConstant(Types::HerbDinoLureCost);
	else if (m_eMode == MODE_LURE_CARNIVORE)
		cost = AConstants::GetIntConstant(Types::CarnDinoLureCost);
	else if (m_eMode == MODE_VACCINATE)
	{
		AUnit* unit = GetShootAimUnit();
		if (unit && !unit->IsUnitDead() && unit->IsDinosaur() && unit->IsSick())
			if (const unsigned int disease = static_cast<AUnitDinosaur*>(unit)->GetDisease())
				cost = static_cast<int>(AUnitManager::GetUnitManager()->GetDiseaseManager()->GetVaccineCost(
				    static_cast<DISEASE_TYPES>(disease)));
	}

	for (int i = 0; i < AGUIGameHUD::CONTEXT_BUTTON_COUNT; ++i)
	{
		const auto button = static_cast<AGUIGameHUD::ContextButton>(i);
		const bool hasText = !texts[i].GetLocalisedString().IsEmpty();
		if (button == AGUIGameHUD::CONTEXT_BUTTON_3 && cost > 0)
		{
			const TLString text = hasText ? texts[i] : Commands::GetCommandString(commands[i]);
			TWString priced = text.GetLocalisedString();
			priced += TWString(" (");
			priced += ALocale::FormatMoney(cost).GetLocalisedString();
			priced += TWString(")");
			GetHUDState().SetContextCommand(button, commands[i], TSystem::GetLocale()->GetTemporary(priced));
		}
		else if (hasText)
		{
			GetHUDState().SetContextCommand(button, commands[i], texts[i]);
		}
		else
		{
			GetHUDState().SetContextCommand(button, commands[i]);
		}
	}
}

// Only the modes of the same kind as the current one.
void AMiniRgrAttackState::UpdateModeHudElement()
{
	const auto isWanted = IsShootMode(m_eMode) ? IsShootMode : IsUtilMode;
	for (int mode = MODE_COUNT - 1; mode >= 0; --mode)
		m_oModeHud.SetModeEnabled(mode, m_abEnabled[mode] && isWanted(static_cast<Mode>(mode)));
}

void AMiniRgrAttackState::UpdateItemCount()
{
	const Copter::ItemType item = GetItemType(m_eMode == MODE_BUSY ? m_ePreviousMode : m_eMode);
	const int count = item == Copter::ITEM_NONE ? 0 : GetCopter()->GetItemCount(item);
	const bool isShown = item != Copter::ITEM_NONE && count != -1;
	GetMiniGameStatsHud()->ShowItems(isShown);
	if (isShown)
		GetMiniGameStatsHud()->SetItems(m_apItemIcons[m_aeItemCountIcon[item]], count,
		                                GetCopter()->GetDefaultItemCount(item));
}

AUnitHelicopterCommon::ItemType AMiniRgrAttackState::GetItemType(Mode mode) const
{
	switch (mode)
	{
	case MODE_SEDATE:
		return Copter::ITEM_SEDATIVE;
	case MODE_RETIRE:
		return Copter::ITEM_BULLET;
	case MODE_VACCINATE:
		return Copter::ITEM_VACCINE;
	case MODE_HEAL:
		return Copter::ITEM_HEALING;
	case MODE_LURE_HERBIVORE:
		return Copter::ITEM_LURE_HERBIVORE;
	case MODE_LURE_CARNIVORE:
		return Copter::ITEM_LURE_CARNIVORE;
	default:
		return Copter::ITEM_NONE;
	}
}

// Messages

void AMiniRgrAttackState::ShowHintMessage(const TLString& text, float seconds)
{
	m_oModeHud.ShowCurrentMode();
	AMiniGameState::ShowHintMessage(text, seconds);
	if (!m_bHintLocked || !IsHintMessageShowing())
		return;
	UpdateHintMessage(0.0f);
	AGUISystem::GetGUISystem()->LockHintMessage();
}

void AMiniRgrAttackState::HideHintMessage()
{
	AMiniGameState::HideHintMessage();
	if (m_bHintLocked)
		AGUISystem::GetGUISystem()->UnlockHintMessage();
}

void AMiniRgrAttackState::ShowOutOfItemMsg(Copter::ItemType item)
{
	Toshi::TLocale& locale = *TSystem::GetLocale();
	TWString text = locale.Get(m_aeOutOfItemMsg[item]).GetLocalisedString();
	text += TWString(" ");
	text += locale.Get(TEXT_OUT_OF_ITEM).GetLocalisedString();
	ShowHintMessage(locale.GetTemporary(text), USUAL_TIME);
}

void AMiniRgrAttackState::UpdateVaccinateMessage()
{
	AUnit* unit = GetShootAimUnit();
	if (!unit || !unit->IsDinosaur() || unit->IsUnitDead())
		return;
	Toshi::TLocale& locale = *TSystem::GetLocale();
	TLString text = locale.Get(TEXT_NOT_SICK);
	if (const unsigned int disease = static_cast<AUnitDinosaur*>(unit)->GetDisease())
	{
		const bool isFound =
		    AUnitManager::GetUnitManager()->GetDiseaseManager()->IsVaccineFound(static_cast<DISEASE_TYPES>(disease));
		text = ALocale::FormatTags(TEXT_VACCINATE, PPropertyValue(locale.Get(jpog::DISEASE_TEXTS[disease])),
		                           PPropertyValue(isFound ? TLString() : locale.Get(TEXT_NO_VACCINE)));
	}
	ShowHintMessage(text, VACCINATE_TIME);
}

// The helicopter

bool AMiniRgrAttackState::CanLand() const
{
	auto* depot = static_cast<AUnitBuilding*>(GetCopter()->GetDepot());
	if (!depot)
		return false;
	TVector3 position;
	TVector3 forward;
	depot->GetHelipadPosition(position, forward, 0);
	return (position - GetCopter()->GetSteer().GetPosition()).MagnitudeSq() < LANDING_RANGE * LANDING_RANGE;
}

void AMiniRgrAttackState::DropLure(LureType type)
{
	const TVector3 position = GetCopter()->GetSteer().GetPosition();
	SetMode(MODE_BUSY, STATE_NONE, m_eCameraPosition);
	GetCopter()->CmdMiniGameDropArtifact(position, type == LURE_CARNIVORE
	                                                   ? AArtifactPlacementState::ARTIFACT_CARNIVORE_LURE
	                                                   : AArtifactPlacementState::ARTIFACT_HERBIVORE_LURE);
}

bool AMiniRgrAttackState::OnCopterMiniGameEvent(Copter*, Copter::MiniGameEvent* event)
{
	const bool isDone =
	    event->m_eState == Copter::MINIGAME_TASK_COMPLETED || event->m_eState == Copter::MINIGAME_TASK_CANCELLED;
	if (isDone && GetCopter()->IsUserControlAllowed())
	{
		if (m_eMode == MODE_BUSY)
			SetMode(m_ePreviousMode, STATE_USER_DRIVE_VEHICLE, CAMERA_POS_OF_MODE);
	}
	else if (isDone || event->m_eState == Copter::MINIGAME_CONTROL_LOST)
	{
		SetMode(MODE_BUSY, STATE_NONE, CAMERA_POS_BEHIND);
		m_bModeHudShown = false;
	}
	return true;
}

bool AMiniRgrAttackState::OnCopterMiniGameEventHandler(AMiniRgrAttackState* state, Copter* copter,
                                                       Copter::MiniGameEvent* event)
{
	return state->OnCopterMiniGameEvent(copter, event);
}
