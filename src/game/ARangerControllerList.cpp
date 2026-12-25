#include "game/ARangerControllerList.h"

#include "game/AActualStaffController.h"
#include "game/AFeatureInfo.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitHelicopterCommon.h"
#include "game/AUnitManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TSystem;
using Toshi::TVector3;

namespace
{

constexpr int MAX_CONTROLLERS = 40;
constexpr int PRIORITY = 100; // of everything
constexpr int SOUND_TARGET_ADDED = 0x259;

const char* g_aUpgradeNames[] = {
    "HealingCompound", "EnhancedEngine", "HeavyDutyBattery", "GyroStabiliser", "SpraySystem", "Retire", "Heal", "Lure",
    "AutoPilot"};
static_assert(std::size(g_aUpgradeNames) == ARangerControllerList::UPGRADE_COUNT);

void SetLuresAvailable(bool isAvailable)
{
	for (const char* lure : {"lurehrb", "lurecrn"})
		jpog::GetFeatureInfo().SetFeatureAvailable(TSystem::GetCStringPool()->Get(lure), isAvailable);
}

} // namespace

const char** ARangerControllerList::ms_coUpgradeName = g_aUpgradeNames;

JPOG_DEFINE_CLASS(ARangerControllerList, AActualStaffControllerList)

ARangerControllerList::ARangerControllerList()
    : AActualStaffControllerList(MAX_CONTROLLERS, false), m_bLureDropEnabled(false), m_abHaveUpgrade()
{
	m_abHaveUpgrade[UPGRADE_HEAL] = true;
	m_abHaveUpgrade[UPGRADE_LURE] = true;
}

ARangerControllerList::~ARangerControllerList() = default;

bool ARangerControllerList::Serialise(ASaveData& data)
{
	AActualStaffControllerList::Serialise(data);
	data.PutValue("LureDropEnabled", m_bLureDropEnabled);
	data.PutValue("HaveUpgradeCount", static_cast<int>(UPGRADE_COUNT));
	for (int i = 0; i < UPGRADE_COUNT; ++i)
		data.PutValue(ms_coUpgradeName[i], m_abHaveUpgrade[i]);
	return true;
}

bool ARangerControllerList::Deserialise(ASaveData& data)
{
	AActualStaffControllerList::Deserialise(data);
	data.GetValue("LureDropEnabled", m_bLureDropEnabled);
	int count = 0;
	data.GetValue("HaveUpgradeCount", count);
	std::fill(std::begin(m_abHaveUpgrade), std::end(m_abHaveUpgrade), false);
	for (int i = 0; i < std::min<int>(count, UPGRADE_COUNT); ++i)
		data.GetValue(ms_coUpgradeName[i], m_abHaveUpgrade[i]);
	return true;
}

void ARangerControllerList::StaffAdded()
{
	AActualStaffControllerList::StaffAdded();
	if (m_bLureDropEnabled)
		return;
	m_bLureDropEnabled = true;
	SetLuresAvailable(true);
}

void ARangerControllerList::StaffRemoved()
{
	AActualStaffControllerList::StaffRemoved();
	if (m_iTotalNumStaff > 0 || !m_bLureDropEnabled)
		return;
	m_bLureDropEnabled = false;
	SetLuresAvailable(false);
}

// Upgrades

bool ARangerControllerList::HaveUpgrade(Upgrade upgrade) const
{
	return m_abHaveUpgrade[upgrade];
}

void ARangerControllerList::SetUpgrade(Upgrade upgrade, bool isOn)
{
	if (m_abHaveUpgrade[upgrade] == isOn)
		return;
	m_abHaveUpgrade[upgrade] = isOn;
	for (int i = 0; i < m_iMaxControllers; ++i)
	{
		AActualStaffController* controller = m_apControllers[i];
		for (int j = 0; controller && j < controller->GetNumStaff(); ++j)
		{
			if (AUnitStaff* staff = controller->GetStaff(j))
				static_cast<AUnitHelicopterCommon*>(staff)->SetUpgradeEnable(upgrade, isOn);
		}
	}
}

// The weather

bool ARangerControllerList::IsBadWeather() const
{
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	return (weather == AWeatherManager::WEATHER_HEAVY_RAIN && !HaveUpgrade(UPGRADE_GYRO_STABILISER)) ||
	       weather == AWeatherManager::WEATHER_TORNADO;
}

void ARangerControllerList::ShowBadWeatherDialog(
    Toshi::TEmitter<AMessagePopupState, AMessagePopupState::ResponseEvent>** emitter)
{
	const bool isWorst = AParkManager::GetWeatherManager()->GetCurrentWeather() == AWeatherManager::WEATHER_TORNADO;
	Toshi::TLocale& locale = *TSystem::GetLocale();
	const auto command = [](int value) { return static_cast<AGUICommands::eSimJPCommandEnum>(value); };
	auto* popup = new AMessagePopupState(locale.Get(0x2C48), locale.Get(isWorst ? 0x2C49 : 0x2C4A), emitter == nullptr,
	                                     command(3), command(0), command(0), command(0), false, 60.0f);
	if (emitter)
		*emitter = &popup->GetResponseEmitter();
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(popup);
}

// What they have to do

void ARangerControllerList::AddServiceTargetWithDialog(AServiceTarget* target)
{
	AddServiceTarget(target);
	if (IsBadWeather())
		ShowBadWeatherDialog(nullptr);
	else
		ASoundManager::GetInstance()->PlaySound(SOUND_TARGET_ADDED);
}

int ARangerControllerList::CalculateBasePriority(const AServiceTarget* target) const
{
	return target->IsUnitTarget() ? CalculateBasePriority(target->GetUnit(), target->GetType()) : PRIORITY;
}

int ARangerControllerList::CalculateBasePriority(const AUnit*, AServiceTarget::TargetType) const
{
	return PRIORITY;
}

float ARangerControllerList::CalculatePriorityModifier(AActualStaffController*, AUnit*) const
{
	return 1.0f;
}

bool ARangerControllerList::AssignStaffTask(AUnit& staff, AServiceTarget* target)
{
	if (target)
	{
		// Leaves it to another one that is nearer and has nothing to do.
		const TVector3 place = target->GetTargetPos();
		const float distanceSq = (place - staff.GetSteer().GetPosition()).MagnitudeSq();
		for (int i = 0; i < m_iMaxControllers; ++i)
		{
			AActualStaffController* controller = m_apControllers[i];
			for (int j = 0; controller && j < controller->GetNumStaff(); ++j)
			{
				AUnitStaff* other = controller->GetStaff(j);
				if (!other || other == &staff || !other->IsHelicopter() ||
				    !static_cast<AUnitHelicopterCommon*>(other)->IsIdle())
					continue;
				if ((other->GetSteer().GetPosition() - place).MagnitudeSq() < distanceSq)
					return false;
			}
		}
	}
	auto& helicopter = static_cast<AUnitHelicopter&>(staff);
	return helicopter.HasArrivedAtIsland() && helicopter.AssignTask(target);
}

AUnit* ARangerControllerList::CreateNewStaffAux(AActualStaffController* controller)
{
	AUnitBuilding* depot = static_cast<AUnitBuilding*>(controller->GetOwner());
	auto* helicopter = static_cast<AUnitHelicopterCommon*>(
	    AUnitManager::GetUnitManager()->CreateUnit("rgrcopt", TVector3::VEC_ZERO, TVector3::VEC_POSX));
	TVector3 position;
	TVector3 facing;
	depot->GetHelipadPosition(position, facing, 0);
	helicopter->GetSteer().SetPosition(position);
	helicopter->GetSteer().SetFacing(facing);
	helicopter->SetDepot(depot);
	helicopter->CmdReturnToDepot(false);
	return helicopter;
}
