#include "game/AMiniGameState.h"

#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AFeatureInfo.h"
#include "game/AFreeCamera.h"
#include "game/AGUISystem.h"
#include "game/AGeom.h"
#include "game/AInputMap.h"
#include "game/ALocator.h"
#include "game/AMiniGameFollowCamera.h"
#include "game/AParam.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APhotoAlbum.h"
#include "game/ARootStateController.h"
#include "game/AScopeCamera.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ATacMapState.h"
#include "game/ATarget.h"
#include "game/AUnitSelection.h"
#include "game/AUnitStaff.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

#include <iterator>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TInputInterface;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;
using Commands = AGUICommands;

JPOG_DEFINE_ABSTRACT_CLASS(AMiniGameState, AGameState)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x6000A);
constexpr auto HUD_MORE = static_cast<AGUIGameHUD::HUDComponents>(0x1000);

constexpr auto SELECTION_NONE = static_cast<AUnitSelection::UnitSelectionType>(0);
constexpr auto SELECTION_AIM = static_cast<AUnitSelection::UnitSelectionType>(2);

// Keys; our names.
enum Doodad : int
{
	BUTTON_A = 0x1000D,
	BUTTON_B = 0x1000E,
	BUTTON_X = 0x1000F,
	BUTTON_Y = 0x10010,
	LEFT_STICK = 0x10019,
	RIGHT_STICK = 0x1001A,
	VIRTUAL_STICK = 0x20001, // the arrow keys
	MOUSE_LEFT = 0x30001,
	MOUSE_RIGHT = 0x30002,
	WHEEL_FORWARD = 0x30009,
	WHEEL_BACK = 0x3000A,
	MOUSE_MOVE = 0x3000B
};

constexpr int SOUND_ZOOM = 6;
constexpr float WHEEL_ZOOM = 2.0f;
constexpr int HUD_GAP = 4;

bool IsDown(const TInputInterface::InputEvent& event)
{
	return event.GetEventType() == TInputInterface::EVENT_BUTTON_DOWN;
}

bool IsDownOrRepeat(const TInputInterface::InputEvent& event)
{
	return IsDown(event) || event.GetEventType() == TInputInterface::EVENT_BUTTON_REPEAT;
}

float GetDeltaTime()
{
	return jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
}

Toshi::TPCString GetPooled(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

AUnitStaff* GetControlled(AUnit* unit)
{
	return unit && unit->IsControl() ? static_cast<AUnitStaff*>(unit) : nullptr;
}

} // namespace

void AMiniGameState::Features::Forbid()
{
	AFeatureInfo& info = jpog::GetFeatureInfo();
	for (size_t i = 0; i < m_abAllowed.size(); ++i)
	{
		const Toshi::TPCString name = GetPooled(NAMES[i]);
		m_abAllowed[i] = info.IsFeatureAllowed(name);
		info.SetFeatureAllowed(name, false);
	}
}

void AMiniGameState::Features::Restore()
{
	for (size_t i = 0; i < m_abAllowed.size(); ++i)
		jpog::GetFeatureInfo().SetFeatureAllowed(GetPooled(NAMES[i]), m_abAllowed[i]);
}

AMiniGameState::AMiniGameState(TManagedPtr<AUnitProxy> owner)
    : m_fFollowCameraPitch(-TMath::PI * 0.15f), m_pOwner(owner), m_fCurrTargetDrawDistance(TMath::MAXFLOAT),
      m_fOtherTargetDrawDistance(TMath::MAXFLOAT)
{
	Initialise();
}

AMiniGameState::AMiniGameState(AUnit* owner)
    : AMiniGameState(owner ? jpog::GetUnitProxy(*owner) : TManagedPtr<AUnitProxy>())
{
}

AMiniGameState::~AMiniGameState()
{
	while (!m_oTargets.IsEmpty())
		m_oTargets.Remove(m_oTargets.Begin());
	while (!m_oFreeTargets.IsEmpty())
		m_oFreeTargets.Remove(m_oFreeTargets.Begin());
}

void AMiniGameState::Initialise()
{
	for (Target& target : m_aTargets)
		m_oFreeTargets.InsertTail(&target);
	m_oFeatures.m_abAllowed.fill(true);

	for (int& count : m_aiExtraBullets)
		count = -1;
	m_aiBulletsPerMag[AShootingUnitComponent::WEAPON_HUNTING_RIFLE] = 7;

	const TManagedPtr<Toshi::TGUIInterface> gui = AGUISystem::GetGUISystem()->GetGUIInterface();
	const auto find = [&](auto& pictures, const char* const* names)
	{
		for (size_t i = 0; i < std::size(pictures); ++i)
			pictures[i] = gui->FindTextureSection(GetPooled(names[i]));
	};
	find(m_apAimCursor, sm_cazAimCursorTextureNames);
	find(m_apZoomScope, sm_cazZoomScopeTextureNames);
	find(m_apArrows, sm_cazArrowTextureNames);
	find(m_apPhotoFrame, sm_caScopeOverlayTextureNames);
	m_pTargetMark = gui->FindTextureSection(GetPooled(sm_coHighlightRecticalTextureName.GetString(0)));
	m_pBlank = gui->FindTextureSection(GetPooled(sm_coBlankTexture.GetString(0)));

	m_oDestinationColour.m_uiGreen = 0;
	m_oDestinationColour.m_uiBlue = 0;
}

AParam AMiniGameState::SetMiniGameParam(const TCString& name, const AParams& arguments, AParams&)
{
	if (name.CompareNoCase("IsScenario", -1) != 0)
		return AParam(false);
	SetIsScenario(arguments.GetParam(1).GetBool());
	return AParam(true);
}

void AMiniGameState::SetIsScenario(bool isScenario)
{
	m_bScenario = isScenario;
}

bool AMiniGameState::IsScenario() const
{
	return m_bScenario;
}

Toshi::TEmitter<AMiniGameState, AMiniGameState::MiniGameEvent>& AMiniGameState::GetMiniGameEvent()
{
	return m_oMiniGameEmitter;
}

AUnit* AMiniGameState::GetOwner() const
{
	return m_pOwner ? m_pOwner->GetUnit() : nullptr;
}

AUnitStaff* AMiniGameState::GetVehicle() const
{
	return GetControlled(GetOwner());
}

bool AMiniGameState::IsShooting()
{
	return m_eState == STATE_SHOOT;
}

bool AMiniGameState::IsTakingPhoto()
{
	return m_eState == STATE_TAKE_PHOTO;
}

bool AMiniGameState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	bool isUsed = false;
	switch (m_eState)
	{
	case STATE_SHOOT:
		isUsed = ProcessInput_Shoot(event, map);
		break;
	case STATE_USER_DRIVE_VEHICLE:
		isUsed = ProcessInput_UserDriveVehicle(event, map);
		break;
	case STATE_CAMERA:
	case STATE_VIEW:
		isUsed = ProcessInput_View(event, map);
		break;
	case STATE_TAKE_PHOTO:
		isUsed = ProcessInput_TakePhoto(event, map);
		break;
	default:
		break;
	}
	if (!isUsed && IsDownOrRepeat(*event))
	{
		if (event->GetDoodad() == MOUSE_LEFT)
			isUsed = ProcessCommand(m_eLeftMouseCommand, nullptr);
		else if (event->GetDoodad() == MOUSE_RIGHT)
			isUsed = ProcessCommand(m_eRightMouseCommand, nullptr);
	}
	return isUsed || AGameState::ProcessInput(event, map);
}

bool AMiniGameState::ProcessCommand(Commands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	const auto toggle_zoom = [this]
	{
		ScopeZoomToggle();
		if (m_eState == STATE_SHOOT)
			ASoundManager::GetInstance()->PlaySound(SOUND_ZOOM);
	};
	switch (command)
	{
	case Commands::COMMAND_OK:
		return true;
	case Commands::COMMAND_CANCEL:
	case Commands::COMMAND_BACK:
	case Commands::COMMAND_CLOSE:
		RemoveSelf();
		return true;
	case Commands::COMMAND_CLOSEST_TARGET_SELECTION:
		SetCurrentTarget(NearestTarget());
		return true;
	case Commands::COMMAND_NEXT_SELECTION:
		SetCurrentTarget(FindNextTarget(GetCurrentTarget()));
		return true;
	case Commands::COMMAND_PREV_SELECTION:
		SetCurrentTarget(FindPrevTarget(GetCurrentTarget()));
		return true;
	case Commands::COMMAND_ZOOM_IN:
		if (!IsScopeZoomedIn())
			toggle_zoom();
		return true;
	case Commands::COMMAND_ZOOM_OUT:
		if (IsScopeZoomedIn())
			toggle_zoom();
		return true;
	case Commands::COMMAND_ZOOM_TOGGLE:
		toggle_zoom();
		return true;
	case Commands::COMMAND_SHOOT:
		if (m_eState == STATE_SHOOT && GetCurTime() > m_fWaitToShoot)
		{
			ShootWeapon();
			LoadNextRound();
		}
		return true;
	case Commands::COMMAND_TAC_MAP_ACTIVATE:
	{
		AParkManager::GetParkManager()->Pause(true);
		m_bPaused = true;
		auto* map = new ATacMapState;
		map->SetGotoEnabled(false);
		TransferControl(map);
		return true;
	}
	default:
		return AGameState::ProcessCommand(command, widget);
	}
}

bool AMiniGameState::OnUpdate(float deltaTime)
{
	AGameState::OnUpdate(deltaTime);
	++m_iFrame;
	m_fTimeSinceHit += deltaTime;
	m_fTimeSinceMiss += deltaTime;
	UpdateProxUnits();
	UpdateTargets();
	if (m_bCapturing)
		UpdatePhotoCapture();
	UpdateScopeZoom(deltaTime);

	m_pAimUnit = nullptr;
	m_oAimPosition = TVector3::VEC_ZERO;
	m_eAimPart = SHOT_NOTHING;
	if (m_eState == STATE_SHOOT)
	{
		UpdateShootAim(deltaTime);
	}
	else if (m_eState == STATE_TAKE_PHOTO)
	{
		UpdateFlash(deltaTime);
		m_fMoneyTime += deltaTime;
		if (m_bDinoPhotoScores)
			UpdateMoneySlide(deltaTime);
	}

	if (m_fShootAimHudTime > 0.0f)
	{
		m_fShootAimHudTime -= deltaTime;
		if (m_eState != STATE_SHOOT || m_fShootAimHudTime < 0.0f)
			SetShootAimHudVisible(false);
	}

	if (m_bTimeShown)
		m_oTimeLeftHud.SetTime(GetTimeLeft());
	if (m_bScoreShown)
		m_oScoreHud.SetScore(GetScore());
	if (m_bMouseContextShown)
	{
		if (m_eLeftMouseCommand != Commands::COMMAND_NONE || m_eRightMouseCommand != Commands::COMMAND_NONE)
		{
			m_oMouseHud.SetVisible(true);
			m_oMouseHud.SetContextCommand(AMiniGameMouseHudElement::BUTTON_LEFT, m_eLeftMouseCommand);
			m_oMouseHud.SetContextCommand(AMiniGameMouseHudElement::BUTTON_RIGHT, m_eRightMouseCommand);
		}
		else
		{
			m_oMouseHud.SetVisible(false);
		}
	}
	UpdateHintMessage(deltaTime);
	GetMessageHUD()->SetVisible(m_bMessageShown);
	UpdateViewerInfo();
	UpdateArrow();
	if (m_bRadarShown)
		UpdateRadar();

	m_oScoreHud.Update(deltaTime);
	m_oTimeLeftHud.Update(deltaTime);
	m_oRadarHud.Update(deltaTime);
	GetMessageHUD()->Update(deltaTime);
	m_oStatsHud.Update(deltaTime);
	if (m_bDinoPhotoScores)
	{
		for (AMiniGameMsgHudElement& hud : m_aMoneyHuds)
			hud.Update(deltaTime);
	}
	return true;
}

// What the player aims at now.
void AMiniGameState::UpdateShootAim(float deltaTime)
{
	const AGeom* geom = nullptr;
	TVector3 position = TVector3::VEC_ZERO;
	AUnit* unit = jpog::GetTarget()->GetTargettedUnit(GetOwner(), &geom, &position);
	AUnitSelection& selection = *AParkManager::GetUnitSelection();
	if (!unit || !geom)
	{
		m_fAimTime = 0.0f;
		if (selection.GetSelectedUnit() != unit)
		{
			selection.SetSelectedUnit(nullptr);
			selection.SetSelectionType(SELECTION_NONE);
		}
		return;
	}
	m_pAimUnit = jpog::GetUnitProxy(*unit);
	if (!CanShootUnit(unit))
		return;
	if (IsValidTarget(unit))
		SetShootAimHudVisible(true);
	m_fAimTime += deltaTime;
	m_oAimPosition = position;

	m_eAimPart = SHOT_OTHER;
	if (geom->GetName() == GetPooled("Head"))
		m_eAimPart = SHOT_HEAD;
	for (const char* name : {"Body", "Neck", "Tail1", "Tail2"})
	{
		if (geom->GetName() == GetPooled(name))
			m_eAimPart = SHOT_BODY;
	}
	if (selection.GetSelectedUnit() != unit)
	{
		selection.SetSelectedUnit(unit);
		selection.SetSelectionType(SELECTION_AIM);
	}
}

void AMiniGameState::OnInsertion()
{
	AGameState::OnInsertion();
	m_fFadeTime = 0.0f;
	GetHUDState().SetHUD(HUD_COMPONENTS);
	GetHUDState().AddToHUD(HUD_MORE);

	AGUISystem& gui = *AGUISystem::GetGUISystem();
	const auto add = [&gui](AHudElement& element)
	{
		element.Init();
		gui.AddHudElement(&element);
	};
	add(m_oScoreHud);
	add(m_oTimeLeftHud);
	add(m_oRadarHud);
	add(m_oMouseHud);
	add(*GetMessageHUD());
	add(m_oStatsHud);
	for (AMiniGameMsgHudElement& hud : m_aMoneyHuds)
		add(hud);
	m_oUnitSelectionHud.Init();

	AFeatureInfo& features = jpog::GetFeatureInfo();
	m_bSaveAllowed = features.IsFeatureAllowed(GetPooled("SaveGame"));
	m_bLoadAllowed = features.IsFeatureAllowed(GetPooled("LoadGame"));
	features.SetFeatureAllowed(GetPooled("SaveGame"), false);
	features.SetFeatureAllowed(GetPooled("LoadGame"), false);
	m_oFeatures.Forbid();
	m_pPhotoAlbum = AParkManager::GetPhotoAlbum();
}

void AMiniGameState::OnRemoval()
{
	AFeatureInfo& features = jpog::GetFeatureInfo();
	features.SetFeatureAllowed(GetPooled("SaveGame"), m_bSaveAllowed);
	features.SetFeatureAllowed(GetPooled("LoadGame"), m_bLoadAllowed);
	m_oFeatures.Restore();

	AGUISystem& gui = *AGUISystem::GetGUISystem();
	for (AHudElement* element : std::initializer_list<AHudElement*>{&m_oScoreHud, &m_oTimeLeftHud, &m_oRadarHud,
	                                                                &m_oMouseHud, GetMessageHUD(), &m_oStatsHud})
		gui.RemoveHudElement(element);
	for (AMiniGameMsgHudElement& hud : m_aMoneyHuds)
		gui.RemoveHudElement(&hud);
	m_oPaintListener.Disconnect();
	AGameState::OnRemoval();
}

void AMiniGameState::OnActivate()
{
	AGameState::OnActivate();
	m_bActive = true;
	if (m_bPaused)
	{
		AParkManager::GetParkManager()->Pause(false);
		m_bPaused = false;
	}
	jpog::SetPointerVisible(false);
	AParkManager::GetUnitSelection()->SetSelectionType(SELECTION_NONE);
	GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_NONE, Commands::COMMAND_NONE,
	                                 Commands::COMMAND_NONE);

	// At the left, under each other.
	int y = AGUISystem::SCREEN_MARGIN_TOP;
	const auto place = [&y](AHudElement& element)
	{
		element.SetPosition(AGUISystem::SCREEN_MARGIN_LEFT, y);
		y += element.GetHeight() + HUD_GAP;
	};
	if (m_bStatsShown)
		place(m_oStatsHud);
	if (m_bRadarShown)
		place(m_oRadarHud);
	if (m_bScoreShown)
		place(m_oScoreHud);
	// Quirk `game-time-place`: from the middle to the right, as the width is added.
	if (m_bTimeShown)
		m_oTimeLeftHud.SetPosition((AGUISystem::GetGUISystem()->GetScreen()->GetWidth() + m_oTimeLeftHud.GetWidth()) /
		                               2,
		                           AGUISystem::SCREEN_MARGIN_TOP);

	ShowHudElements();
	MiniGameEvent event{MiniGameEvent::MINI_GAME_ACTIVATED};
	m_oMiniGameEmitter.Throw(&event);
	SetCameraType(m_ePreviousCameraType);
	Imp_SetState(m_eState);
}

void AMiniGameState::OnDeactivate()
{
	Imp_ClearState(m_eState);
	jpog::SetPointerVisible(true);
	HideHudElements();
	MiniGameEvent event{MiniGameEvent::MINI_GAME_ENDED};
	m_oMiniGameEmitter.Throw(&event);
	SetCameraType(CAMERA_NONE);
	m_bActive = false;
	HideHintMessage();
}

AMiniGameState::State AMiniGameState::GetState() const
{
	return m_eState;
}

void AMiniGameState::SetState(State state)
{
	Imp_ClearState(m_eState);
	if (!Imp_SetState(state))
		m_eState = STATE_NONE;
}

// Quirk `game-view-state`: neither knows STATE_VIEW.
bool AMiniGameState::Imp_SetState(State state)
{
	switch (state)
	{
	case STATE_NONE:
		m_eState = STATE_NONE;
		return true;
	case STATE_SHOOT:
		SetState_Shoot();
		return true;
	case STATE_CAMERA:
		SetState_Camera();
		return true;
	case STATE_USER_DRIVE_VEHICLE:
		SetState_UserDriveVehicle();
		return true;
	case STATE_START_GAME:
		SetState_StartGame();
		return true;
	case STATE_END_GAME:
		SetState_EndGame();
		return true;
	case STATE_TAKE_PHOTO:
		SetState_TakePhoto();
		return true;
	default:
		return false;
	}
}

bool AMiniGameState::Imp_ClearState(State)
{
	switch (m_eState)
	{
	case STATE_SHOOT:
		ClearState_Shoot();
		return true;
	case STATE_CAMERA:
		ClearState_Camera();
		return true;
	case STATE_USER_DRIVE_VEHICLE:
		ClearState_UserDriveVehicle();
		return true;
	case STATE_START_GAME:
		ClearState_StartGame();
		return true;
	case STATE_END_GAME:
		ClearState_EndGame();
		return true;
	case STATE_TAKE_PHOTO:
		ClearState_TakePhoto();
		return true;
	default:
		return false;
	}
}

void AMiniGameState::SetState_Shoot()
{
	SetCameraType(CAMERA_SCOPE);
	jpog::UseCameraManagerAsTarget(true);
	LoadNextRound();
	m_eState = STATE_SHOOT;
}

void AMiniGameState::ClearState_Shoot()
{
	jpog::UseCameraManagerAsTarget(false);
}

void AMiniGameState::SetState_UserDriveVehicle()
{
	SetCameraType(CAMERA_FOLLOW);
	if (AUnitStaff* vehicle = GetVehicle())
		vehicle->CmdRequestUserControl();
	m_eState = STATE_USER_DRIVE_VEHICLE;
}

void AMiniGameState::ClearState_UserDriveVehicle()
{
	AUnitStaff* vehicle = GetVehicle(); // the original crashes without one
	if (vehicle && vehicle->UserHasControl())
		vehicle->CmdRemoveUserControl();
}

void AMiniGameState::SetState_Camera()
{
	SetCameraType(CAMERA_SCOPE_TOO);
	m_eState = STATE_CAMERA;
}

void AMiniGameState::ClearState_Camera()
{
}

void AMiniGameState::SetState_StartGame()
{
	m_eState = STATE_START_GAME;
}

void AMiniGameState::ClearState_StartGame()
{
}

void AMiniGameState::SetState_EndGame()
{
	m_eState = STATE_END_GAME;
	SetCameraType(CAMERA_FOLLOW);
}

void AMiniGameState::ClearState_EndGame()
{
}

void AMiniGameState::SetState_View()
{
	SetCameraType(CAMERA_SCOPE);
	m_eState = STATE_VIEW;
}

void AMiniGameState::ClearState_View()
{
}

bool AMiniGameState::ProcessInput_Shoot(const TInputInterface::InputEvent* event, AInputMap* map)
{
	AScopeCamera* camera = GetScopeCamera();
	if (!camera)
		return false;
	const int doodad = event->GetDoodad();
	switch (event->GetEventType())
	{
	case TInputInterface::EVENT_BUTTON_DOWN:
	case TInputInterface::EVENT_BUTTON_REPEAT:
		if (doodad == BUTTON_A || doodad == BUTTON_X)
			return ProcessCommand(Commands::COMMAND_SHOOT, nullptr);
		return doodad == BUTTON_B || doodad == BUTTON_Y;
	case TInputInterface::EVENT_AXIS_ABSOLUTE:
		if (doodad != LEFT_STICK && doodad != RIGHT_STICK && doodad != VIRTUAL_STICK)
			return false;
		DoScopeCameraMove(TransformStickInput_MoveScopeCamera(event, map), *camera, doodad == RIGHT_STICK);
		return true;
	case TInputInterface::EVENT_AXIS_RELATIVE:
		if (doodad != MOUSE_MOVE)
			return false;
		DoScopeCameraMove(TransformMouseInput_MoveScopeCamera(event, map), *camera, false);
		return true;
	default:
		return false;
	}
}

bool AMiniGameState::ProcessInput_UserDriveVehicle(const TInputInterface::InputEvent* event, AInputMap*)
{
	ASteer* steer = GetOwner()->GetSteerPointer();
	const int doodad = event->GetDoodad();
	if (IsDownOrRepeat(*event))
	{
		if (doodad == BUTTON_X)
			return ProcessCommand(Commands::COMMAND_NEXT_SELECTION, nullptr);
		if (doodad == BUTTON_A)
			return ProcessCommand(Commands::COMMAND_PREV_SELECTION, nullptr);
		return doodad == BUTTON_B || doodad == BUTTON_Y;
	}
	if (event->GetEventType() != TInputInterface::EVENT_AXIS_ABSOLUTE)
		return false;
	if (doodad == RIGHT_STICK)
	{
		steer->Command_Elevate(event->GetMagnitudeFloat(1));
		steer->Command_Rotate(event->GetMagnitudeFloat(0));
		return true;
	}
	if (doodad == LEFT_STICK)
	{
		steer->Command_Translate(TVector2(event->GetMagnitudeFloat(0), -event->GetMagnitudeFloat(1)));
		return true;
	}
	return false;
}

bool AMiniGameState::ProcessInput_View(const TInputInterface::InputEvent* event, AInputMap* map)
{
	AScopeCamera* camera = GetScopeCamera();
	if (!camera)
		return false;
	const int doodad = event->GetDoodad();
	switch (event->GetEventType())
	{
	case TInputInterface::EVENT_BUTTON_DOWN:
	case TInputInterface::EVENT_BUTTON_REPEAT:
		return ProcessZoomButton(*event, *camera);
	case TInputInterface::EVENT_AXIS_ABSOLUTE:
		if (doodad == RIGHT_STICK)
			DoScopeCameraZoom(-event->GetMagnitudeFloat(1), *camera);
		else if (doodad == LEFT_STICK || doodad == VIRTUAL_STICK)
			DoScopeCameraMove(TransformStickInput_MoveScopeCamera(event, map), *camera, true);
		else
			return false;
		return true;
	case TInputInterface::EVENT_AXIS_RELATIVE:
		if (doodad != MOUSE_MOVE)
			return false;
		DoScopeCameraMove(TransformMouseInput_MoveScopeCamera(event, map), *camera, true);
		return true;
	default:
		return false;
	}
}

// Of the wheel, or a key that then repeats.
bool AMiniGameState::ProcessZoomButton(const TInputInterface::InputEvent& event, AScopeCamera& camera)
{
	const int doodad = event.GetDoodad();
	if (doodad == WHEEL_FORWARD || doodad == WHEEL_BACK)
	{
		if (!IsDown(event))
			return false;
		DoScopeCameraZoom(doodad == WHEEL_FORWARD ? WHEEL_ZOOM : -WHEEL_ZOOM, camera);
		return true;
	}
	if (IsInput(doodad, Commands::COMMAND_ZOOM_IN))
		DoScopeCameraZoom(1.0f, camera);
	else if (IsInput(doodad, Commands::COMMAND_ZOOM_OUT))
		DoScopeCameraZoom(-1.0f, camera);
	else
		return false;
	event.GetSource()->StartRepeat(doodad, 0.0f, 0.0f);
	return true;
}

TVector2 AMiniGameState::TransformMouseInput_MoveScopeCamera(const TInputInterface::InputEvent* event,
                                                             AInputMap* map) const
{
	constexpr float PIXELS = 10.0f;
	const float sensitivity = map->GetProperty(AInputMap::PROPERTY_MOUSE_SENSITIVITY_FP).GetFloat();
	const float x = event->GetMagnitudeFloat(0) / PIXELS;
	const float y = -event->GetMagnitudeFloat(1) / PIXELS;
	const float up = sensitivity * (y * AConstants::GetFloatConstant(AConstantTypes::MiniGameScopeMouseYMult));
	return TVector2(AConstants::GetFloatConstant(AConstantTypes::MiniGameScopeMouseXMult) * x * sensitivity,
	                map->IsFlagSet(AInputMap::FLAG_INVERT_MOUSE_FP) ? -up : up);
}

TVector2 AMiniGameState::TransformStickInput_MoveScopeCamera(const TInputInterface::InputEvent* event,
                                                             AInputMap* map) const
{
	const float sensitivity = map->GetProperty(AInputMap::PROPERTY_STICK_SENSITIVITY_FP).GetFloat();
	const float x = AConstants::GetFloatConstant(AConstantTypes::MiniGameScopeStickXMult) * event->GetMagnitudeFloat(0);
	const float y =
	    -event->GetMagnitudeFloat(1) * AConstants::GetFloatConstant(AConstantTypes::MiniGameScopeStickYMult);
	return TVector2(x * sensitivity, sensitivity * y);
}

// Slower with a zoom.
void AMiniGameState::DoScopeCameraMove(const TVector2& speed, AScopeCamera& camera, bool isView)
{
	const float time = GetDeltaTime();
	const float zoom = GetScopeZoomLevel();
	TVector2 move = speed;
	if (zoom > TMath::FLOATEPSILON)
	{
		const float rest = 1.0f - zoom;
		move.x =
		    rest * speed.x + zoom * speed.x * AConstants::GetFloatConstant(AConstantTypes::MiniGameScopeZoomedXMult);
		move.y =
		    rest * speed.y + zoom * speed.y * AConstants::GetFloatConstant(AConstantTypes::MiniGameScopeZoomedYMult);
	}
	camera.MoveAim(move.x * time, move.y * time, isView);
}

void AMiniGameState::DoScopeCameraZoom(float speed, AScopeCamera&)
{
	constexpr float ZOOM_SPEED = 0.6f;
	float level = GetScopeZoomLevel() + ZOOM_SPEED * speed * GetDeltaTime();
	TMath::Clip(level, 0.0f, 1.0f);
	SetScopeZoomLevel(level, false, true);
}

void AMiniGameState::ScopeZoomToggle()
{
	SetScopeZoomLevel(IsScopeZoomedIn() ? 0.0f : 1.0f, true, false);
}

void AMiniGameState::SetScopeZoomLevel(float level, bool isSmooth, bool isCursorFree)
{
	m_bZooming = isSmooth;
	if (isSmooth)
	{
		m_fZoomProgress = 0.0f;
		m_fZoomTo = level;
		m_fZoomFrom = m_fZoomLevel;
	}
	else
	{
		m_fZoomLevel = level;
	}
	if (AScopeCamera* camera = GetScopeCamera())
	{
		if (!isCursorFree)
			camera->LockAimCursor(level != 0.0f);
		camera->SetFieldOfView(ACamera::DEFAULT_FIELDOFVIEW / (m_fZoomLevel + 1.0f) * m_fZoomScale);
	}
}

void AMiniGameState::UpdateScopeZoom(float deltaTime)
{
	if (!m_bZooming)
		return;
	const float progress = deltaTime * m_fZoomSpeed + m_fZoomProgress;
	if (progress >= 1.0f)
	{
		m_fZoomProgress = 0.0f;
		m_bZooming = false;
		SetScopeZoomLevel(m_fZoomTo, false, false);
		return;
	}
	m_fZoomProgress = progress;
	m_fZoomLevel = TMath::LERP(m_fZoomFrom, m_fZoomTo, m_fZoomProgress);
	if (AScopeCamera* camera = GetScopeCamera())
	{
		camera->LockAimCursor(m_fZoomLevel != 0.0f);
		camera->SetFieldOfView(ACamera::DEFAULT_FIELDOFVIEW /
		                       (m_fZoomLevel + 1.0f)); // quirk `game-zoom-scale`: without the scale
	}
}

void AMiniGameState::SetScopeZoomScale(float scale)
{
	m_fZoomScale = scale;
}

bool AMiniGameState::IsScopeZoomedIn() const
{
	return m_fZoomLevel > 0.0f;
}

float AMiniGameState::GetScopeZoomLevel() const
{
	return m_fZoomLevel;
}

void AMiniGameState::SetScopeCameraAttachPoint(AUnit* unit, const TCString& locator, bool isFollowed)
{
	m_sScopeLocator = locator.GetString(0);
	m_bScopeFollowed = isFollowed;
	if (!unit)
	{
		m_pScopeUnit = nullptr;
		m_pScopeLocator = nullptr;
		return;
	}
	m_pScopeUnit = jpog::GetUnitProxy(*unit);
	m_pScopeLocator = static_cast<AVisibleUnit*>(unit)->GetAnimatableObject()->GetLocatorSet()->GetLocator(locator);
	if (AScopeCamera* camera = GetScopeCamera())
		camera->AttachToUnit(unit, m_sScopeLocator, m_bScopeFollowed, false);
}

AScopeCamera* AMiniGameState::GetScopeCamera() const
{
	ACamera* camera = ACameraManager::GetCameraManager()->GetActiveCamera();
	return camera && camera->IsExactly(AScopeCamera::m_sClass) ? static_cast<AScopeCamera*>(camera) : nullptr;
}

AMiniGameFollowCamera* AMiniGameState::GetFollowCamera() const
{
	ACamera* camera = ACameraManager::GetCameraManager()->GetActiveCamera();
	return camera->IsA(AMiniGameFollowCamera::m_sClass) ? static_cast<AMiniGameFollowCamera*>(camera) : nullptr;
}

AFreeCamera* AMiniGameState::GetFreeCamera() const
{
	ACamera* camera = ACameraManager::GetCameraManager()->GetActiveCamera();
	return camera->IsA(AFreeCamera::m_sClass) ? static_cast<AFreeCamera*>(camera) : nullptr;
}

void AMiniGameState::SetFollowCameraAngle_Vertical(const float& angle)
{
	m_fFollowCameraPitch = angle;
}

void AMiniGameState::SetFollowCameraAngle_Horizontal(const float& angle)
{
	m_fFollowCameraYaw = angle;
}

void AMiniGameState::SetCameraType(CameraType type)
{
	if (type == m_eCameraType && type != CAMERA_NONE)
	{
		UpdateCameraSettings();
		return;
	}
	m_ePreviousCameraType = m_eCameraType;
	m_eCameraType = type;
	const TClass* cameraClass = nullptr;
	switch (type)
	{
	case CAMERA_FOLLOW:
		cameraClass = &AMiniGameFollowCamera::m_sClass;
		break;
	case CAMERA_SCOPE:
	case CAMERA_SCOPE_TOO:
		cameraClass = &AScopeCamera::m_sClass;
		break;
	case CAMERA_FREE:
		cameraClass = &AFreeCamera::m_sClass;
		break;
	default:
		break;
	}
	ACameraManager& manager = *ACameraManager::GetCameraManager();
	if (cameraClass && !manager.GetActiveCamera()->IsExactly(*cameraClass))
		manager.SetCameraType(cameraClass);
	UpdateCameraSettings();
}

void AMiniGameState::UpdateCameraSettings()
{
	constexpr float FREEDOM = 0.3f;
	if (m_eCameraType == CAMERA_FOLLOW)
	{
		AMiniGameFollowCamera* camera = GetFollowCamera();
		if (!camera)
			return;
		camera->LockHorizAngle(m_fFollowCameraYaw - FREEDOM, m_fFollowCameraYaw + FREEDOM, true);
		camera->LockVertAngle(m_fFollowCameraPitch, m_fFollowCameraPitch);
		camera->SetExtraDist(m_fFollowCameraExtraDistance);
		if (AUnit* owner = GetOwner())
		{
			AParkManager::GetUnitSelection()->SetSelectedUnit(owner);
			AParkManager::GetUnitSelection()->SetSelectionType(SELECTION_NONE);
		}
		camera->SetDistance(camera->GetDesiredDist(), true);
	}
	else if (m_eCameraType == CAMERA_SCOPE || m_eCameraType == CAMERA_SCOPE_TOO)
	{
		AScopeCamera* camera = GetScopeCamera();
		if (!camera)
			return;
		if (AUnit* unit = m_pScopeUnit ? m_pScopeUnit->GetUnit() : nullptr)
			camera->AttachToUnit(unit, m_sScopeLocator, m_bScopeFollowed, false);
		camera->SetAutoFieldOfView(false);
		SetScopeZoomLevel(m_fZoomLevel, false, false);
	}
}

// For the radar and the arrow.
void AMiniGameState::UpdateViewerInfo()
{
	AUnit* owner = GetOwner();
	if (!owner)
		return;
	ASteer& steer = owner->GetSteer();
	AScopeCamera* camera = m_eState == STATE_SHOOT ? GetScopeCamera() : nullptr;
	if (!camera)
	{
		m_oViewerPosition = steer.GetPosition();
		m_oViewerFacing = steer.GetFacingDir();
		return;
	}
	m_oViewerPosition = camera->GetPosition();
	camera->GetFacing(m_oViewerFacing);
	m_oViewerFacing.y = 0.0f;
	if (m_oViewerFacing.Magnitude() < TMath::FLOATEPSILON)
		m_oViewerFacing = steer.GetFacingDir();
	else
		m_oViewerFacing.Normalise();
}

float AMiniGameState::GetCurTime() const
{
	return AParkManager::GetParkTime()->GetTotalParkTime();
}

void AMiniGameState::SetEndTime(float time)
{
	m_fEndTime = time;
}

float AMiniGameState::GetEndTime() const
{
	return m_fEndTime;
}

float AMiniGameState::GetTimeLeft() const
{
	const float now = GetCurTime();
	return now < m_fEndTime ? m_fEndTime - now : 0.0f;
}

void AMiniGameState::SetTimeLeft(float seconds)
{
	SetEndTime(GetCurTime() + seconds);
}

void AMiniGameState::BonusTime(float seconds)
{
	m_fEndTime += seconds;
}

void AMiniGameState::TimePenalty(float seconds)
{
	m_fEndTime -= seconds;
}

void AMiniGameState::SetScore(int score)
{
	m_iScore = score;
}

int AMiniGameState::GetScore() const
{
	return m_iScore;
}

void AMiniGameState::BonusScore(int score)
{
	m_iScore += score;
}

void AMiniGameState::ScorePenalty(int score)
{
	m_iScore -= score;
}
