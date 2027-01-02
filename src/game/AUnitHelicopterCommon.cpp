#include "game/AUnitHelicopterCommon.h"

#include "common/layout.h"
#include "game/AAccessor.h"
#include "game/AActualStaffController.h"
#include "game/AAnimatableObject.h"
#include "game/AConstants.h"
#include "game/AHelicopterSteer.h"
#include "game/ALocator.h"
#include "game/AParkManager.h"
#include "game/ARangerControllerList.h"
#include "game/ASaveData.h"
#include "game/AShootingUnitComponent.h"
#include "game/ASoundManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>
#include <limits>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

// What the pilot says (places in Sound.ini).
constexpr unsigned int VOICE_FUEL_IS_LOW = 0x261;
constexpr unsigned int VOICE_RAIN = 0x262;
constexpr unsigned int VOICE_STORM = 0x263;
constexpr unsigned int VOICE_RETURNING = 0x264;

constexpr int NO_LIMIT = -1;

ARangerControllerList& GetRangers()
{
	return *AParkManager::GetParkManager()->GetRangerControllerList();
}

} // namespace

const float AUnitHelicopterCommon::sm_cfLandCooldownPeriod = 5.0f;
const float AUnitHelicopterCommon::sm_cfRequestCooldownPeriod = 5.0f;
const TCString AUnitHelicopterCommon::sm_coShooterPelvisLocatorName("h");
const int AUnitHelicopterCommon::scm_aLocaleTasks[NUM_THOUGHTS] = {
    0x241E, 0x241F, 0x2420, 0x2420, 0x2420, 0x2421, 0x2421, 0x2422, 0x2423, 0x2424, 0x2425, 0x2426,
    0x2426, 0x2426, 0x2427, 0x2427, 0x2428, 0x2429, 0x242A, 0x242B, 0x242C, 0x242D, 0x242E};
const int AUnitHelicopterCommon::scm_aLocaleComments[NUM_THOUGHTS] = {
    0x242F, 0x2430, 0x2432, 0x2433, 0x2431, 0x2434, 0x2435, 0x2436, 0x2437, 0x2438, 0x2439, 0x243A,
    0x243B, 0x243C, 0x243D, 0x243E, 0x243F, 0x2440, 0x2441, 0x2442, 0x2443, 0x2444, 0x242E};
AWeatherManager::WEATHERTYPE AUnitHelicopterCommon::sm_eLastWeatherSoundPlayed =
    static_cast<AWeatherManager::WEATHERTYPE>(5); // none
AUnitOrders* AUnitHelicopterCommon::ms_poUnitOrders;
AAccessorTable AUnitHelicopterCommon::sm_oAccessorTable;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AUnitHelicopterCommon, AUnitHelicopter, 0x40000)
JPOG_DEFINE_CREATE_FUNCTIONS(AUnitHelicopterCommon)

void AUnitHelicopterCommon::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(AUnit::StaticGetAccessorTable());
	const auto addValue = [](const char* name, void (AUnitHelicopterCommon::*get)(PPropertyValue&))
	{ sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr, nullptr, nullptr); };
	addValue("Task", &AUnitHelicopterCommon::GetHelicopterTask);
	addValue("Comment", &AUnitHelicopterCommon::GetHelicopterComment);
	StaticGetOrders();
}

void AUnitHelicopterCommon::DeinitialiseStatic()
{
}

AUnitHelicopterCommon::AUnitHelicopterCommon()
    : m_oMiniGameEmitter(this), m_bUserControl(false), m_bShouldStayAtDepot(false), m_pServiceTarget(nullptr),
      m_pShooter(nullptr), m_eState(STATE_IDLE), m_fWaitCooldown(-1.0f), m_bMiniGameRunning(false), m_bBusy(false),
      m_bShouldReturnToDepot(false), m_bBadWeather(false), m_bMaintenanceNeeded(false), m_fPassengerWait(-1.0f),
      m_bMiniGameRefueling(false), m_bMiniGameRefueled(false)
{
	std::fill(std::begin(m_aiItemCounts), std::end(m_aiItemCounts), NO_LIMIT);
	std::fill(std::begin(m_aiDefaultItemCounts), std::end(m_aiDefaultItemCounts), NO_LIMIT);
	const int herbivoreLures = AConstants::GetIntConstant(AConstantTypes::RangerDefaultItemCountLureHerb);
	const int carnivoreLures = AConstants::GetIntConstant(AConstantTypes::RangerDefaultItemCountLureCarn);
	SetDefaultItemCount(ITEM_LURE_HERBIVORE, herbivoreLures);
	SetDefaultItemCount(ITEM_LURE_CARNIVORE, carnivoreLures);
	SetItemCount(ITEM_LURE_HERBIVORE, herbivoreLures);
	SetItemCount(ITEM_LURE_CARNIVORE, carnivoreLures);
}

AUnitHelicopterCommon::~AUnitHelicopterCommon() = default;

void AUnitHelicopterCommon::OnDestroy()
{
	if (m_pShooter)
		AUnitManager::GetUnitManager()->DestroyUnit(DetachShooterUnit());
	ClearBusyFlag();
	UnclaimTask();
	AUnitHelicopter::OnDestroy();
}

AAccessorTable* AUnitHelicopterCommon::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AUnitHelicopterCommon::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

// Saved games

bool AUnitHelicopterCommon::Serialise(ASaveData& data)
{
	AUnitHelicopter::Serialise(data);
	data.PutValue("ShouldReturnToDepot", m_bShouldReturnToDepot);
	data.PutValue("ShouldStayAtDepot", m_bShouldStayAtDepot);
	AUnitManager::GetUnitManager()->SerialiseUnitPtr(data, m_pShooter);
	int target = GetRangers().GetSerialisationReference(m_pServiceTarget);
	data.PutValue("ServiceTargetId", target);
	data.PutValue("State", m_eState);
	data.PutValue("WaitCooldown", m_fWaitCooldown);
	data.PutValue("MaintenanceNeeded", m_bMaintenanceNeeded);
	data.PutValue("IsBusy", m_bBusy);
	data.PutValue("IsMiniGameRunning", m_bMiniGameRunning);
	data.PutValue("WaitPassengerDisembark", m_fPassengerWait);
	int numItems = NUM_ITEM_TYPES;
	data.PutValue("ItemCountSize", numItems);
	data.PutValue("ItemCount", m_aiItemCounts, NUM_ITEM_TYPES);
	data.PutValue("DefaultItemCount", m_aiDefaultItemCounts, NUM_ITEM_TYPES);
	return true;
}

JPOG_NO_SANITIZE_POINTER_VALUE bool AUnitHelicopterCommon::Deserialise(ASaveData& data)
{
	AUnitHelicopter::Deserialise(data);
	data.GetValue("ShouldReturnToDepot", m_bShouldReturnToDepot);
	data.GetValue("ShouldStayAtDepot", m_bShouldStayAtDepot);
	m_bShouldStayAtDepot = false; // as in the original
	AUnitManager& units = *AUnitManager::GetUnitManager();
	if (m_pShooter)
		units.DestroyUnit(DetachShooterUnit());
	AUnit* shooter = nullptr;
	units.DeserialiseUnitPtr(data, shooter); // only its id until PostDeserialiseLink
	m_pShooter = static_cast<AVisibleUnit*>(shooter);
	int target = -1;
	data.GetValue("ServiceTargetId", target);
	m_pServiceTarget = GetRangers().DeserialiseLinkReference(target);
	data.GetValue("State", m_eState);
	data.GetValue("WaitCooldown", m_fWaitCooldown);

	const unsigned int version = data.GetClassVersionMajor(m_sClass);
	const auto isSaved = [&data](const char* name) { return !data.IsASCII() || data.IsLabelValid(name); };
	if (version < 3 && isSaved("MiniGameFuncState"))
	{
		int unused = 0;
		data.GetValue("MiniGameFuncState", unused);
	}
	if (isSaved("MaintenanceNeeded"))
		data.GetValue("MaintenanceNeeded", m_bMaintenanceNeeded);
	else
		m_bMaintenanceNeeded = false;

	if (version >= 3)
	{
		data.GetValue("IsBusy", m_bBusy);
		data.GetValue("IsMiniGameRunning", m_bMiniGameRunning);
		data.GetValue("WaitPassengerDisembark", m_fPassengerWait);
	}
	else
	{
		constexpr int busyStates[] = {STATE_ARRIVING, STATE_USER_CONTROL, 10, 11, 12, 15, 24};
		m_bBusy = std::find(std::begin(busyStates), std::end(busyStates), m_eState) != std::end(busyStates);
		if (m_eState == STATE_RETURNING_FROM_TASK)
		{
			ClearBusyFlag();
			CmdReturnToDepot(true);
			SetBusyFlag();
		}
		m_bMiniGameRunning = false;
		m_fPassengerWait = -1.0f;
	}
	if (version >= 4)
	{
		int numItems = 0;
		data.GetValue("ItemCountSize", numItems);
		data.GetValue("ItemCount", m_aiItemCounts, NUM_ITEM_TYPES);
		data.GetValue("DefaultItemCount", m_aiDefaultItemCounts, NUM_ITEM_TYPES);
	}
	else
	{
		std::fill(std::begin(m_aiItemCounts), std::end(m_aiItemCounts), NO_LIMIT);
		std::fill(std::begin(m_aiDefaultItemCounts), std::end(m_aiDefaultItemCounts), NO_LIMIT);
	}
	return true;
}

JPOG_NO_SANITIZE_POINTER_VALUE void AUnitHelicopterCommon::PostDeserialiseLink()
{
	AVisibleUnit::PostDeserialiseLink();
	AUnit* shooter = m_pShooter;
	AUnitManager::GetUnitManager()->PostDeserialiseLinkUnitPtr(shooter);
	m_pShooter = static_cast<AVisibleUnit*>(shooter);
}

// Tasks

bool AUnitHelicopterCommon::AssignTask(const AServiceTarget* target)
{
	if (!target)
		CmdReturnToDepot(true);
	return false;
}

const AServiceTarget* AUnitHelicopterCommon::GetCurrentServiceTarget()
{
	return m_pServiceTarget;
}

void AUnitHelicopterCommon::OrdersBroken()
{
	m_bMiniGameRunning = false;
	m_pServiceTarget = nullptr;
	m_bUserControl = false;
	m_eState = STATE_IDLE;
}

bool AUnitHelicopterCommon::IsIdle() const
{
	if (IsBusy() || m_bUserControl || IsFuelUsedUp() || IsMaintenanceNeeded() || m_bShouldStayAtDepot || m_bBadWeather)
		return false;
	return m_eState == STATE_IDLE || m_eState == STATE_RETURNING || m_eState == STATE_AT_DEPOT ||
	       m_eState == STATE_READY;
}

bool AUnitHelicopterCommon::GetNextOrders()
{
	if (m_bShouldReturnToDepot || m_bBadWeather || m_bMaintenanceNeeded)
	{
		m_bShouldReturnToDepot = false;
		AssignTask(nullptr);
		return false;
	}
	if (m_bShouldStayAtDepot)
		return false;
	auto& controller = static_cast<AActualStaffController&>(
	    *static_cast<AVisibleUnit*>(GetDepot())->GetComponent(AActualStaffController::m_sClass));
	return controller.StaffRequestTask(*this);
}

void AUnitHelicopterCommon::ClearTask()
{
	if (!IsBusy())
		UnclaimTask();
}

void AUnitHelicopterCommon::UnclaimTask()
{
	if (m_pServiceTarget)
		m_pServiceTarget->Unclaim();
	m_pServiceTarget = nullptr;
	ClearBusyFlag();
	m_eState = STATE_IDLE;
	if (m_bMiniGameRunning)
	{
		m_bMiniGameRunning = false;
		ThrowMiniGameEvent(MINIGAME_TASK_CANCELLED);
	}
}

void AUnitHelicopterCommon::TaskCompleted()
{
	if (m_pServiceTarget)
		GetRangers().RemoveServiceTarget(m_pServiceTarget);
	m_pServiceTarget = nullptr;
	ClearBusyFlag();
	m_eState = STATE_IDLE;
	if (m_bMiniGameRunning)
	{
		m_bMiniGameRunning = false;
		ThrowMiniGameEvent(MINIGAME_TASK_COMPLETED);
	}
}

void AUnitHelicopterCommon::TaskInvalid()
{
	if (m_pServiceTarget)
		GetRangers().RemoveServiceTarget(m_pServiceTarget);
	m_pServiceTarget = nullptr;
	ClearBusyFlag();
	m_eState = STATE_IDLE;
	if (m_bMiniGameRunning)
	{
		m_bMiniGameRunning = false;
		ThrowMiniGameEvent(MINIGAME_TASK_CANCELLED);
	}
}

bool AUnitHelicopterCommon::IsBusy() const
{
	return m_bBusy;
}

void AUnitHelicopterCommon::SetBusyFlag()
{
	m_bBusy = true;
}

void AUnitHelicopterCommon::ClearBusyFlag()
{
	m_bBusy = false;
}

void AUnitHelicopterCommon::CmdIslandArrival(float time)
{
	UnclaimTask();
	m_eState = STATE_ARRIVING;
	AUnitHelicopter::CmdIslandArrival(time);
}

void AUnitHelicopterCommon::ArrivalNotification()
{
	AUnitHelicopter::ArrivalNotification();
	m_eState = STATE_IDLE;
}

// Control by the player

bool AUnitHelicopterCommon::UserHasControl() const
{
	return m_eState == STATE_USER_CONTROL;
}

bool AUnitHelicopterCommon::CmdRequestUserControl()
{
	if (m_bUserControl)
		return true;
	if (!Imp_IsOrderAllowed_FlyControlOrder())
		return false;
	UnclaimTask();
	CmdUserControlled();
	m_eState = STATE_USER_CONTROL;
	m_bUserControl = true;
	SetBusyFlag();
	return true;
}

void AUnitHelicopterCommon::CmdRemoveUserControl()
{
	m_bUserControl = false;
	ClearBusyFlag();
	m_eState = STATE_IDLE;
}

// The depot

void AUnitHelicopterCommon::CmdReturnToDepot(bool isAnnounced)
{
	if (m_eState == STATE_RETURNING || m_eState == STATE_AT_DEPOT || m_eState == STATE_READY)
		return;
	UnclaimTask();
	const auto* depot = static_cast<const AUnitBuilding*>(GetDepot());
	CmdLand(*depot);
	m_eState = STATE_RETURNING;
	if (!isAnnounced)
		return;
	if (GetCurrentThought() == THOUGHT_RETURNING_FOR_FUEL)
		PlayVoiceOver(VOICE_FUEL_IS_LOW);
	else if (GetCurrentThought() == THOUGHT_RETURNING)
	{
		TVector3 position;
		TVector3 facing;
		depot->GetHelipadPosition(position, facing, 0);
		position.Subtract(m_pSteer->GetPosition());
		if (position.MagnitudeSq() > 7.0f)
			PlayVoiceOver(VOICE_RETURNING);
	}
}

// Fills the tank, gets new items and lets the passengers out, one after the other. Not the first two while the depot
// needs maintenance.
bool AUnitHelicopterCommon::DoAtDepotStuff(float time)
{
	bool isRefilled = false;
	if (!m_bMaintenanceNeeded)
	{
		isRefilled = !(RefillTank(GetFuelTankSize() * time / sm_cfLandCooldownPeriod) >= TMath::FLOATEPSILON);
		std::copy(std::begin(m_aiDefaultItemCounts), std::end(m_aiDefaultItemCounts), std::begin(m_aiItemCounts));
	}
	if (m_aPassengers.GetNumElements() > 0)
	{
		m_fPassengerWait -= time;
		if (!(m_fPassengerWait >= TMath::FLOATEPSILON))
		{
			AUnit* passenger = AUnit::GetUnitFromProxy(m_aPassengers[0]);
			RemovePassenger(m_aPassengers[0]);
			if (passenger)
				passenger->UnitExitPark();
			m_fPassengerWait = AConstants::GetFloatConstant(AConstantTypes::TimeForPassengerToDisembarkCopter);
		}
	}
	return isRefilled && m_aPassengers.GetNumElements() == 0;
}

bool AUnitHelicopterCommon::IsMaintenanceNeeded() const
{
	return m_bMaintenanceNeeded;
}

void AUnitHelicopterCommon::SetDepotNeedsMaintenance(bool isNeeded)
{
	m_bMaintenanceNeeded = isNeeded;
}

void AUnitHelicopterCommon::SetUpgradeEnable(int upgrade, bool isEnabled)
{
	if (upgrade == ARangerControllerList::UPGRADE_HEAVY_DUTY_BATTERY)
	{
		m_fFuelTankSize = m_fDefaultFuelTankSize;
		if (isEnabled)
			m_fFuelTankSize =
			    m_fDefaultFuelTankSize * AConstants::GetFloatConstant(AConstantTypes::RangerHeavyDutyBatteryMultiplier);
	}
	else if (upgrade == ARangerControllerList::UPGRADE_GYRO_STABILISER)
		UpdateWeatherFeatures();
}

int AUnitHelicopterCommon::GetItemCount(ItemType item) const
{
	return m_aiItemCounts[item];
}

void AUnitHelicopterCommon::SetItemCount(ItemType item, int count)
{
	m_aiItemCounts[item] = count;
}

int AUnitHelicopterCommon::GetDefaultItemCount(ItemType item) const
{
	return m_aiDefaultItemCounts[item];
}

void AUnitHelicopterCommon::SetDefaultItemCount(ItemType item, int count)
{
	if (count != m_aiDefaultItemCounts[item])
		m_aiItemCounts[item] = count;
	m_aiDefaultItemCounts[item] = count;
}

// Mini games

void AUnitHelicopterCommon::CmdMiniGameGotoUnit(AUnit*)
{
}

void AUnitHelicopterCommon::CmdMiniGameGotoPosition(const TVector3&)
{
}

void AUnitHelicopterCommon::CmdMiniGameRescueUnit(AUnit*)
{
}

void AUnitHelicopterCommon::CmdMiniGameDropArtifact(const TVector3&, int)
{
}

void AUnitHelicopterCommon::CmdMiniGameLand(const AUnitBuilding&)
{
	const auto* depot = static_cast<const AUnitBuilding*>(GetDepot());
	if (!depot)
		return;
	UnclaimTask();
	CmdLand(*depot);
	m_eState = STATE_MINIGAME_LANDING;
	m_bMiniGameRunning = true;
}

bool AUnitHelicopterCommon::IsRescuingVisitor()
{
	return false;
}

void AUnitHelicopterCommon::NotifyMiniGameFinished()
{
	ClearTask();
	m_bMiniGameRunning = false;
}

bool AUnitHelicopterCommon::IsMiniGameRefueling() const
{
	return m_bMiniGameRefueling;
}

bool AUnitHelicopterCommon::IsMiniGameRefuelingFinished() const
{
	return m_bMiniGameRefueled;
}

void AUnitHelicopterCommon::ThrowMiniGameEvent(MiniGameFuncState state)
{
	MiniGameEvent event = {state};
	m_oMiniGameEmitter.Throw(&event);
}

// The shooter

void AUnitHelicopterCommon::AttachShooterUnit(AVisibleUnit* unit, const TCString& locator)
{
	if (!unit)
		return;
	if (m_pShooter)
		DetachShooterUnit()->UnitExitPark();
	m_pShooter = unit;
	unit->SetHashing(false);
	AAnimatableObject& object = *unit->GetAnimatableObject();
	object.AttachToUnit(GetAnimatableObject(), GetAnimatableObject()->GetLocatorSet()->GetLocator(locator),
	                    object.GetLocatorSet()->GetLocator(sm_coShooterPelvisLocatorName));
}

AVisibleUnit* AUnitHelicopterCommon::DetachShooterUnit()
{
	AVisibleUnit* shooter = m_pShooter;
	if (shooter)
	{
		shooter->SetHashing(true);
		shooter->GetAnimatableObject()->DetachFromUnit(nullptr);
	}
	m_pShooter = nullptr;
	return shooter;
}

AShootingUnitComponent* AUnitHelicopterCommon::GetShooterComponent()
{
	return m_pShooter ? static_cast<AShootingUnitComponent*>(m_pShooter->GetComponent(AShootingUnitComponent::m_sClass))
	                  : nullptr;
}

// The player shoots instead of the shooter then.
void AUnitHelicopterCommon::SetInCopterView(bool isOn)
{
	AUnitHelicopter::SetInCopterView(isOn);
	if (!m_pShooter)
		return;
	GetShooterComponent()->SetDoUpdate(!isOn);
	m_pShooter->SetVisible(!isOn);
}

// Updates

void AUnitHelicopterCommon::Imp_UpdateControl(float time)
{
	AUnitHelicopter::Imp_UpdateControl(time);
	if (m_pShooter)
	{
		TVector3 position;
		TVector3 facing;
		m_pSteer->GetPosition(position);
		m_pSteer->GetFacingDir(facing);
		facing.RotateY(TMath::HALF_PI);
		m_pShooter->GetSteer().SetPosition(position);
		m_pShooter->GetSteer().SetFacingDir(facing);
		m_pShooter->RefreshCollisionGeom();
	}
	m_bMiniGameRefueling = false;
	m_bMiniGameRefueled = false;

	if (!IsBusy())
	{
		if (IsFuelUsedUp())
		{
			CmdReturnToDepot(true);
			SetBusyFlag();
		}
		else if (m_bBadWeather)
		{
			CmdReturnToDepot(true);
			SetBusyFlag();
			const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
			if (weather != sm_eLastWeatherSoundPlayed && GetCopterSteer().IsFlying())
			{
				PlayVoiceOver(VOICE_STORM);
				sm_eLastWeatherSoundPlayed = weather;
			}
		}
	}

	switch (m_eState)
	{
	case STATE_IDLE:
		ClearBusyFlag();
		if (IsFuelUsedUp())
		{
			CmdReturnToDepot(true);
			SetBusyFlag();
		}
		else
			GetNextOrders();
		break;
	case STATE_USER_CONTROL:
		if (IsFuelUsedUp() || m_bBadWeather)
		{
			ThrowMiniGameEvent(MINIGAME_CONTROL_LOST);
			CmdRemoveUserControl();
		}
		break;
	case STATE_RETURNING:
		if (m_pSteer->HasArrived())
			m_eState = STATE_AT_DEPOT;
		else if (!IsBusy())
			GetNextOrders();
		break;
	case STATE_AT_DEPOT:
		if (DoAtDepotStuff(time))
		{
			TaskCompleted();
			m_eState = STATE_READY;
		}
		break;
	case STATE_MINIGAME_LANDING:
		if (m_pSteer->HasArrived())
			m_eState = STATE_MINIGAME_REFUELING;
		break;
	case STATE_MINIGAME_REFUELING:
		m_bMiniGameRefueled = DoAtDepotStuff(time);
		m_bMiniGameRefueling = !m_bMiniGameRefueled;
		break;
	case STATE_READY:
		ClearBusyFlag();
		GetNextOrders();
		break;
	default:
		break;
	}
}

bool AUnitHelicopterCommon::OnWeatherChanged(AWeatherManager* weather, AWeatherManager::AWeatherChangedEvent* event)
{
	AUnitHelicopter::OnWeatherChanged(weather, event);
	const bool isStabilised = GetRangers().HaveUpgrade(ARangerControllerList::UPGRADE_GYRO_STABILISER);
	switch (event->m_eWeather)
	{
	case AWeatherManager::WEATHER_LIGHT_RAIN:
		if (event->m_eWeather != sm_eLastWeatherSoundPlayed && GetCopterSteer().IsFlying())
		{
			PlayVoiceOver(VOICE_RAIN);
			sm_eLastWeatherSoundPlayed = event->m_eWeather;
		}
		if (isStabilised)
			m_pSteer->SetSpeedModifier(1.0f);
		m_bBadWeather = false;
		break;
	case AWeatherManager::WEATHER_HEAVY_RAIN:
		if (isStabilised)
			m_pSteer->SetSpeedModifier(1.0f);
		m_bBadWeather = !isStabilised;
		break;
	case AWeatherManager::WEATHER_TORNADO:
		m_bBadWeather = true;
		break;
	default:
		sm_eLastWeatherSoundPlayed = event->m_eWeather;
		m_bBadWeather = false;
		break;
	}
	return true;
}

// What it thinks

AUnitHelicopterCommon::Thought AUnitHelicopterCommon::GetCurrentThought() const
{
	switch (m_eState)
	{
	case STATE_ARRIVING:
		return THOUGHT_ARRIVING;
	case STATE_RETURNING:
		if (m_bBadWeather)
			return THOUGHT_RETURNING_FROM_STORM;
		return IsFuelUsedUp() ? THOUGHT_RETURNING_FOR_FUEL : THOUGHT_RETURNING;
	case STATE_AT_DEPOT:
		if (m_bMaintenanceNeeded)
			return THOUGHT_WAITING_FOR_REPAIR;
		if (m_bBadWeather)
			return THOUGHT_WAITING_FOR_WEATHER;
		if (GetFuelTankSize() > m_fFuelRemaining && !m_bInfiniteFuel)
			return THOUGHT_REFUELING;
		return m_aPassengers.GetNumElements() > 0 ? THOUGHT_PASSENGERS_LEAVE : THOUGHT_AT_DEPOT;
	case STATE_READY:
		if (m_bMaintenanceNeeded)
			return THOUGHT_WAITING_FOR_REPAIR;
		return m_bBadWeather ? THOUGHT_WAITING_FOR_WEATHER : THOUGHT_AT_DEPOT;
	default:
		break;
	}
	// For the tasks of rangers and vets, from state 3 on; 4 and 5 are done above.
	constexpr int thoughts[] = {1, 0, 0, 8, 9, 10, 11, 12, 12, 12, 13, 14, 15, 16, 17, 18, 0, 0, 0, 0, 19};
	const int index = m_eState - 3;
	return static_cast<Thought>(index >= 0 && index < static_cast<int>(std::size(thoughts)) ? thoughts[index]
	                                                                                        : THOUGHT_IDLE);
}

void AUnitHelicopterCommon::GetHelicopterTask(PPropertyValue& value)
{
	value = Toshi::TSystem::GetLocale()->Get(scm_aLocaleTasks[GetCurrentThought()]);
}

void AUnitHelicopterCommon::GetHelicopterComment(PPropertyValue& value)
{
	value = Toshi::TSystem::GetLocale()->Get(scm_aLocaleComments[GetCurrentThought()]);
}

void AUnitHelicopterCommon::PlayVoiceOver(unsigned int sound)
{
	ASoundManager::GetInstance()->PlaySound(static_cast<int>(sound));
}

// Orders

AUnitOrders* AUnitHelicopterCommon::GetOrders()
{
	return StaticGetOrders();
}

AUnitOrders* AUnitHelicopterCommon::StaticGetOrders()
{
	if (!ms_poUnitOrders)
	{
		ms_poUnitOrders = new AUnitOrders(*AUnit::StaticGetOrders());
		InsertOrders();
	}
	return ms_poUnitOrders;
}

void AUnitHelicopterCommon::InsertOrders()
{
	const auto add = [](int type, const char* name, int label, bool (AUnitHelicopterCommon::*isAllowed)(),
	                    bool (AUnitHelicopterCommon::*execute)())
	{
		AUnitOrder::Hack functions = {static_cast<AUnitOrder::Hack::Function>(isAllowed),
		                              static_cast<AUnitOrder::Hack::Function>(execute)};
		ms_poUnitOrders->AddOrder(static_cast<AUnitOrder::Type>(type), Toshi::TSystem::GetCStringPool()->Get(name),
		                          Toshi::TSystem::GetLocale()->Get(label), Toshi::TSystem::GetLocale()->Get(label + 1),
		                          functions);
	};
	add(0x22, "Order_FlyControlOrder", 0x2C19, &AUnitHelicopterCommon::IsOrderAllowed_FlyControlOrder,
	    &AUnitHelicopterCommon::ExecuteOrder_FlyControlOrder);
	add(0x20, "Order_Info", 0x2C04, &AUnitHelicopterCommon::IsOrderAllowed_Info,
	    &AUnitHelicopterCommon::ExecuteOrder_Info);
	add(0x23, "Order_JumpToRangerDepot", 0x2C1D, &AUnitHelicopterCommon::IsOrderAllowed_JumpToRangerDepot,
	    &AUnitHelicopterCommon::ExecuteOrder_JumpToRangerDepot);
}

bool AUnitHelicopterCommon::IsOrderAllowed_Info()
{
	return true;
}

bool AUnitHelicopterCommon::ExecuteOrder_Info()
{
	return AUnit::ExecuteOrder_Info();
}

bool AUnitHelicopterCommon::IsOrderAllowed_FlyControlOrder()
{
	return Imp_IsOrderAllowed_FlyControlOrder();
}

bool AUnitHelicopterCommon::ExecuteOrder_FlyControlOrder()
{
	return Imp_ExecuteOrder_FlyControlOrder();
}

bool AUnitHelicopterCommon::IsOrderAllowed_JumpToRangerDepot()
{
	return Imp_IsOrderAllowed_JumpToRangerDepot();
}

bool AUnitHelicopterCommon::ExecuteOrder_JumpToRangerDepot()
{
	JumpToDepot();
	return true;
}

bool AUnitHelicopterCommon::IsOrderAllowed_JumpToDinoVetDepot()
{
	return Imp_IsOrderAllowed_JumpToDinoVetDepot();
}

bool AUnitHelicopterCommon::ExecuteOrder_JumpToDinoVetDepot()
{
	JumpToDepot();
	return true;
}

bool AUnitHelicopterCommon::Imp_IsOrderAllowed_FlyControlOrder() const
{
	if ((!m_bUserControl && IsBusy()) || IsFuelUsedUp())
		return false;
	if ((m_eState == STATE_AT_DEPOT || m_eState == STATE_READY) && m_bMaintenanceNeeded)
		return false;
	return !m_bShouldStayAtDepot && !m_bBadWeather;
}

bool AUnitHelicopterCommon::Imp_ExecuteOrder_FlyControlOrder()
{
	return false;
}

bool AUnitHelicopterCommon::Imp_IsOrderAllowed_JumpToRangerDepot()
{
	return false;
}

bool AUnitHelicopterCommon::Imp_IsOrderAllowed_JumpToDinoVetDepot()
{
	return false;
}
