#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ADemoState.h"
#include "game/AFeatureInfo.h"
#include "game/ALostControllerState.h"
#include "game/AMission.h"
#include "game/AMissionController.h"
#include "game/AModalDialogState.h"
#include "game/AMusicManager.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParkTime.h"
#include "game/ARootStateController.h"
#include "game/AScriptMoveManager.h"
#include "game/AScriptMoveState.h"
#include "game/AStartMenuState.h"
#include "game/AUnit.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitSelection.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"

#include <cmath>

using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector3;

// The functions of missions for time, statistics, the weather, the camera and what the player selects.

namespace
{

constexpr int STATISTIC_VALUE_TOTAL = 1;
constexpr float TRANSITION_DARKEN_TIME = 1.0f;
constexpr float TRANSITION_BLACK_TIME = 0.75f;
constexpr float TRANSITION_BRIGHTEN_TIME = 1.0f;

TPCString GetPooled(const AParam& name)
{
	return TSystem::GetCStringPool()->Get(name.GetString());
}

// Makes the range include the value.
void ExpandRange(float& min, float& max, float value)
{
	if (value < min)
		min = value;
	else if (value > max)
		max = value;
}

} // namespace

// The timer, from 1, and the seconds.
AParam AMission::StartTimer(const AParams& arguments, AParams&)
{
	const int timer = arguments.GetParam(0).GetInt32() - 1;
	if (timer >= 0 && timer < TIMER_COUNT) // the original doesn't check it
		m_afTimers[timer] = arguments.GetParam(1).GetFloat();
	return true;
}

AParam AMission::HasTimerElapsed(const AParams& arguments, AParams&)
{
	const int timer = arguments.GetParam(0).GetInt32() - 1;
	return timer >= 0 && timer < TIMER_COUNT && m_afTimers[timer] <= 0.0f;
}

AParam AMission::EnableMissionTimer(const AParams& arguments, AParams&)
{
	const bool isEnabled = arguments.GetParam(0).GetBool();
	m_oMissionTimer.SetEnabled(isEnabled);
	m_oMissionTimer.SetVisible(isEnabled);
	return true;
}

AParam AMission::StartMissionTimer(const AParams& arguments, AParams&)
{
	m_fMissionTimerEnd = arguments.GetParam(0).GetFloat() + AParkManager::GetParkTime()->GetTotalParkTime();
	return true;
}

AParam AMission::HasMissionTimerElapsed(const AParams&, AParams&)
{
	return m_fMissionTimerEnd <= AParkManager::GetParkTime()->GetTotalParkTime();
}

// The name and which value; -1 for unknown ones.
AParam AMission::GetStatistic(const AParams& arguments, AParams&)
{
	const AParkStatistics& statistics = *AParkManager::GetParkStats();
	const AParkStatistics::StatisticType type = statistics.FindStatisticType(GetPooled(arguments.GetParam(0)));
	float value = -1.0f;
	if (type != AParkStatistics::STATISTIC_COUNT && arguments.GetParam(1).GetInt32() == STATISTIC_VALUE_TOTAL)
		value = statistics.GetStatistic(type).GetTotal();
	return value;
}

// The weather, its probability and the season; both seasons without the last.
AParam AMission::SetWeatherFrequency(const AParams& arguments, AParams&)
{
	AWeatherManager& weather = *AParkManager::GetWeatherManager();
	const auto type = static_cast<AWeatherManager::WEATHERTYPE>(arguments.GetParam(0).GetInt32());
	const auto probability = static_cast<signed char>(arguments.GetParam(1).GetInt32());
	if (arguments.NumParams() < 3)
	{
		weather.SetWeatherProbability(type, AWeatherManager::SEASON_DRY, probability);
		weather.SetWeatherProbability(type, AWeatherManager::SEASON_WET, probability);
	}
	else
	{
		weather.SetWeatherProbability(
		    type, static_cast<AWeatherManager::WEATHERSEASON>(arguments.GetParam(2).GetInt32()), probability);
	}
	return true;
}

AParam AMission::SendWeather(const AParams& arguments, AParams&)
{
	AParkManager::GetWeatherManager()->SetWeather(
	    static_cast<AWeatherManager::WEATHERTYPE>(arguments.GetParam(0).GetInt32()));
	return true;
}

AParam AMission::LockCurrentWeather(const AParams& arguments, AParams&)
{
	AParkManager::GetWeatherManager()->LockCurrentWeatherType(arguments.GetParam(0).GetBool());
	return true;
}

AParam AMission::RemoveTornados(const AParams&, AParams&)
{
	const Toshi::TClass* tornado = Toshi::TClass::Find("AUnitTornado", nullptr);
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End();)
	{
		AUnit* next = unit->Next();
		if (tornado && unit->IsA(*tornado) && !unit->IsDying())
			unit->UnitExitPark();
		unit = next;
	}
	return true;
}

// "Pos" or "Rot". Without one of these the original's result is undefined.
AParam AMission::GetCamera(const AParams& arguments, AParams&)
{
	const ACamera& camera = *jpog::GetCameraManager()->GetActiveCamera();
	const Toshi::TCString& what = arguments.GetParam(0).GetString();
	TVector3 value(0.0f, 0.0f, 0.0f);
	if (what.CompareNoCase("Pos", -1) == 0)
	{
		value = camera.GetPosition();
	}
	else if (what.CompareNoCase("Rot", -1) == 0)
	{
		float angles[3];
		camera.GetOrientation().GetEulerXYZ(angles);
		value.Set(angles);
	}
	return value;
}

// Whether the player has moved the camera far enough: "Pos", "Rot" (in degrees) or "Zoom", the variables with the
// smallest and the largest values so far, and the distance.
AParam AMission::CameraUpdated(const AParams& arguments, AParams& variables)
{
	const ACamera& camera = *jpog::GetCameraManager()->GetActiveCamera();
	const int minIndex = arguments.GetParam(1).GetInt32();
	const int maxIndex = arguments.GetParam(2).GetInt32();
	TVector3 min = variables.GetParam(minIndex).GetVector3();
	TVector3 max = variables.GetParam(maxIndex).GetVector3();
	const Toshi::TCString& what = arguments.GetParam(0).GetString();
	const float distance = arguments.GetParam(3).GetFloat();
	if (what.CompareNoCase("Pos", -1) == 0)
	{
		const TVector3 position = camera.GetFocalPoint();
		ExpandRange(min.x, max.x, position.x);
		ExpandRange(min.z, max.z, position.z);
		if (std::fabs(max.x - min.x) > distance && std::fabs(max.z - min.z) > distance)
			return true;
	}
	else if (what.CompareNoCase("Rot", -1) == 0)
	{
		float angles[3];
		camera.GetOrientation().GetEulerXYZ(angles);
		ExpandRange(min.y, max.y, angles[1]);
		if (std::fabs(max.y - min.y) > (Toshi::TMath::PI / 180.0f) * distance)
			return true;
	}
	else if (what.CompareNoCase("Zoom", -1) == 0)
	{
		ExpandRange(min.y, max.y, camera.GetPosition().y);
		if (std::fabs(max.y - min.y) > distance)
			return true;
	}
	variables.SetParam(minIndex, min);
	variables.SetParam(maxIndex, max);
	return false;
}

AParam AMission::ClearUnitSelections(const AParams&, AParams&)
{
	Toshi::TNodeList<AUnitFactoryUnitType>& types = AUnitManager::GetUnitManager()->GetUnitFactory()->GetUnitList();
	for (AUnitFactoryUnitType* type = types.Begin(); type != types.End(); type = type->Next())
		type->ClearSelectedFlag();
	return true;
}

// Whether the player has selected a unit of the type since ClearUnitSelections. Takes away the selection.
AParam AMission::UnitSelected(const AParams& arguments, AParams&)
{
	const TPCString name = GetPooled(arguments.GetParam(0));
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitFactory()->GetUnitType(name);
	if (!type || !type->BeenSelected())
		return false;
	if (AUnitSelection* selection = AParkManager::GetUnitSelection())
		selection->SetSelectedUnit(nullptr);
	return true;
}

AParam AMission::SetUnitTypeSelectable(const AParams& arguments, AParams&)
{
	const Toshi::TCString& name = arguments.GetParam(0).GetString();
	const bool isSelectable = arguments.GetParam(1).GetBool();
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && name.CompareNoCase(unit->GetTypeInfo()->GetName(), -1) == 0)
			unit->SetSelectable(isSelectable);
	}
	return true;
}

// Moves, turns or zooms the camera to show how it goes. True when that has ended.
AParam AMission::DemoCamera(const AParams& arguments, AParams&)
{
	ARootState& state = jpog::GetRootStateController().GetCurrentGameState();
	if (state.IsA(ALostControllerState::m_sClass) || state.IsA(AStartMenuState::m_sClass))
		return false;
	if (state.IsA(ADemoState::m_sClass))
	{
		if (!static_cast<ADemoState&>(state).IsFinished())
			return false;
		state.RemoveSelf();
		return true;
	}
	const int mode = arguments.GetParam(0).GetInt32();
	if (mode >= ADemoState::DEMO_MOVE && mode <= ADemoState::DEMO_ZOOM)
		state.TransferControl(new ADemoState(static_cast<ADemoState::DEMOMODE>(mode)));
	return false;
}

// The number of the camera's flight, whether the player can stop it, and the mini game that follows. True when it has
// ended.
AParam AMission::PlayTransition(const AParams& arguments, AParams&)
{
	AFeatureInfo& features = jpog::GetFeatureInfo();
	const TPCString saveGame = TSystem::GetCStringPool()->Get("SaveGame");
	const TPCString loadGame = TSystem::GetCStringPool()->Get("LoadGame");
	if (m_uiFlags & FLAG_TRANSITION_ENDED)
	{
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_TRANSITION_ENDED);
		features.SetFeatureAvailable(saveGame, m_bWasSaveAllowed);
		features.SetFeatureAvailable(loadGame, m_bWasLoadAllowed);
		return true;
	}
	if (m_uiFlags & FLAG_TRANSITION_RUNNING)
		return false;
	m_bWasLoadAllowed = features.IsFeatureAllowed(loadGame);
	m_bWasSaveAllowed = features.IsFeatureAllowed(saveGame);
	features.SetFeatureAvailable(saveGame, false);
	features.SetFeatureAvailable(loadGame, false);
	m_uiFlags |= FLAG_TRANSITION_RUNNING;

	AScriptMoveManager& moves = *AParkManager::GetScriptMoveManager();
	const int index = arguments.GetParam(0).GetInt32();
	if (index >= moves.GetNumTransitions())
		return true; // quirk `mission-saving-off`: saving stays off
	ACameraMove::Transition* transition = moves.GetTransition(index);
	const bool isFromHere = arguments.NumParams() < 2 || arguments.GetParam(1).GetBool();
	AMusicManager::GetInstance()->PlayTrack(AMissionController::GetInstance()->GetFlybyMusic(),
	                                        AMusicManager::FLAG_AMBIENT_AFTER, AMusicManager::s_cfFadeLength, true);
	AScriptMoveState* state;
	if (arguments.NumParams() < 3)
	{
		state = new AScriptMoveState(transition, isFromHere, nullptr, TRANSITION_DARKEN_TIME, TRANSITION_BLACK_TIME,
		                             TRANSITION_BRIGHTEN_TIME);
	}
	else
	{
		const int game = arguments.GetParam(2).GetInt32();
		AMiniGameState* next = nullptr;
		if (game >= MINI_GAME_RANGER_ATTACK && game <= MINI_GAME_RANGER_ATTACK_2)
			next = CreateMiniGame(game == MINI_GAME_SAFARI ? MINI_GAME_SAFARI : MINI_GAME_RANGER_ATTACK, true);
		state = new AScriptMoveState(transition, isFromHere, next, TRANSITION_DARKEN_TIME, 0.0f, 0.0f);
	}
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(state);
	m_oTransitionListener.Connect(&state->GetNextDissolveState()->GetDissolveEventEmitter(), this, OnTransitionEnd, 0);
	return false;
}
