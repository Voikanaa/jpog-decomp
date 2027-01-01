#include "game/AMiniSafariState.h"

#include "game/ACamera.h"
#include "game/ADefaultState.h"
#include "game/AGUISystem.h"
#include "game/AGeom.h"
#include "game/AGeomResults.h"
#include "game/ALocale.h"
#include "game/AMiniGameFollowCamera.h"
#include "game/AMusicManager.h"
#include "game/AParam.h"
#include "game/AParkManager.h"
#include "game/APhotoAlbum.h"
#include "game/APrimShapes.h"
#include "game/ARootStateController.h"
#include "game/ASafariSteer.h"
#include "game/AScopeCamera.h"
#include "game/ASelectState.h"
#include "game/ASoundManager.h"
#include "game/AStartMenuState.h"
#include "game/AUnitManager.h"
#include "game/AUnitNNPerception.h"
#include "game/AUnitSelection.h"
#include "game/AUnitVehicle.h"
#include "game/AVisRideComponent.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TInputInterface;
using Toshi::TLString;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;
using Commands = AGUICommands;

JPOG_DEFINE_ABSTRACT_CLASS(AMiniSafariState, AMiniGameState)

float AMiniSafariState::sm_fVisitorsRescueRange = 5.0f;
const TCString AMiniSafariState::sm_sFlags("SafariFlag");
const TCString AMiniSafariState::sm_sCameraLocatorName("Point01");

namespace
{

// Keys; our names.
enum Doodad : int
{
	BUTTON_A = 0x1000D,
	BUTTON_B = 0x1000E,
	BUTTON_X = 0x1000F,
	BUTTON_Y = 0x10010,
	LEFT_STICK = 0x10019,
	VIRTUAL_STICK = 0x20001 // the arrow keys
};

constexpr int SOUND_NOT_POSSIBLE = 0xB;
constexpr int SOUND_LOW_BATTERY = 0x265;
constexpr auto MUSIC_SAFARI = static_cast<AMusic::MUSICID>(0x11);
constexpr float MUSIC_FADE = 0.25f;

constexpr int TEXT_LEAVE_MESSAGE = 0x1080;
constexpr int TEXT_LEAVE_HEADING = 0x1081;
constexpr float LEAVE_TIME = 60.0f;

// The lines of the message.
enum Line : int
{
	LINE_PHOTO_SCORE,
	LINE_PENALTY,
	LINE_SCORE_NEEDED,
	LINE_PHOTOS_LEFT
};
constexpr int TEXT_PHOTOS_LEFT = 0x1415;
constexpr int TEXT_PHOTO_SCORE = 0x1417;
constexpr int TEXT_PENALTY = 0x1418;
constexpr int TEXT_SCORE_NEEDED = 0x1419;
constexpr int MAX_SCORE_NEEDED = 10000;

constexpr int HUD_GAP = 4;
constexpr unsigned int MAX_UNITS = 500;

const float DEGREES = TMath::PI / 180.0f;

TLString GetNumberText(int text, int number)
{
	return ALocale::FormatTags(text, PPropertyValue(number));
}

} // namespace

AMiniSafariState::AMiniSafariState(TManagedPtr<AUnitProxy> owner) : AMiniGameState(owner)
{
}

AMiniSafariState::AMiniSafariState(AUnit* owner) : AMiniGameState(owner)
{
}

AMiniSafariState::~AMiniSafariState()
{
	m_oAbandonListener.Disconnect();
}

AUnitVehicle& AMiniSafariState::GetCar() const
{
	return static_cast<AUnitVehicle&>(*GetOwner());
}

bool AMiniSafariState::IsFlagged(const unsigned short& flag)
{
	return (m_uiFlags & flag) != 0;
}

void AMiniSafariState::SetFlag(const unsigned short& flag, bool isSet)
{
	m_uiFlags = static_cast<unsigned short>(isSet ? m_uiFlags | flag : m_uiFlags & ~flag);
}

void AMiniSafariState::CheatEnableShootMode(const bool& isEnabled)
{
	SetFlag(FLAG_NO_PHOTOS | FLAG_CAN_SHOOT, isEnabled);
}

AParam AMiniSafariState::SetMiniGameParam(const TCString& name, const AParams& arguments, AParams& variables)
{
	if (name.CompareNoCase(sm_sFlags, -1) == 0)
	{
		m_uiFlags = static_cast<unsigned short>(m_uiFlags | arguments.GetParam(1).GetInt32());
	}
	else if (name.CompareNoCase("JeepNotThreat", -1) == 0)
	{
		// Of all cars, as the net belongs to the type.
		auto* inputs = const_cast<float*>(GetCar().GetNNPerception()->GetInputs());
		inputs[1] = arguments.GetParam(1).GetBool() ? 0.0f : 1.0f;
	}
	else if (name.CompareNoCase("JeepsMax", -1) == 0)
	{
		m_oJeepsLeftHud.SetMaxJeeps(arguments.GetParam(1).GetInt32());
	}
	else if (name.CompareNoCase("JeepsRemaining", -1) == 0)
	{
		m_oJeepsLeftHud.SetJeepsRemaining(arguments.GetParam(1).GetInt32());
	}
	else
	{
		AMiniGameState::SetMiniGameParam(name, arguments, variables);
	}
	return {}; // quirk `safari-base-answer`: also for what the base class knows
}

// The state

void AMiniSafariState::OnInsertion()
{
	m_bStatsShown = true;
	AMiniGameState::OnInsertion();
	GetMessageHUD()->Init(); // for the second time
	GetMessageHUD()->EnableInput(true);
	GetMessageHUD()->SetVisible(false);
	EnableWeaponSelection(AShootingUnitComponent::WEAPON_HUNTING_RIFLE, true);
	SetWeapon(AShootingUnitComponent::WEAPON_HUNTING_RIFLE);
	SetExtraBulletsLeft(-1);
	LoadNextRound();
	SetScopeCameraAttachPoint(GetVehicle(), sm_sCameraLocatorName, true);
	m_oJeepsLeftHud.Init();

	if (!jpog::IsMissionRunning() || !jpog::IsMissionAction(-1))
		AMusicManager::GetInstance()->PlayTrack(MUSIC_SAFARI, AMusicManager::FLAG_AMBIENT_AFTER, MUSIC_FADE, true);
}

void AMiniSafariState::OnRemoval()
{
	AMiniGameState::OnRemoval();
	AMusicManager& music = *AMusicManager::GetInstance();
	if (music.GetCurrentTrack() == MUSIC_SAFARI)
		music.EndCurrentTrack();
}

void AMiniSafariState::OnActivate()
{
	m_bStatsShown = true;
	m_bRadarShown = true;
	AMiniGameState::OnActivate();
	if (AParkManager::GetParkManager()->IsEmergencyMode() && !jpog::IsMissionRunning())
		SetFlag(FLAG_NO_PHOTOS | FLAG_CAN_RESCUE | FLAG_CAN_SHOOT, true);
	SetState(STATE_USER_DRIVE_VEHICLE);
	if (!IsFlagged(FLAG_PHOTO_SCORES) && jpog::IsMissionAction(-1) && jpog::IsMissionSafari(-1))
		EnableDinoPhotoScores(false);
	PushOutOfGeometry();
}

void AMiniSafariState::OnDeactivate()
{
	AMiniGameState::OnDeactivate();
}

void AMiniSafariState::ReturnToGame()
{
	ARootStateController& states = jpog::GetRootStateController();
	AUnit* owner = GetOwner();
	const TManagedPtr<AUnitProxy> proxy = jpog::GetUnitProxy(*owner);
	ADefaultState::ChangeCameraOnActivate(false);
	states.ReturnToState(ADefaultState::m_sClass);
	AParkManager::GetUnitSelection()->SetSelectedUnit(owner);
	states.TransferControl(new ASelectState(proxy));
	ADefaultState::ChangeCameraOnActivate(true);
}

bool AMiniSafariState::OnAbandonMessage(AMiniSafariState* state, AMessagePopupState*,
                                        AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand == Commands::COMMAND_YES)
	{
		state->m_oAbandonListener.Disconnect();
		state->ReturnToGame();
	}
	else if (event->m_eCommand == Commands::COMMAND_NO)
	{
		state->SetFlag(FLAG_ASKS, false);
		jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	}
	return true;
}

// Input

bool AMiniSafariState::ProcessCommand(Commands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (IsFlagged(FLAG_ENDLESS))
		return AMiniGameState::ProcessCommand(command, widget);

	AUnitVehicle& car = GetCar();
	switch (command)
	{
	case Commands::COMMAND_CANCEL:
	case Commands::COMMAND_BACK:
	case Commands::COMMAND_CLOSE:
	{
		if (GetState() == STATE_TAKE_PHOTO || GetState() == STATE_SHOOT)
		{
			SetState(STATE_USER_DRIVE_VEHICLE);
			return true;
		}
		if (IsFlagged(FLAG_CANNOT_LEAVE))
		{
			TransferControl(new AStartMenuState());
			return true;
		}
		if (IsScenario() || car.IsJeepInactive())
			break; // leaves without a question
		Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
		auto* popup = new AMessagePopupState(locale.Get(TEXT_LEAVE_HEADING), locale.Get(TEXT_LEAVE_MESSAGE), false,
		                                     Commands::COMMAND_YES, Commands::COMMAND_NO, Commands::COMMAND_NONE,
		                                     Commands::COMMAND_NONE, false, LEAVE_TIME);
		m_oAbandonListener.Disconnect();
		m_oAbandonListener.Connect(&popup->GetResponseEmitter(), this, OnAbandonMessage, 0);
		jpog::GetRootStateController().GetCurrentGameState().TransferControl(popup);
		SetFlag(FLAG_ASKS, true);
		return true;
	}
	case Commands::COMMAND_BEEP_HORN:
		car.BeepHorn();
		return true;
	case Commands::COMMAND_TAKE_PHOTO:
		if (GetState() == STATE_TAKE_PHOTO)
			TakePhoto();
		else if (IsJeepStationary() && !car.IsJeepInactive())
			SetState(STATE_TAKE_PHOTO);
		else
			ASoundManager::GetInstance()->PlaySound(SOUND_NOT_POSSIBLE);
		return true;
	case Commands::COMMAND_RGR_MODE_RESCUE_VISITOR:
		ProcessRescueCommand();
		return true;
	case Commands::COMMAND_SHOOT:
		if (GetState() == STATE_SHOOT)
			break;
		SetState(STATE_SHOOT);
		return true;
	default:
		break;
	}
	return AMiniGameState::ProcessCommand(command, widget);
}

bool AMiniSafariState::ProcessInput_UserDriveVehicle(const TInputInterface::InputEvent* event, AInputMap* map)
{
	if (IsFlagged(FLAG_ASKS))
		return AMiniGameState::ProcessInput_UserDriveVehicle(event, map);

	ASteer& steer = GetCar().GetSteer();
	const int doodad = event->GetDoodad();
	const TInputInterface::EventType type = event->GetEventType();
	const auto drive = [&](float amount)
	{
		constexpr float REPEAT_DELAY = 0.01f;
		if (type == TInputInterface::EVENT_BUTTON_UP)
			return;
		event->GetSource()->StartRepeat(doodad, REPEAT_DELAY, 0.0f);
		steer.Command_Translate(TVector2(0.0f, amount));
	};
	if (type == TInputInterface::EVENT_AXIS_ABSOLUTE)
	{
		if (doodad == VIRTUAL_STICK)
			steer.Command_Translate(TVector2(0.0f, -event->GetMagnitudeFloat(1)));
		if (doodad == VIRTUAL_STICK || doodad == LEFT_STICK)
		{
			steer.Command_Rotate(event->GetMagnitudeFloat(0));
			return true;
		}
	}
	else if (type != TInputInterface::EVENT_AXIS_RELATIVE)
	{
		switch (doodad)
		{
		case BUTTON_A:
			drive(-1.0f);
			return true;
		case BUTTON_X:
			drive(1.0f);
			return true;
		case BUTTON_B:
			SetCameraToReverseAngle(type);
			return true;
		case BUTTON_Y:
			return ProcessMoreInfo(type);
		default:
			break;
		}
	}
	return AMiniGameState::ProcessInput_UserDriveVehicle(event, map);
}

void AMiniSafariState::SetCameraToReverseAngle(const TInputInterface::EventType& type)
{
	if (type == TInputInterface::EVENT_BUTTON_DOWN || type == TInputInterface::EVENT_BUTTON_REPEAT)
	{
		GetFollowCamera()->RotationLockAsOffset(true);
		GetFollowCamera()->InputRotateRight(TMath::PI);
	}
	else if (type == TInputInterface::EVENT_BUTTON_UP)
	{
		GetFollowCamera()->RotationLockAsOffset(false);
	}
}

bool AMiniSafariState::IsJeepStationary()
{
	return std::fabs(GetVehicle()->GetSteer().GetSpeed()) <= TMath::FLOATEPSILON;
}

void AMiniSafariState::ProcessRescueCommand()
{
	const auto refuse = [] { ASoundManager::GetInstance()->PlaySound(SOUND_NOT_POSSIBLE); };
	if (!IsJeepStationary())
		return refuse();
	auto* depot = static_cast<AVisibleUnit*>(GetVehicle()->GetDepot());
	auto& ride = static_cast<AVisRideComponent&>(*depot->GetComponent(AVisRideComponent::m_sClass));
	const auto isFull = [&ride] { return ride.GetTotalVisitorsInRideCount() >= ride.GetMaxVisitorsOnRideCount(); };
	if (isFull())
		return refuse();

	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    GetVehicle()->GetSteer().GetPosition(), sm_fVisitorsRescueRange, count, false, MAX_UNITS, false, nullptr);
	for (unsigned int i = 0; i < count && !isFull(); ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (!unit || !unit->IsVisitor())
			continue;
		auto* visitor = static_cast<AVisibleUnit*>(unit);
		if (ride.IsUnitRescued(visitor) || visitor->IsUnitDead() || visitor->IsDying())
			continue;
		if (!IsScenario() && !static_cast<AVisitorInterface*>(visitor)->IsOffRoad())
			continue;
		ride.RescueUnit(visitor);
		visitor->SetBeingRescued();
	}
}

// Each frame

bool AMiniSafariState::OnUpdate(float deltaTime)
{
	const bool result = AMiniGameState::OnUpdate(deltaTime);
	AUnitVehicle& car = GetCar();
	auto& steer = static_cast<ASafariSteer&>(car.GetSteer());
	if (IsFlagged(FLAG_ENDLESS))
		steer.ResetFuel();

	if (GetState() == STATE_SHOOT)
	{
		UpdateShootStateContextButtons();
		return result;
	}
	if (GetState() == STATE_TAKE_PHOTO)
	{
		if (car.IsJeepInactive())
		{
			SetState(STATE_USER_DRIVE_VEHICLE);
			return result;
		}
		UpdatePhotosLeftMessage();
		if (m_bMoneyPaidShown)
			UpdateMoneyPaidHUD(deltaTime);
		const bool canTakePhoto = m_pPhotoAlbum->PhotoCount() < m_pPhotoAlbum->MaxPhotoCount();
		GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_NONE,
		                                 canTakePhoto ? Commands::COMMAND_TAKE_PHOTO : Commands::COMMAND_NONE,
		                                 Commands::COMMAND_NONE);
		return result;
	}
	if (GetState() != STATE_USER_DRIVE_VEHICLE)
		return result;

	constexpr float LOW_FUEL = 0.25f;
	const float fuel = car.GetNormalisedFuelLeft();
	GetMiniGameStatsHud()->SetFuel(fuel, 1.0f);
	GetMiniGameStatsHud()->SetHealth(car.GetNormalisedHealth());
	if (fuel < LOW_FUEL && !steer.IsFlagSet(ASafariSteer::FLAG_FUEL_WARNING))
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_LOW_BATTERY);
		steer.SetFlag(ASafariSteer::FLAG_FUEL_WARNING);
	}
	if (car.IsJeepInactive())
	{
		SetState(STATE_END_GAME);
		GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_NONE, Commands::COMMAND_NONE,
		                                 Commands::COMMAND_BACK);
	}
	if (IsScenario() && IsFlagged(FLAG_PHOTO_SCORES))
		UpdateScenarioScoreHUD();
	if (IsFlagged(FLAG_JEEPS_LEFT))
		m_oJeepsLeftHud.Update(deltaTime);

	// The camera looks down when there is a building between it and the car.
	AMiniGameFollowCamera& camera = *GetFollowCamera();
	static const float s_fDistance =
	    camera.GetDistance(); // quirk `safari-camera-distance`: only that of the first time
	const TVector3 behind = steer.GetPosition() - steer.GetFacingDir() * s_fDistance;
	const TVector3& place = camera.GetPosition();
	const auto isBuilding = [](const TVector3& position)
	{
		return AParkManager::GetTerrain()->IsObstructedBuilding(
		    static_cast<unsigned int>(static_cast<int>(position.x)),
		    static_cast<unsigned int>(static_cast<int>(position.z)));
	};
	const float angle = camera.GetVertMaxLockAngle();
	camera.LockVertAngle(isBuilding(behind) || isBuilding(place) ? TMath::LERP(angle, DEGREES * -45.0f, 0.25f)
	                                                             : TMath::LERP(angle, -0.4f, 0.1f),
	                     0.0f);
	return result;
}

void AMiniSafariState::UpdateShootStateContextButtons()
{
	GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_NONE, Commands::COMMAND_SHOOT,
	                                 IsScopeZoomedIn() ? Commands::COMMAND_ZOOM_OUT : Commands::COMMAND_ZOOM_IN);
}

void AMiniSafariState::UpdateRadar()
{
	AMiniGameState::UpdateRadar();
	AddProxUnitsToRadar();
	if (GetState() != STATE_USER_DRIVE_VEHICLE || IsFlagged(FLAG_HIDE_DEPOT))
		return;
	if (AUnit* depot = GetCar().GetDepot())
		GetRadarHud()->AddTarget(static_cast<int>(depot->GetUID()), depot->GetSteer().GetPosition(),
		                         ARadarHudElement::Target::SYMBOL_HOME, Toshi::TGUIColour());
}

bool AMiniSafariState::IsValidTarget(AUnit* unit) const
{
	return unit->IsSelectable();
}

// What the player does

void AMiniSafariState::SetState_Shoot()
{
	AMiniGameState::SetState_Shoot();
	AUnitVehicle& car = GetCar();
	HideAllHUDElements();
	AScopeCamera& camera = *GetScopeCamera();
	camera.SetHorizBoundAngle(0.0f);
	camera.SetVertBoundAngleUp(TMath::HALF_PI / 2.0f);
	camera.SetVertBoundAngleDown(TMath::HALF_PI / 1.25f);
	camera.SetFacing(car.GetSteer().GetFacingDir());
	SetCurrentTarget(static_cast<Target*>(nullptr));
	SetScopeZoomScale(1.0f);
	SetScopeZoomLevel(GetScopeZoomLevel(), false, true);
	GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_NONE, Commands::COMMAND_SHOOT,
	                                 Commands::COMMAND_ZOOM_IN);
	car.SoundState_StopEngine();
}

void AMiniSafariState::ClearState_Shoot()
{
	AMiniGameState::SetState_Shoot(); // quirk `safari-clear-shoot`: rather than ClearState_Shoot
	HideAllHUDElements();
}

void AMiniSafariState::SetState_TakePhoto()
{
	AMiniGameState::SetState_TakePhoto();
	HideAllHUDElements();
	GetTimeLeftHud()->SetVisible(true);
	AUnitVehicle& car = GetCar();
	car.SoundState_StopEngine();
	AScopeCamera& camera = *GetScopeCamera();
	camera.SetHorizBoundAngle(0.0f);
	camera.SetVertBoundAngleUp(TMath::HALF_PI / 2.0f);
	camera.SetVertBoundAngleDown(TMath::HALF_PI / 1.25f);
	camera.SetFacing(car.GetSteer().GetFacingDir());
	SetCurrentTarget(static_cast<Target*>(nullptr));
	SetScopeZoomScale(0.5f);
	SetScopeZoomLevel(GetScopeZoomLevel(), false, true);
	GetMessageHUD()->SetLocalisedMessage(GetNumberText(TEXT_PHOTO_SCORE, 0), LINE_PHOTOS_LEFT);
	m_bMessageShown = false;
	ResetMoneyPaidHUD();
	GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_NONE, Commands::COMMAND_TAKE_PHOTO,
	                                 Commands::COMMAND_BACK);
}

void AMiniSafariState::ClearState_TakePhoto()
{
	AMiniGameState::ClearState_TakePhoto();
	HideAllHUDElements();
}

void AMiniSafariState::SetState_UserDriveVehicle()
{
	m_fFollowCameraYaw = 0.0f;
	m_fFollowCameraPitch = DEGREES * -22.0f;
	m_fFollowCameraExtraDistance = 0.0f;
	AMiniGameState::SetState_UserDriveVehicle();
	HideAllHUDElements();
	GetRadarHud()->SetVisible(true);
	GetRadarHud()->EnableInput(true);
	m_bRadarShown = true;
	GetTimeLeftHud()->SetVisible(false);

	AMiniGameStatsHudElement& stats = *GetMiniGameStatsHud();
	stats.ShowFuel(!IsScenario());
	stats.ShowHealth(true);
	m_bStatsShown = true;
	stats.SetVisible(true);
	stats.SetFuel(1.0f, 1.0f);
	stats.SetLowFuelLevel(0.4f);
	stats.ShowHealth(true);
	stats.SetHealth(1.0f);
	stats.GetWidget()->Pack();
	stats.GetWidget()->Layout(-1, -1);
	// Quirk `safari-cars-place`: meant to be at the right, next to the cars that are left, but the original's code
	// takes their width as x.
	const int right = AGUISystem::GetGUISystem()->GetScreen()->GetWidth() - AGUISystem::SCREEN_MARGIN_RIGHT -
	                  stats.GetWidth() - (IsFlagged(FLAG_JEEPS_LEFT) ? 1 : 0);
	stats.SetPosition(right != 0 ? m_oJeepsLeftHud.GetWidth() : 0, AGUISystem::SCREEN_MARGIN_TOP);
	ResetScenarioScoreHUD();

	AUnitVehicle& car = GetCar();
	car.SetState_UserControlled();
	if (!car.SoundState_IsEngineRunning())
		car.SoundState_StartEngine();

	Commands::eSimJPCommandEnum action = Commands::COMMAND_TAKE_PHOTO;
	if (IsFlagged(FLAG_NO_PHOTOS))
		action = IsFlagged(FLAG_CAN_SHOOT) ? Commands::COMMAND_SHOOT : Commands::COMMAND_NONE;
	GetHUDState().SetContextCommands(IsFlagged(FLAG_CANNOT_LEAVE) ? Commands::COMMAND_NONE : Commands::COMMAND_BACK,
	                                 IsFlagged(FLAG_CAN_RESCUE) ? Commands::COMMAND_RGR_MODE_RESCUE_VISITOR
	                                                            : Commands::COMMAND_NONE,
	                                 action, Commands::COMMAND_BEEP_HORN);
	EnableTargettingRectical(false);
	m_oJeepsLeftHud.EnableInput(IsFlagged(FLAG_JEEPS_LEFT));
	m_oJeepsLeftHud.SetVisible(IsFlagged(FLAG_JEEPS_LEFT));
}

void AMiniSafariState::ClearState_UserDriveVehicle()
{
	AMiniGameState::ClearState_UserDriveVehicle();
	HideAllHUDElements();
}

// The HUD

void AMiniSafariState::HideAllHUDElements()
{
	constexpr int GAP = 8;
	for (const int line : {LINE_PHOTOS_LEFT, LINE_PHOTO_SCORE, LINE_PENALTY, LINE_SCORE_NEEDED})
		GetMessageHUD()->SetLocalisedMessage(TLString(), line);
	GetMessageHUD()->SetVisible(false);
	m_bRadarShown = false;
	GetRadarHud()->SetVisible(false);
	GetRadarHud()->EnableInput(false);
	m_bStatsShown = false;
	GetMiniGameStatsHud()->SetVisible(false);
	GetTimeLeftHud()->SetVisible(false);
	GetTimeLeftHud()->SetPosition(AGUISystem::SCREEN_MARGIN_LEFT + GAP, AGUISystem::SCREEN_MARGIN_TOP + GAP);
	GetScoreHud()->SetVisible(false);
	m_oJeepsLeftHud.SetVisible(false);
}

void AMiniSafariState::ResetScenarioScoreHUD()
{
	AMiniGameMsgHudElement& hud = *GetMessageHUD();
	m_bMessageShown = IsScenario() && IsFlagged(FLAG_PHOTO_SCORES);
	hud.SetVisible(m_bMessageShown);
	if (!m_bMessageShown)
		return;
	int x = AGUISystem::GetGUISystem()->GetScreen()->GetWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - hud.GetWidth();
	if (IsFlagged(FLAG_JEEPS_LEFT))
		x -= m_oJeepsLeftHud.GetWidth();
	hud.SetPosition(x - HUD_GAP, AGUISystem::SCREEN_MARGIN_TOP + HUD_GAP);

	APhotoAlbum& album = *AParkManager::GetPhotoAlbum();
	m_iPhotoScore = album.GetAccumulatedPhotoScores();
	m_iPenalty = static_cast<int>(album.GetPenalty());
	m_iScoreNeeded = 0;
	m_iPhotosLeft = album.PhotoCount(); // quirk `safari-photos-left`: the photos that there are, until the first update
	hud.SetLocalisedMessage(GetNumberText(TEXT_PHOTO_SCORE, m_iPhotoScore), LINE_PHOTO_SCORE);
	hud.SetLocalisedMessage(GetNumberText(TEXT_PENALTY, m_iPenalty), LINE_PENALTY);
	hud.SetLocalisedMessage(GetNumberText(TEXT_SCORE_NEEDED, m_iScoreNeeded), LINE_SCORE_NEEDED);
	hud.SetLocalisedMessage(GetNumberText(TEXT_PHOTOS_LEFT, m_iPhotosLeft), LINE_PHOTOS_LEFT);
}

void AMiniSafariState::UpdateScenarioScoreHUD()
{
	const auto update = [this](int& shown, int value, int text, Line line)
	{
		if (value == shown)
			return;
		GetMessageHUD()->SetLocalisedMessage(GetNumberText(text, value), line);
		shown = value;
	};
	APhotoAlbum& album = *AParkManager::GetPhotoAlbum();
	const int score = album.GetAccumulatedPhotoScores();
	update(m_iPhotoScore, score, TEXT_PHOTO_SCORE, LINE_PHOTO_SCORE);
	update(m_iPenalty, static_cast<int>(album.GetPenalty()), TEXT_PENALTY, LINE_PENALTY);
	update(m_iScoreNeeded, std::clamp(album.GetObjectiveScore() - score, 0, MAX_SCORE_NEEDED), TEXT_SCORE_NEEDED,
	       LINE_SCORE_NEEDED);
	update(m_iPhotosLeft, album.MaxPhotoCount() - album.PhotoCount(), TEXT_PHOTOS_LEFT, LINE_PHOTOS_LEFT);
}

// Where the car is

bool AMiniSafariState::PushOutOfGeometry()
{
	constexpr float RADIUS = 1.7f;
	constexpr float RANGE = 20.0f;
	static const APrimSphere s_oSphere(RADIUS);
	static const TVector3 s_oFront(0.0f, -1.0f, 1.2f);
	static const TVector3 s_oRear(0.0f, -1.0f, -1.2f);

	ASteer& steer = GetCar().GetSteer();
	TVector3 position = steer.GetPosition();
	Toshi::TQuaternion rotation;
	rotation.SetVectorDirection(steer.GetFacingDir(), Toshi::TQuaternion::VEC3_ZERO_ROTATION);
	TMatrix44 transform;
	transform.SetFromQuaternion(rotation);
	transform.SetTranslate(position.x, position.y, position.z);
	AGeom front(&s_oSphere, ATransform());
	AGeom rear(&s_oSphere, ATransform());
	const auto place = [&transform](AGeom& geom, const TVector3& offset)
	{
		TMatrix44 matrix = transform;
		matrix.Translate(offset);
		geom.SetTransform(matrix);
	};
	place(front, s_oFront);
	place(rear, s_oRear);

	unsigned int count = 0;
	const AProxUnit* units =
	    AUnitManager::GetUnitManager()->VicinityHashCompare(position, RANGE, count, false, MAX_UNITS, false, nullptr);
	const auto touches = [&front, &rear](const AProxUnit& near)
	{
		if (!near.m_pUnit || !near.m_pUnit->IsBuilding())
			return false;
		const AGeom* geom = near.m_pUnit->GetCollisionGeom();
		AGeomIntersectResult result;
		return geom->FindIntersect(&front, result) || geom->FindIntersect(&rear, result);
	};
	if (std::none_of(units, units + count, touches))
		return false;
	unsigned int x = 0;
	unsigned int z = 0;
	if (!FindEmptyUISquare(position, x, z))
		return false;
	position.x = static_cast<float>(static_cast<int>(x));
	position.z = static_cast<float>(static_cast<int>(z));
	position.y = -AParkManager::GetTerrain()->GetHeightField()->GetHeight(position.x, position.z);
	steer.SetPosition(position);
	return true;
}

// The nearest one that is more than 12 away. Quirk `safari-empty-square`: it finds nothing within 80 of the map's first
// edges, where the unsigned start is a huge number, and a place without any other than nearer ones gives the far corner
// of the map.
bool AMiniSafariState::FindEmptyUISquare(const TVector3& position, unsigned int& x, unsigned int& z)
{
	constexpr unsigned int FAR_AWAY = 1000;
	constexpr unsigned int RANGE = 80;
	constexpr float MIN_DISTANCE_SQ = 144.0f;
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const Toshi::THeightField& field = *terrain.GetHeightField();
	const unsigned int sizeX = terrain.GetSizeX();
	const unsigned int sizeZ = terrain.GetSizeZ();
	x = std::min(FAR_AWAY, sizeX);
	z = std::min(FAR_AWAY, sizeZ);

	const TVector2 centre(position.x, position.z);
	const auto toPlace = [](unsigned int placeX, unsigned int placeZ)
	{ return TVector2(static_cast<float>(static_cast<int>(placeX)), static_cast<float>(static_cast<int>(placeZ))); };
	const auto middleX = static_cast<unsigned int>(TMath::RoundToInt(position.x));
	const auto middleZ = static_cast<unsigned int>(TMath::RoundToInt(position.z));
	const unsigned int endX = std::min(middleX + RANGE, sizeX);
	const unsigned int endZ = std::min(middleZ + RANGE, sizeZ);
	bool isFound = false;
	for (unsigned int i = middleX - RANGE; i < endX; ++i)
	{
		for (unsigned int j = middleZ - RANGE; j < endZ; ++j)
		{
			if (terrain.IsObstructedBuilding(i, j))
				continue;
			const TVector2 place = toPlace(i, j);
			const float y = -field.GetHeight(place.x, place.y);
			if (y <= ASafariSteer::ImpassableMountainHeight() || y >= ASafariSteer::ImpassableWaterDepth())
				continue;
			const float distance = TVector2::DistanceSq(centre, place);
			if (distance < TVector2::DistanceSq(centre, toPlace(x, z)) && distance > MIN_DISTANCE_SQ)
			{
				x = i;
				z = j;
			}
			isFound = true;
		}
	}
	return isFound;
}
