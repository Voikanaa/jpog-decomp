// What the player does with the helicopter; see AMiniRgrAttackState.cpp.

#include "game/AArtifactPlacementState.h"
#include "game/AConstants.h"
#include "game/ADiseaseManager.h"
#include "game/AMiniRgrAttackState.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/AStartMenuState.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/math/TMath.h"

using Toshi::TGUIWidget;
using Toshi::TInputInterface;
using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;
using Commands = AGUICommands;
using Copter = AUnitHelicopterCommon;
using Types = AConstantTypes;
using Weapons = AShootingUnitComponent;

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
	RIGHT_STICK = 0x1001A,
	VIRTUAL_STICK = 0x20001, // the arrow keys
	MOUSE_MOVE = 0x3000B
};

constexpr int SOUND_NOT_POSSIBLE = 0xB;

constexpr int TEXT_NOBODY_TO_RESCUE = 0x144A;
constexpr int TEXT_NO_RESCUE_NEEDED = 0x144B;
constexpr int TEXT_NO_SEAT = 0x144C;
constexpr int TEXT_CANNOT_LAND = 0x1451;
constexpr int TEXT_LURE_BLOCKED = 0x1455;
constexpr int TEXT_NO_MONEY = 0x1458;

constexpr float USUAL_TIME = -1.0f; // of hints

// The speed with which the helicopter turns; slower while the scope is zoomed in.
float GetZoomedSpeed(float speed, float zoom)
{
	if (zoom <= TMath::FLOATEPSILON)
		return speed;
	const double part = zoom;
	return static_cast<float>((1.0 - part) * speed +
	                          part * speed * AConstants::GetFloatConstant(Types::MiniGameScopeZoomedXMult));
}

} // namespace

bool AMiniRgrAttackState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	const int doodad = event->GetDoodad();
	const TInputInterface::EventType type = event->GetEventType();
	// Driving dinosaurs away goes on while its key is held.
	bool isRepeated = IsInput(doodad, Commands::COMMAND_USE_MUSTER_AVOID_BEACON) &&
	                  ProcessCommand(Commands::COMMAND_USE_MUSTER_AVOID_BEACON, nullptr);
	bool isUsed = false;
	if (type == TInputInterface::EVENT_BUTTON_DOWN || type == TInputInterface::EVENT_BUTTON_REPEAT)
	{
		if (doodad == BUTTON_Y)
		{
			isUsed = ProcessCommand(Commands::COMMAND_RGR_MODE_NEXT, nullptr);
		}
		else if (doodad == BUTTON_B)
		{
			isUsed = ProcessCommand(Commands::COMMAND_RGR_MODE_PREV, nullptr);
		}
		else if ((doodad == BUTTON_A || doodad == BUTTON_X) && (IsUtilMode(m_eMode) || IsShootMode(m_eMode)))
		{
			const Commands::eSimJPCommandEnum command =
			    jpog::HudView{jpog::GetRootStateController().GetCurrentHUDState()}.GetCommand(
			        AGUIGameHUD::CONTEXT_BUTTON_3);
			if (command != Commands::COMMAND_NOT_FOUND)
			{
				isUsed = ProcessCommand(command, nullptr);
				isRepeated = command == Commands::COMMAND_USE_MUSTER_AVOID_BEACON;
			}
		}
	}
	if (!isUsed)
		isUsed = AMiniGameState::ProcessInput(event, map);
	if (isUsed && isRepeated)
	{
		const float wait = AConstants::GetFloatConstant(Types::MiniGameRangerPulseWait);
		event->GetSource()->StartRepeat(doodad, wait, wait);
	}
	return isUsed;
}

bool AMiniRgrAttackState::ProcessInput_Shoot(const TInputInterface::InputEvent* event, AInputMap* map)
{
	ASteer& steer = GetCopter()->GetSteer();
	const int doodad = event->GetDoodad();
	const auto look = [&](const TVector2& speed)
	{
		steer.Command_Rotate(GetZoomedSpeed(speed.x, GetScopeZoomLevel()));
		DoScopeCameraMove(speed, *GetScopeCamera(), true);
	};
	switch (event->GetEventType())
	{
	case TInputInterface::EVENT_BUTTON_DOWN:
	case TInputInterface::EVENT_BUTTON_REPEAT:
	{
		const bool isRight = IsInput(doodad, Commands::COMMAND_ROTATE_RIGHT);
		if (!isRight && !IsInput(doodad, Commands::COMMAND_ROTATE_LEFT))
			break;
		steer.Command_Rotate(GetZoomedSpeed(isRight ? 1.0f : -1.0f, GetScopeZoomLevel()));
		event->GetSource()->StartRepeat(doodad, 0.0f, 0.0f);
		return true;
	}
	case TInputInterface::EVENT_AXIS_ABSOLUTE:
		if (doodad == LEFT_STICK || doodad == VIRTUAL_STICK)
		{
			steer.Command_Translate(TVector2(event->GetMagnitudeFloat(0), -event->GetMagnitudeFloat(1)));
			return true;
		}
		if (doodad == RIGHT_STICK)
		{
			if (GetScopeCamera())
				look(TransformStickInput_MoveScopeCamera(event, map));
			return true;
		}
		break;
	case TInputInterface::EVENT_AXIS_RELATIVE:
		if (doodad == MOUSE_MOVE && GetScopeCamera())
		{
			look(TransformMouseInput_MoveScopeCamera(event, map));
			return true;
		}
		break;
	default:
		break;
	}
	return AMiniGameState::ProcessInput_Shoot(event, map);
}

bool AMiniRgrAttackState::ProcessInput_UserDriveVehicle(const TInputInterface::InputEvent* event, AInputMap* map)
{
	ASteer& steer = GetCopter()->GetSteer();
	const int doodad = event->GetDoodad();
	const auto turn = [&steer](const TVector2& speed)
	{ steer.Command_Rotate(speed.x * AConstants::GetFloatConstant(Types::MiniGameFlyMouseSensitivity)); };
	switch (event->GetEventType())
	{
	case TInputInterface::EVENT_BUTTON_DOWN:
	case TInputInterface::EVENT_BUTTON_REPEAT:
	{
		const bool isRight = IsInput(doodad, Commands::COMMAND_ROTATE_RIGHT);
		if (!isRight && !IsInput(doodad, Commands::COMMAND_ROTATE_LEFT))
			break;
		steer.Command_Rotate(isRight ? 1.0f : -1.0f);
		event->GetSource()->StartRepeat(doodad, 0.0f, 0.0f);
		return true;
	}
	case TInputInterface::EVENT_AXIS_ABSOLUTE:
		if (doodad == LEFT_STICK || doodad == VIRTUAL_STICK)
		{
			steer.Command_Translate(TVector2(event->GetMagnitudeFloat(0), -event->GetMagnitudeFloat(1)));
			return true;
		}
		if (doodad == RIGHT_STICK)
		{
			turn(TransformStickInput_MoveScopeCamera(event, map));
			return true;
		}
		break;
	case TInputInterface::EVENT_AXIS_RELATIVE:
		if (doodad == MOUSE_MOVE)
		{
			turn(TransformMouseInput_MoveScopeCamera(event, map));
			return true;
		}
		break;
	default:
		break;
	}
	return AMiniGameState::ProcessInput_UserDriveVehicle(event, map);
}

bool AMiniRgrAttackState::ProcessCommand(Commands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (command == Commands::COMMAND_NOT_FOUND)
		return false;
	if (command == Commands::COMMAND_CANCEL || command == Commands::COMMAND_CLOSE)
		command = Commands::COMMAND_BACK;

	if (m_eMode == MODE_BUSY || m_eMode == MODE_NONE)
	{
		const bool isLeaving = command == Commands::COMMAND_BACK;
		if (command == Commands::COMMAND_START || command == Commands::COMMAND_OBJECTIVES ||
		    (isLeaving && m_bExitEnabled))
		{
			StopCameraMove();
			return AMiniGameState::ProcessCommand(command, widget);
		}
		if (isLeaving)
		{
			TransferControl(new AStartMenuState());
			return true;
		}
		if (command != Commands::COMMAND_TAKE_OFF)
			return false;
		SetMode(MODE_FLY, STATE_USER_DRIVE_VEHICLE, CAMERA_POS_OF_MODE);
	}

	if (IsCameraMoveRunning() && command != Commands::COMMAND_UP && command != Commands::COMMAND_DOWN &&
	    command != Commands::COMMAND_LEFT && command != Commands::COMMAND_RIGHT)
		StopCameraMove();

	const bool isShooting = IsShootMode(m_eMode);
	const bool isUtil = IsUtilMode(m_eMode);
	if (isShooting || isUtil)
	{
		const auto isWanted = isShooting ? IsShootMode : IsUtilMode;
		for (int i = 0; i < MODE_COUNT; ++i)
		{
			const auto mode = static_cast<Mode>(i);
			if (!m_abEnabled[i] || command != sm_ceModeCommand[i] || !isWanted(mode))
				continue;
			SetMode(mode, STATE_USER_DRIVE_VEHICLE, CAMERA_POS_OF_MODE);
			m_oModeHud.ShowAllModes(USUAL_TIME);
			return true;
		}
		if (command == Commands::COMMAND_RGR_MODE_NEXT || command == Commands::COMMAND_RGR_MODE_PREV)
		{
			const int step = command == Commands::COMMAND_RGR_MODE_NEXT ? 1 : -1;
			SetMode(GetNextMode(step, isWanted), STATE_USER_DRIVE_VEHICLE, CAMERA_POS_OF_MODE);
			return true;
		}
	}
	if (command == Commands::COMMAND_NEXT_SELECTION || command == Commands::COMMAND_PREV_SELECTION)
		return true;
	if (m_eMode == MODE_NONE)
		return true;

	if (m_eMode == MODE_FLY)
	{
		switch (command)
		{
		case Commands::COMMAND_BACK:
			if (m_bExitEnabled)
				break;
			TransferControl(new AStartMenuState());
			return true;
		case Commands::COMMAND_SHOOT_MODE:
			StartShootMode();
			return true;
		case Commands::COMMAND_UTIL_MODE:
			StartUtilMode();
			return true;
		case Commands::COMMAND_LAND:
			if (!CanLand())
			{
				Refuse(TEXT_CANNOT_LAND);
				return true;
			}
			SetMode(MODE_BUSY, STATE_NONE, CAMERA_POS_BEHIND);
			m_bModeHudShown = false;
			m_bLanding = true;
			GetCopter()->CmdMiniGameLand(static_cast<AUnitBuilding&>(*GetCopter()->GetDepot()));
			return true;
		default:
			break;
		}
		return AMiniGameState::ProcessCommand(command, widget);
	}

	if ((isShooting || isUtil) && (command == Commands::COMMAND_BACK || command == Commands::COMMAND_FLY_MODE))
	{
		SetMode(MODE_FLY, STATE_USER_DRIVE_VEHICLE, CAMERA_POS_OF_MODE);
		return true;
	}
	if (isShooting && command == Commands::COMMAND_SHOOT && m_eMode == MODE_VACCINATE)
	{
		// Without a vaccine for what it aims at there is only a click.
		AUnit* unit = GetShootAimUnit();
		if (unit && unit->IsDinosaur())
		{
			const auto disease = static_cast<DISEASE_TYPES>(static_cast<AUnitDinosaur*>(unit)->GetDisease());
			if (disease == 0 || !AUnitManager::GetUnitManager()->GetDiseaseManager()->IsVaccineFound(disease))
			{
				ASoundManager::GetInstance()->PlaySound(Weapons::GetEmptyChamberSound(GetWeapon()), 0, 1.0f);
				return true;
			}
		}
	}
	if (isUtil)
	{
		switch (command)
		{
		case Commands::COMMAND_RESCUE_VISITOR:
		{
			if (m_eMode != MODE_RESCUE)
				break;
			Copter& copter = *GetCopter();
			auto* visitor = static_cast<AVisitorInterface*>(static_cast<AVisibleUnit*>(m_pUtilTarget));
			if (copter.GetPassengerCount() >= copter.GetMaxPassengerCount())
			{
				Refuse(TEXT_NO_SEAT);
			}
			else if (!visitor)
			{
				Refuse(TEXT_NOBODY_TO_RESCUE);
			}
			else if (visitor->CanBeRescued() && (IsScenario() || visitor->IsOffRoad()))
			{
				SetMode(MODE_BUSY, STATE_NONE, m_eCameraPosition);
				StartCameraMove(CAMERA_POS_RESCUE);
				copter.CmdMiniGameRescueUnit(m_pUtilTarget);
			}
			else
			{
				Refuse(TEXT_NO_RESCUE_NEEDED);
			}
			return true;
		}
		case Commands::COMMAND_DROP_LURE:
		case Commands::COMMAND_DROP_CARNIVORE_LURE:
		case Commands::COMMAND_DROP_HERBIVORE_LURE:
		{
			if (m_eMode != MODE_LURE_HERBIVORE && m_eMode != MODE_LURE_CARNIVORE)
				break;
			const Copter::ItemType item = GetItemType(m_eMode);
			const int count = GetCopter()->GetItemCount(item);
			const TVector3 position = GetCopter()->GetSteer().GetPosition();
			const int cost =
			    AConstants::GetIntConstant(m_bLureForHerbivores ? Types::HerbDinoLureCost : Types::CarnDinoLureCost);
			if (count == 0)
			{
				ShowOutOfItemMsg(item);
				ASoundManager::GetInstance()->PlaySound(SOUND_NOT_POSSIBLE);
			}
			else if (!AArtifactPlacementState::IsPositionValid(TVector2(position.x, position.z)))
			{
				Refuse(TEXT_LURE_BLOCKED);
			}
			else if (!AParkManager::GetPlayerInfo()->CanCost(cost, APlayerInfo::MONEY_DINOSAURS))
			{
				Refuse(TEXT_NO_MONEY);
			}
			else
			{
				if (count > 0)
					GetCopter()->SetItemCount(item, count - 1);
				DropLure(m_bLureForHerbivores ? LURE_HERBIVORE : LURE_CARNIVORE);
			}
			return true;
		}
		case Commands::COMMAND_USE_MUSTER_AVOID_BEACON:
			if (m_fPulseWait >= 0.0f)
				return true;
			m_fPulseWait = AConstants::GetFloatConstant(Types::MiniGameRangerPulseWait);
			DoAvoidancePulse(
			    static_cast<float>(static_cast<double>(AConstants::GetFloatConstant(Types::MiniGameRangerPulseAngle)) *
			                       TMath::PI / 180.0),
			    AConstants::GetFloatConstant(Types::MiniGameRangerPulseDist));
			return true;
		default:
			break;
		}
	}
	return AMiniGameState::ProcessCommand(command, widget);
}
