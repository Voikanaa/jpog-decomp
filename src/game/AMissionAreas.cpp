#include "game/AAreaTrigger.h"
#include "game/AAvoidBeaconComponent.h"
#include "game/ADefaultState.h"
#include "game/ADinoInfo.h"
#include "game/ADinoLureComponent.h"
#include "game/ADissolveState.h"
#include "game/AHatcheryComponent.h"
#include "game/AMiniGameController.h"
#include "game/AMission.h"
#include "game/AMusterTrigger.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ASteer.h"
#include "game/ATriggerManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitStaff.h"
#include "game/AUnitVehicle.h"
#include "game/AVisRideComponent.h"
#include "game/AVisSafariComponent.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector2;
using Toshi::TVector3;

// The functions of missions for mini games, areas of the map, visitors to rescue and safari cars.

namespace
{

constexpr unsigned char DRIVE_SUBDUED = 4;

TPCString GetPooled(const char* name)
{
	return TSystem::GetCStringPool()->Get(TCString(name));
}

TVector3 GetPosition(AUnit& unit)
{
	TVector3 position;
	unit.GetSteer().GetPosition(position);
	return position;
}

ATrigger* GetTrigger(const AParams& arguments)
{
	return AParkManager::GetTriggerManager()->GetTriggerFromIndex(arguments.GetParam(0).GetInt32());
}

template <class Component> Component* GetComponent(AUnit& unit)
{
	return static_cast<Component*>(static_cast<AVisibleUnit&>(unit).GetComponent(Component::m_sClass));
}

template <class Function> void ForEachLivingUnit(const Function& function)
{
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!unit->IsDying())
			function(*unit);
	}
}

// Calls a function for each living dinosaur.
template <class Function> void ForEachDinosaur(const Function& function)
{
	Toshi::TNodeList<AUnitProxyNode>& nodes =
	    AUnitManager::GetUnitManager()->GetTypeLookupList(AUnitManager::LIST_DINOSAURS);
	for (AUnitProxyNode* node = nodes.Begin(); node != nodes.End(); node = node->Next())
	{
		if (AUnit* unit = node->m_pUnit ? node->m_pUnit->GetUnit() : nullptr)
			function(static_cast<AUnitDinosaur&>(*unit));
	}
}

int CountBuildings(const char* className, bool (*isCounted)(AUnit& unit))
{
	const Toshi::TClass* buildingClass = Toshi::TClass::Find(className, &AUnitBuilding::m_sClass);
	int count = 0;
	ForEachLivingUnit(
	    [&](AUnit& unit)
	    {
		    if (buildingClass && unit.IsBuilding() && unit.IsExactly(*buildingClass) && isCounted(unit))
			    ++count;
	    });
	return count;
}

template <class Function> void ForEachSafariDepot(const Function& function)
{
	const Toshi::TClass* depotClass = Toshi::TClass::Find("AUnitSafariDepot", nullptr);
	ForEachLivingUnit(
	    [&](AUnit& unit)
	    {
		    if (depotClass && unit.IsA(*depotClass))
			    function(unit);
	    });
}

AVisSafariComponent* GetSafari(AUnit* unit)
{
	return unit && unit->IsA(AUnitBuilding::m_sClass) ? GetComponent<AVisSafariComponent>(*unit) : nullptr;
}

void ReturnToDefaultState()
{
	ARootStateController& states = jpog::GetRootStateController();
	if (!states.GetCurrentGameState().IsExactly(ADefaultState::m_sClass))
		states.ReturnToState(ADefaultState::m_sClass);
}

} // namespace

AMiniGameState* AMission::CreateMiniGame(eMiniGame game, bool fadeIn)
{
	if (m_uiFlags & FLAG_DIALOG_OPEN)
		return nullptr;
	m_oMiniGameListener.Disconnect();
	AMiniGameController& games = *AParkManager::GetMiniGameController();
	switch (game)
	{
	case MINI_GAME_SAFARI:
	{
		auto* car = static_cast<AUnitVehicle*>(FindUnit(GetPooled("jeep")));
		if (!car || !car->IsOrderAllowed_Move()) // the original doesn't check that there is one
			return nullptr;
		m_pMiniGameUnit = jpog::GetUnitProxy(*car);
		car->SetState_UserControlled();
		AMiniGameState* state =
		    games.CreateMiniGame(car, AMiniGameController::MINI_GAME_SAFARI, m_iMiniGameParamList, fadeIn);
		if (m_bHasRadarTarget)
			state->SetGenericDestinationTarget(m_pRadarTarget);
		return state;
	}
	case MINI_GAME_RANGER_ATTACK:
	case MINI_GAME_RANGER_ATTACK_2:
	{
		AUnit* helicopter = FindUnit(GetPooled("rgrcopt"));
		if (!helicopter)
			return nullptr;
		m_pMiniGameUnit = jpog::GetUnitProxy(*helicopter);
		ARootState& current = jpog::GetRootStateController().GetCurrentGameState();
		if (current.IsA(AUnitInfoState::m_sClass))
			current.RemoveSelf();
		return games.CreateMiniGame(helicopter, AMiniGameController::MINI_GAME_RANGER_ATTACK, m_iMiniGameParamList,
		                            fadeIn);
	}
	default:
		return nullptr;
	}
}

AParam AMission::StartMiniGame(const AParams& arguments, AParams&)
{
	ReturnToDefaultState();
	AMiniGameState* state = CreateMiniGame(static_cast<eMiniGame>(arguments.GetParam(0).GetInt32()), false);
	if (state) // the original also starts none
		jpog::GetRootStateController().TransferControl(state);
	return state != nullptr;
}

AParam AMission::EndMiniGame(const AParams&, AParams&)
{
	ARootState& state = jpog::GetRootStateController().GetCurrentGameState();
	if (state.IsA(AMiniGameState::m_sClass))
	{
		state.ReturnToState(ADefaultState::m_sClass);
		m_oMiniGameListener.Disconnect();
	}
	return true;
}

AParam AMission::AddMiniGameParam(const AParams& arguments, AParams& variables)
{
	AParkManager::GetMiniGameController()->AddParam(m_iMiniGameParamList, arguments, variables);
	return m_iMiniGameParamList;
}

AParam AMission::SetMiniGameParam(const AParams& arguments, AParams& variables)
{
	AParkManager::GetMiniGameController()->SetParam(m_iMiniGameParamList, arguments, variables);
	return true;
}

AParam AMission::SetCurrentMiniGameParamList(const AParams& arguments, AParams&)
{
	m_iMiniGameParamList = arguments.GetParam(0).GetInt32();
	return true;
}

AParam AMission::SetDefaultMiniGameParamList(const AParams& arguments, AParams&)
{
	AParkManager::GetMiniGameController()->SetDefaultParamList(arguments.GetParam(0).GetInt32());
	return true;
}

AParam AMission::ClearAllMiniGameParams(const AParams&, AParams&)
{
	AParkManager::GetMiniGameController()->ClearAllParams();
	return true;
}

// Once after each game.
AParam AMission::HasMiniGameEnded(const AParams&, AParams&)
{
	const bool hasEnded = (m_uiFlags & FLAG_MINI_GAME_ENDED) != 0;
	m_uiFlags &= ~static_cast<unsigned int>(FLAG_MINI_GAME_ENDED);
	return hasEnded;
}

AParam AMission::IsMiniGameUnitDestroyed(const AParams&, AParams&)
{
	const bool isDestroyed = (m_uiFlags & FLAG_MINI_GAME_UNIT_DESTROYED) != 0;
	m_uiFlags &= ~static_cast<unsigned int>(FLAG_MINI_GAME_UNIT_DESTROYED);
	return isDestroyed;
}

// The unit that the radar of the next mini game shows. Quirk `mission-radar`: the original also wants to tell a running
// game, but it looks for that in the wrong object.
AParam AMission::SetGenericDestRadarTarget(const AParams& arguments, AParams& variables)
{
	m_bHasRadarTarget = true;
	AUnitManager::GetUnitManager()->UnitRetrieveByUID(
	    static_cast<unsigned int>(jpog::MissionHelpers::GetVarInt(arguments, 0, variables)), m_pRadarTarget);
	return true;
}

AParam AMission::RemoveGenericDestRadarTarget(const AParams&, AParams&)
{
	m_bHasRadarTarget = false;
	return true;
}

// The number of the car or the helicopter; -1 if there is none.
AParam AMission::RetrieveMiniGameUnitID(const AParams&, AParams&)
{
	const AUnit* unit = m_pMiniGameUnit ? m_pMiniGameUnit->GetUnit() : nullptr;
	return unit ? static_cast<int>(unit->GetUID()) : -1;
}

AParam AMission::TriggerConditionMet(const AParams& arguments, AParams&)
{
	ATrigger* trigger = GetTrigger(arguments);
	return trigger && trigger->IsTriggered();
}

AParam AMission::GetDinoTypeCountInArea(const AParams& arguments, AParams&)
{
	auto* trigger = static_cast<AMusterTrigger*>(GetTrigger(arguments));
	return trigger ? trigger->GetDinoCount(TSystem::GetCStringPool()->Get(arguments.GetParam(1).GetString())) : 0;
}

// Does nothing in the original.
AParam AMission::SetAreaTriggerColour(const AParams&, AParams&)
{
	return 0;
}

void jpog::MissionHelpers::SetMusterArrowTarget(AMission& mission, const TVector2& position)
{
	AParams setting(4);
	setting.SetParam(0, TCString("SetMusterArrowTarget"));
	setting.SetParam(1, position.x);
	setting.SetParam(2, 0.0f);
	setting.SetParam(3, position.y);
	AParkManager::GetMiniGameController()->SetParam(mission.m_iMiniGameParamList, setting, AParams(0));
}

AParam AMission::SetMusterTargetToAreaCentre(const AParams& arguments, AParams&)
{
	if (auto* trigger = static_cast<AAreaTrigger*>(GetTrigger(arguments)))
	{
		TVector2 centre = TVector2::VEC_ZERO;
		for (int corner = 0; corner < 4; ++corner)
			centre.Add(trigger->GetAreaTrigger().GetPosition(corner));
		centre.Multiply(0.25f);
		jpog::MissionHelpers::SetMusterArrowTarget(*this, centre);
	}
	return 0;
}

AParam AMission::SetMusterTarget(const AParams& arguments, AParams&)
{
	if (const auto* trigger = static_cast<AAreaTrigger*>(GetTrigger(arguments)))
		jpog::MissionHelpers::SetMusterArrowTarget(*this, trigger->GetTargetPos());
	return 0;
}

// Those of a set of species: the ones in the area fall asleep and the others wake up.
AParam AMission::SedateDinosOnTriggerArea(const AParams& arguments, AParams&)
{
	auto* trigger = static_cast<AAreaTrigger*>(GetTrigger(arguments));
	if (!trigger)
		return 1;
	const int set = arguments.GetParam(1).GetInt32();
	ForEachDinosaur(
	    [&](AUnitDinosaur& dinosaur)
	    {
		    if (!IsSpeciesInSet(set, dinosaur.GetDinoInfo()))
			    return;
		    const TVector3 position = GetPosition(dinosaur);
		    const bool isInside =
		        trigger->GetAreaTrigger().IsInsideBox(TVector2(position.x, position.z), 0.0f, TVector2::VEC_ZERO);
		    const bool isSubdued = dinosaur.GetCurrentDrive() == DRIVE_SUBDUED;
		    if (isInside && !isSubdued)
			    dinosaur.SubdueDino(Toshi::TMath::MAXFLOAT);
		    else if (!isInside && isSubdued)
			    dinosaur.SubdueDino(0.0f);
	    });
	return 0;
}

// The number of a visitor who only appears in missions; 0 if there is none.
AParam AMission::FindSpecialVisitor(const AParams&, AParams&)
{
	Toshi::TNodeList<AUnitProxyNode>& nodes =
	    AUnitManager::GetUnitManager()->GetTypeLookupList(AUnitManager::LIST_VISITORS);
	for (AUnitProxyNode* node = nodes.Begin(); node != nodes.End(); node = node->Next())
	{
		auto* visitor = static_cast<AVisitorInterface*>(node->m_pUnit ? node->m_pUnit->GetUnit() : nullptr);
		if (visitor && visitor->GetVisitorTypeInfo().IsSpecial())
			return static_cast<int>(visitor->GetUID());
	}
	return 0;
}

AParam AMission::NumHatcheriesOperating(const AParams&, AParams&)
{
	return CountBuildings("AUnitHatchery",
	                      [](AUnit& unit)
	                      {
		                      const auto* hatchery = GetComponent<AHatcheryComponent>(unit);
		                      return hatchery && hatchery->IsDinoProductionEnabled();
	                      });
}

AParam AMission::NumBeaconsOperating(const AParams&, AParams&)
{
	return CountBuildings("AUnitAvoidBeacon",
	                      [](AUnit& unit)
	                      {
		                      const auto* beacon = GetComponent<AAvoidBeaconComponent>(unit);
		                      return beacon && !beacon->IsDamaged();
	                      });
}

// Whether the park has each of the buildings that this mission needs. Quirk `mission-focus-dying`: also those that are
// dying.
AParam AMission::FocusRequirementsMet(const AParams&, AParams&)
{
	static constexpr const char* TYPES[] = {"carnfdsp", "herbfdsp", "viewplat", "vent", "kiosk", "toilet"};
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (const char* name : TYPES)
	{
		const TPCString type = GetPooled(name);
		bool isFound = false;
		for (AUnit* unit = units.Begin(); unit != units.End() && !isFound; unit = unit->Next())
			isFound = unit->IsBuilding() && type == unit->GetTypeInfo()->GetTypeName();
		if (!isFound)
			return false;
	}
	return true;
}

AParam AMission::IsUnitBeingRescued(const AParams& arguments, AParams& variables)
{
	AUnit* unit = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	return unit && unit->IsA(AVisitorInterface::m_sClass) && unit->IsBeingRescued();
}

AParam AMission::IsUnitRescued(const AParams& arguments, AParams& variables)
{
	AUnit* unit = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	return unit && unit->IsA(AVisitorInterface::m_sClass) && unit->HasBeenRescued();
}

AParam AMission::ForceLeavePark(const AParams& arguments, AParams& variables)
{
	AUnit* unit = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	if (unit && unit->IsA(AVisitorInterface::m_sClass))
		static_cast<AVisitorInterface*>(unit)->ForceLeavePark();
	return 0;
}

AParam AMission::IsJeepAtDepot(const AParams& arguments, AParams& variables)
{
	const AVisSafariComponent* safari = GetSafari(jpog::MissionHelpers::GetVarUnit(arguments, 0, variables));
	return safari && safari->GetState() == AVisSafariComponent::SAFARI_AT_DEPOT;
}

// Also true without a building.
AParam AMission::IsJeepDestroyed(const AParams& arguments, AParams& variables)
{
	const AVisSafariComponent* safari = GetSafari(jpog::MissionHelpers::GetVarUnit(arguments, 0, variables));
	return !safari || safari->GetState() == AVisSafariComponent::SAFARI_DESTROYED;
}

AParam AMission::DinoLureEmitGasNow(const AParams&, AParams&)
{
	const TPCString type = GetPooled("lurebld");
	ForEachLivingUnit(
	    [&](AUnit& unit)
	    {
		    if (type == unit.GetTypeInfo()->GetTypeName())
			    GetComponent<ADinoLureComponent>(unit)->Command_EmitGasNow();
	    });
	return 0;
}

AParam AMission::SetAvoidBeaconInstRecharge(const AParams& arguments, AParams&)
{
	const bool isInstant = arguments.GetParam(0).GetBool();
	const TPCString type = GetPooled("abeacbld");
	ForEachLivingUnit(
	    [&](AUnit& unit)
	    {
		    if (type == unit.GetTypeInfo()->GetTypeName())
			    GetComponent<AAvoidBeaconComponent>(unit)->SetInstantRecharge(isInstant);
	    });
	return 0;
}

AParam AMission::SetUnitUserControlEnable(const AParams& arguments, AParams& variables)
{
	AUnit* unit = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	if (unit && unit->IsA(AUnitStaff::m_sClass))
		static_cast<AUnitStaff*>(unit)->AllowUserControl(arguments.GetParam(1).GetBool());
	return 0;
}

// Whether a ranger helicopter is close to a dinosaur of the species. Quirk `mission-target-distance`: the distance is a
// square.
AParam AMission::IsCurrentTarget(const AParams& arguments, AParams&)
{
	AUnit* helicopter = FindUnit(GetPooled("rgrcopt"));
	if (!helicopter)
		return false;
	const TPCString species = TSystem::GetCStringPool()->Get(arguments.GetParam(0).GetString());
	const float distance = arguments.GetParam(1).GetFloat();
	bool isTarget = false;
	ForEachDinosaur(
	    [&](AUnitDinosaur& dinosaur)
	    {
		    if (dinosaur.GetDinoInfo()->GetTypeName() == species &&
		        TVector3::DistanceSq(GetPosition(dinosaur), GetPosition(*helicopter)) < distance)
			    isTarget = true;
	    });
	return isTarget;
}

// Once after each safari.
AParam AMission::HasSafariJeepReturned(const AParams&, AParams&)
{
	const bool hasReturned = (m_uiFlags & FLAG_SAFARI_RETURNED) != 0;
	m_uiFlags &= ~static_cast<unsigned int>(FLAG_SAFARI_RETURNED);
	return hasReturned;
}

AParam AMission::SetAllSafariDepotsAutoSpawn(const AParams&, AParams&)
{
	ForEachSafariDepot([](AUnit& depot) { GetComponent<AVisRideComponent>(depot)->SetStartRideWithoutVisitors(true); });
	return true;
}

// The argument is the angle in degrees to the front of the building, 0 without one.
AParam AMission::ResetDeadJeeps(const AParams& arguments, AParams&)
{
	const float angle = arguments.NumParams() > 0 ? Toshi::TMath::PI / 180.0f * arguments.GetParam(0).GetFloat() : 0.0f;
	ForEachSafariDepot([&](AUnit& depot)
	                   { GetComponent<AVisSafariComponent>(depot)->SpawnDeadJeepInFrontOfDepot(angle); });
	return true;
}

void jpog::MissionHelpers::SetJeepSetting(AMission& mission, const char* name, int count)
{
	AParams setting(2);
	setting.SetParam(0, TCString(name));
	setting.SetParam(1, count);
	AParkManager::GetMiniGameController()->SetParam(mission.m_iMiniGameParamList, setting, AParams(0));
}

AParam AMission::SetJeepsAvailable(const AParams& arguments, AParams& variables)
{
	jpog::MissionHelpers::SetJeepSetting(*this, "JeepsMax", jpog::MissionHelpers::GetVarInt(arguments, 0, variables));
	return true;
}

AParam AMission::SetJeepsRemaining(const AParams& arguments, AParams& variables)
{
	jpog::MissionHelpers::SetJeepSetting(*this, "JeepsRemaining",
	                                     jpog::MissionHelpers::GetVarInt(arguments, 0, variables));
	return true;
}

// Starts the safari again with a new car. A script calls it until it gives true.
AParam AMission::FadeOutAndRespawnJeep(const AParams& arguments, AParams& variables)
{
	if (AParkManager::GetParkManager()->IsPaused() || (m_uiFlags & FLAG_RESPAWN_RUNNING))
		return false;
	if (m_uiFlags & FLAG_RESPAWN_ENDED)
	{
		ResetDeadJeeps(arguments, variables);
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_RESPAWN_ENDED);
		m_oRespawnListener.Disconnect();
		return true;
	}
	auto* car = static_cast<AUnitVehicle*>(FindUnit(GetPooled("jeep")));
	if (!car)
		return false; // the original doesn't check it
	m_uiFlags |= FLAG_RESPAWN_RUNNING;
	m_pMiniGameUnit = jpog::GetUnitProxy(*car);
	car->SetState_UserControlled();
	AMiniGameState* next = AParkManager::GetMiniGameController()->CreateMiniGame(
	    car, AMiniGameController::MINI_GAME_SAFARI, m_iMiniGameParamList, true);
	auto* dissolve = new ADissolveState(next, 1.0f, 0.75f, 0.0f);
	ReturnToDefaultState();
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(dissolve);
	m_oRespawnListener.Connect(&dissolve->GetDissolveEventEmitter(), this, OnDissolveEnd, 0);
	return false;
}
