#include "game/units/AUnitCleaner.h"

#include "game/AActualStaffController.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimationRef.h"
#include "game/ACleanerControllerList.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/ALODRoadSteer.h"
#include "game/ANamedAnimation.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParkTime.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASteerInteraction.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AVisitorAllTypes.h"
#include "game/AVisitorInterface.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TSystem;
using Toshi::TVector3;

namespace
{

constexpr auto HURT_BY_DINOSAUR = static_cast<AUnit::UnitHurtType>(1); // our names
constexpr auto HURT_BY_GAME = static_cast<AUnit::UnitHurtType>(7);
constexpr float TIME_BETWEEN_LOOKS = 8.0f;
constexpr unsigned char PANIC_TIME = 20;

// In the order of AUnitCleaner::GetTaskIndex.
constexpr int TASK_TEXTS[] = {0x2404, 0x2405, 0x2406, 0x2407, 0x2408, 0x2408, 0x2408, 0x2408,
                              0x2408, 0x2409, 0x240A, 0x240B, 0x240C, 0x240D, 0x2408};
constexpr int FIRST_COMMENT_TEXT = 0x240F;
constexpr int FIRST_SKILL_TEXT = 0x2400;

const ANamedAnimation& GetCleaningAnimation()
{
	static const ANamedAnimation animation("idle_vac_lp");
	return animation;
}

const ANamedAnimation& GetDeathAnimation()
{
	static const ANamedAnimation animation("hit_bk");
	return animation;
}

Toshi::TLString GetText(int id)
{
	return TSystem::GetLocale()->Get(id);
}

float GetParkTime()
{
	return AParkManager::GetParkTime()->GetTotalParkTime();
}

} // namespace

namespace jpog
{

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AUnitCleaner, AUnitStaff, 0x20000)
JPOG_DEFINE_CREATE_FUNCTIONS(AUnitCleaner)

AUnitOrders* AUnitCleaner::ms_poOrders;
AAccessorTable AUnitCleaner::sm_oAccessorTable;

void AUnitCleaner::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(AUnit::StaticGetAccessorTable());
	const auto add = [](const char* name, void (AUnitCleaner::*get)(PPropertyValue&))
	{ sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr, nullptr, nullptr); };
	add("Name", &AUnitCleaner::GetName);
	add("Age", &AUnitCleaner::GetAge);
	add("Wage", &AUnitCleaner::GetWage);
	add("Skill", &AUnitCleaner::GetSkill);
	add("Task", &AUnitCleaner::GetTask);
	add("Comment", &AUnitCleaner::GetComment);
	StaticGetOrders();
}

void AUnitCleaner::DeinitialiseStatic()
{
}

void AUnitCleaner::SetFlag(unsigned int flag, bool isSet)
{
	m_uiCleanerFlags = static_cast<unsigned char>(isSet ? m_uiCleanerFlags | flag : m_uiCleanerFlags & ~flag);
}

bool AUnitCleaner::OnCreate()
{
	AVisibleUnit::OnCreate();
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_CLEANER_POPULATION, 1.0f);
	m_fSpawnTime = GetParkTime();
	AVisitorInterface::GetVisitorAllTypes()->AssignRandomVisitorName(m_oName, true);
	return true;
}

void AUnitCleaner::OnDestroy()
{
	AUnitStaff::OnDestroy();
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_CLEANER_POPULATION, -1.0f);
}

bool AUnitCleaner::Serialise(ASaveData& data)
{
	AUnitStaff::Serialise(data);
	data.PutValue("Flags", m_uiCleanerFlags);
	data.PutValue("SpawnTime", m_fSpawnTime);
	data.PutValue("StateTime", m_uiStateTime);
	data.PutValue("TimeToHash", m_fTimeToLook);
	return true;
}

bool AUnitCleaner::Deserialise(ASaveData& data)
{
	constexpr int VERSION_WITH_TIME_TO_LOOK = 2;
	const int version = data.GetClassVersionMajor(m_sClass);
	AUnitStaff::Deserialise(data);
	data.GetValue("Flags", m_uiCleanerFlags);
	data.GetValue("SpawnTime", m_fSpawnTime);
	data.GetValue("StateTime", m_uiStateTime);
	if (version >= VERSION_WITH_TIME_TO_LOOK)
		data.GetValue("TimeToHash", m_fTimeToLook);
	if (!HasFlag(FLAG_DEAD))
		return true;

	// It lies on the ground.
	AAnimatableObject* object = GetAnimatableObject();
	const ANamedAnimation& death = GetDeathAnimation();
	object->SetAutoMovementBlending(false);
	auto* animation = const_cast<AAnimationRef*>(object->PlayAnimExplicit(
	    death.m_eState, death.m_sName, AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
	    AAnimationRef::DEFAULT_ANIM_LOOP, AAnimationRef::DEFAULT_NOTIFY_MODE, AAnimationRef::DEFAULT_ANIM_PRIORITY,
	    AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION, AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION,
	    AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END));
	if (animation)
	{
		object->SetAnimParamsDirect(animation, 1.0f, 1.0f, object->GetAnimLength(animation));
		object->SetLockLastPose(death.m_eState, death.m_sName, true);
	}
	return true;
}

TClass& AUnitCleaner::GetSteerClass() const
{
	return ALODRoadSteer::m_sClass;
}

void AUnitCleaner::GetSceneGraphType(bool& hasShadow, int& kind)
{
	hasShadow = true;
	kind = 0;
}

void AUnitCleaner::GetStats(Statistic* statistics, float* values, unsigned int*, int) const
{
	constexpr auto STATISTIC_HEALTH = static_cast<Statistic>(1); // our names
	constexpr auto STATISTIC_DIRT = static_cast<Statistic>(8);
	statistics[0] = STATISTIC_HEALTH;
	values[0] = 1.0f;
	statistics[1] = STATISTIC_DIRT;
	values[1] = m_fDirt;
}

// The orders and values

AUnitOrders* AUnitCleaner::GetOrders()
{
	return StaticGetOrders();
}

AUnitOrders* AUnitCleaner::StaticGetOrders()
{
	if (ms_poOrders)
		return ms_poOrders;
	ms_poOrders = new AUnitOrders(*AUnit::StaticGetOrders());
	const auto add =
	    [](int type, const char* name, int label, bool (AUnitCleaner::*isAllowed)(), bool (AUnitCleaner::*execute)())
	{
		AUnitOrder::Hack functions = {static_cast<AUnitOrder::Hack::Function>(isAllowed),
		                              static_cast<AUnitOrder::Hack::Function>(execute)};
		ms_poOrders->AddOrder(static_cast<AUnitOrder::Type>(type), TSystem::GetCStringPool()->Get(name), GetText(label),
		                      GetText(label + 1), functions);
	};
	add(0x20, "Order_CleanerInfo", 0x2C17, &AUnitCleaner::IsOrderAllowed_Info, &AUnitCleaner::ExecuteOrder_Info);
	add(0x23, "Order_JumpToCleanerDepot", 0x2C23, &AUnitCleaner::IsOrderAllowed_JumpToDepot,
	    &AUnitCleaner::ExecuteOrder_JumpToDepot);
	add(0x22, "Order_CleanerFire", 0x2C4B, &AUnitCleaner::IsOrderAllowed_Fire, &AUnitCleaner::ExecuteOrder_Fire);
	add(0x42, "Order_CleanerFire", 0x2C4B, &AUnitCleaner::IsOrderAllowed_Fire, &AUnitCleaner::ExecuteOrder_Fire);
	return ms_poOrders;
}

bool AUnitCleaner::ExecuteOrder_Info()
{
	GetRootStateController().GetCurrentGameState().TransferControl(new AUnitInfoState(m_pProxy));
	return true;
}

bool AUnitCleaner::ExecuteOrder_JumpToDepot()
{
	JumpToDepot();
	return true;
}

bool AUnitCleaner::ExecuteOrder_Fire()
{
	constexpr int TEXT_HEADING = 0x100A;
	constexpr int TEXT_QUESTION = 0x149F;
	auto* popup = new AMessagePopupState(GetText(TEXT_HEADING), GetText(TEXT_QUESTION), false,
	                                     AGUICommands::COMMAND_YES, AGUICommands::COMMAND_NO,
	                                     AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, 60.0f);
	m_oPopupListener.Connect(&popup->GetResponseEmitter(), this, &AUnitCleaner::OnFireResponse, 0);
	GetRootStateController().GetCurrentGameState().TransferControl(popup);
	return true;
}

bool AUnitCleaner::OnFireResponse(AUnitCleaner* cleaner, AMessagePopupState*, AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand == AGUICommands::COMMAND_YES)
		cleaner->FireStaff();
	GetRootStateController().GetCurrentGameState().RemoveSelf();
	return true;
}

void AUnitCleaner::GetName(PPropertyValue& value)
{
	value = AVisitorInterface::GetVisitorAllTypes()->GetVisitorName(m_oName, true,
	                                                                AVisitorNameInfo::STYLE_FIRST_AND_LAST_NAME);
}

void AUnitCleaner::GetAge(PPropertyValue& value)
{
	value = GetParkTime() - m_fSpawnTime;
}

void AUnitCleaner::GetWage(PPropertyValue& value)
{
	value = 100;
}

void AUnitCleaner::GetSkill(PPropertyValue& value)
{
	value = GetText(FIRST_SKILL_TEXT + GetSkillLevel());
}

void AUnitCleaner::GetTask(PPropertyValue& value)
{
	value = GetText(TASK_TEXTS[GetTaskIndex()]);
}

void AUnitCleaner::GetComment(PPropertyValue& value)
{
	value = GetText(FIRST_COMMENT_TEXT + GetTaskIndex());
}

int AUnitCleaner::GetSkillLevel() const
{
	const float time = GetParkTime() - m_fSpawnTime;
	if (time < AParkManager::GAMEMONTHS_TO_ACTUALSECONDS)
		return 0;
	if (time < AParkManager::GAMEMONTHS_TO_ACTUALSECONDS * 4.0f)
		return 1;
	return time < AParkManager::GAMEYEARS_TO_ACTUALSECONDS ? 2 : 3;
}

float AUnitCleaner::GetAutoWalkSpeedModifier()
{
	return static_cast<float>(GetSkillLevel()) * 0.5f * 0.25f + 1.0f;
}

int AUnitCleaner::GetTaskIndex()
{
	enum Task
	{
		TASK_FIRED,
		TASK_IN_DEPOT,
		TASK_CLEANING_ROAD,
		TASK_IN_BUILDING,
		TASK_WANDERING, // and the number of cleaners for the visitors
		TASK_TO_BUILDING = 10,
		TASK_RETURNING,
		TASK_PANIC,
		TASK_DEAD,
		TASK_OFF_ROAD
	};
	AUnitBuilding* building = m_pSteer->GetCurrentlyInsideBuilding();
	if (HasFlag(FLAG_DEAD))
		return TASK_DEAD;
	if (HasFlag(FLAG_FIRED))
		return TASK_FIRED;
	if (HasFlag(FLAG_PANIC))
		return TASK_PANIC;
	if (HasFlag(FLAG_OFF_ROAD))
		return TASK_OFF_ROAD;
	if (HasFlag(FLAG_RETURNING))
		return TASK_RETURNING;
	if (building)
		return GetDepot() == building ? TASK_IN_DEPOT : TASK_IN_BUILDING;
	if (m_pSteer->GetTargetedUnit())
		return TASK_TO_BUILDING;
	if (m_pSteer->GetCurrentSteerInteraction() || HasFlag(FLAG_CLEANING))
		return TASK_CLEANING_ROAD;
	return static_cast<int>(TASK_WANDERING) + static_cast<int>(AParkManager::GetParkInfo()->GetCleanerVisitorLevel());
}

// Its job

AActualStaffController* AUnitCleaner::GetController()
{
	auto* depot = static_cast<AVisibleUnit*>(GetDepot());
	return depot ? static_cast<AActualStaffController*>(depot->GetComponent(AActualStaffController::m_sClass))
	             : nullptr;
}

void AUnitCleaner::DropTask()
{
	if (AUnit* target = m_pSteer->GetTargetedUnit())
	{
		if (HasFlag(FLAG_HAS_TASK))
			AParkManager::GetParkManager()->GetCleanerControllerList()->UnclaimServiceTarget(target);
		m_pSteer->ClearTarget();
		SetFlag(FLAG_HAS_TASK | FLAG_RETURNING, false);
		return;
	}
	SetFlag(FLAG_HAS_TASK, false);
	m_pSteer->ClearTarget();
}

void AUnitCleaner::OrdersBroken()
{
	if (IsDying() || HasFlag(FLAG_DEAD))
		return;
	DropTask();
	if (HasFlag(FLAG_FIRED))
		UnitExitPark();
	else if (HasFlag(FLAG_RETURNING))
		ReturnToDepot();
}

void AUnitCleaner::FireStaff()
{
	if (HasFlag(FLAG_FIRED))
		return;
	if (AActualStaffController* controller = GetController())
		controller->StaffFireRef(this);
	else
		SetFlag(FLAG_FIRED, true);
}

void AUnitCleaner::StaffFiredByDepot()
{
	DropTask();
	SetFlag(FLAG_FIRED, true);
	if (HasFlag(FLAG_DEAD) || WalkToDepot(AInteriorNetworkNames::NETWORK_EXIT))
		return;
	AUnitBuilding* building = GetCurrentlyInsideBuilding();
	if (building && GetDepot() != building)
		AParkManager::GetParkManager()->GetCleanerControllerList()->UnclaimServiceTarget(building);
	UnitExitPark();
}

void AUnitCleaner::HaveCleanedBuilding(AUnitBuilding* building, float dirt)
{
	if (building != GetDepot())
	{
		AddDirt(dirt);
		return;
	}
	m_fDirt = 0.0f;
	SetFlag(FLAG_HAS_TASK | FLAG_RETURNING, false);
}

bool AUnitCleaner::AddDirt(float amount)
{
	m_fDirt = std::min(m_fDirt + amount, 1.0f);
	if (HasFlag(FLAG_RETURNING) || GetCurrentlyInsideBuilding() ||
	    m_fDirt < AConstants::GetFloatConstant(AConstantTypes::CleanerDirtLevelToReturn))
		return false;
	ReturnToDepot();
	return true;
}

void AUnitCleaner::ReturnToDepot()
{
	if (HasFlag(FLAG_RETURNING) && !HasFlag(FLAG_OFF_ROAD))
		return;
	if (m_pSteer->GetTargetedUnit())
		OrdersBroken();
	const bool isPossible = WalkToDepot(AInteriorNetworkNames::NETWORK_CLEANERS);
	SetFlag(FLAG_RETURNING, true);
	SetFlag(FLAG_OFF_ROAD, !isPossible);
	if (!isPossible)
		m_pSteer->Command_WanderPathfindingSpecific();
}

bool AUnitCleaner::WalkToDepot(AInteriorNetworkNames::NetworkTypes network)
{
	if (!m_pSteer->GetCurrentRoadPoint())
		return false;
	auto* depot = static_cast<AUnitBuilding*>(GetDepot());
	return depot && m_pSteer->Command_SetTargetBuilding(*depot, network);
}

void AUnitCleaner::Wander()
{
	if (AddDirt(0.0f))
		return;
	const ARoadPoint* point = m_pSteer->GetCurrentRoadPoint();
	const ARoadSegment* segment = m_pSteer->GetCurrentRoadSegment();
	ARoadSegment* next = point && segment ? point->GetRandomNonFullSegment(segment, true) : nullptr;
	if (next)
		m_pSteer->Command_SetTargetRoadSegment(*next);
	else
		m_pSteer->Command_WanderPathfindingSpecific();
}

bool AUnitCleaner::IsBeingCleaned(const ARoadPoint& point)
{
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* it = units.Begin(); it != units.End(); it = it->Next())
	{
		AUnit& unit = *it;
		if (!unit.IsDying() && unit.IsStaff() && unit.GetSteerPointer()->GetCurrentRoadPoint() == &point &&
		    unit.IsA(m_sClass) && static_cast<AUnitCleaner&>(unit).HasFlag(FLAG_CLEANING))
			return true;
	}
	return false;
}

void AUnitCleaner::Imp_UpdateControl(float time)
{
	AVisibleUnit::Imp_UpdateControl(time);
	if (m_uiStateTime > 0 && AParkManager::GetParkTime()->IsNewSecond() && --m_uiStateTime == 0)
	{
		if (HasFlag(FLAG_DEAD))
		{
			UnitExitPark();
			return;
		}
		if (HasFlag(FLAG_OFF_ROAD) && !m_pSteer->GetCurrentRoadPoint())
		{
			ConnectToNearRoad();
		}
		else if (HasFlag(FLAG_PANIC))
		{
			if (AParkManager::GetParkManager()->IsEmergencyMode())
				MakePanic(nullptr);
			else
				StopPanic();
			return;
		}
	}
	if (HasFlag(FLAG_DEAD))
		return;

	if (m_fTimeToLook - time < 0.0f)
	{
		m_fTimeToLook = TIME_BETWEEN_LOOKS;
		LookForCarnivore();
	}
	else
	{
		m_fTimeToLook -= time;
	}
	if (IsDying())
		return;
	if (HasFlag(FLAG_PANIC) && !HasFlag(FLAG_FIRED))
	{
		if (m_pSteer->HasArrived())
			m_pSteer->Command_WanderPathfindingSpecific();
		return;
	}
	if (m_pSteer->HasArrived())
		UpdateAtTarget();
	else
		UpdateOnRoad();
}

void AUnitCleaner::ConnectToNearRoad()
{
	constexpr float MAX_DISTANCE = 16.0f;
	constexpr unsigned char TIME_TO_NEXT_TRY = 10;
	if (ARoadPoint* point = ARoadNetwork::GetRoadNetwork()->GetClosestRoadPoint(m_pSteer->GetPosition(), MAX_DISTANCE))
	{
		m_pSteer->Command_ConnectToRoadNetwork(*point);
		SetFlag(FLAG_OFF_ROAD | FLAG_STUCK, false);
		if (HasFlag(FLAG_PANIC))
			SetSpeedMode(SETMODE_DESIRED, 1.0f, true);
		return;
	}
	m_uiStateTime = TIME_TO_NEXT_TRY;
	if (GetGameRandom().GetFloat() >= 0.25f)
		return;
	if (HasFlag(FLAG_STUCK))
		Die();
	else
		SetFlag(FLAG_STUCK, true);
}

void AUnitCleaner::UpdateOnRoad()
{
	auto* point = const_cast<ARoadPoint*>(m_pSteer->GetCurrentRoadPoint());
	if (!point || !point->IsDirty() || HasFlag(FLAG_FIRED) || HasFlag(FLAG_RETURNING))
		return;
	if (HasFlag(FLAG_CLEANING))
	{
		if (m_pSteer->GetCurrentSteerInteraction())
			return;
		point->MakeClean();
		SetFlag(FLAG_CLEANING, false);
		AddDirt(AConstants::GetFloatConstant(AConstantTypes::CleanerDirtyRoadAmount));
		return;
	}
	if (!m_pSteer->DoesSupportSteerInteraction() || m_pSteer->GetCurrentSteerInteraction() || IsBeingCleaned(*point))
		return;
	auto* interaction =
	    new ASingleAnimInteraction(nullptr, m_pSteer, GetCleaningAnimation(), 0.0f, TVector3::VEC_ZERO, 0.0f);
	if (m_pSteer->AssignSteerInteraction(interaction))
		SetFlag(FLAG_CLEANING, true);
	else
		delete interaction;
}

void AUnitCleaner::UpdateAtTarget()
{
	SetFlag(FLAG_CLEANING, false);
	if (!m_pSteer->GetCurrentRoadPoint())
	{
		if (HasFlag(FLAG_OFF_ROAD))
			return;
		if (HasFlag(FLAG_FIRED))
		{
			UnitExitPark();
			return;
		}
		SetFlag(FLAG_OFF_ROAD, true);
		m_uiStateTime = 1;
		return;
	}

	SetSpeedMode(SETMODE_MODIFIER, AParkManager::GetWeatherManager()->GetCleanerSpeedModifier(), false);
	auto* target = static_cast<AUnitBuilding*>(m_pSteer->GetTargetedUnit());
	if (target && HasFlag(FLAG_FIRED))
	{
		m_pSteer->ClearTarget();
		if (!target->UnitEnterBuildingFromRoad(*this, AInteriorNetworkNames::NETWORK_EXIT))
			Die();
		return;
	}
	m_pSteer->ClearTarget();
	SetFlag(FLAG_HAS_TASK, false);
	if (target && target->UnitEnterBuildingFromRoad(*this, AInteriorNetworkNames::NETWORK_CLEANERS))
		return;

	// Nothing to do here: asks for a task.
	AActualStaffController* controller = GetController();
	if (!controller)
	{
		Die();
		return;
	}
	if (HasFlag(FLAG_OFF_ROAD))
	{
		ReturnToDepot();
		return;
	}
	if (!controller->StaffRequestTask(*this))
	{
		m_pSteer->ClearTarget();
		Wander();
		return;
	}
	SetFlag(FLAG_HAS_TASK, true);
	const auto* building = static_cast<const AUnitBuilding*>(m_pSteer->GetTargetedUnit());
	if (1.0f - building->GetCommonBuildingComponent()->GetCleanliness() + m_fDirt > 1.0f)
		ReturnToDepot();
}

// Danger

void AUnitCleaner::LookForCarnivore()
{
	constexpr float DISTANCE = 20.0f;
	unsigned int count;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    m_pSteer->GetPosition(), DISTANCE, count, true, 1, false, &AUnitDinosaur::MatchIsLiveCarnivoreDinosaur);
	if (count > 0 && !IsLineToUnitObstructed(*units[0].m_pUnit))
		MakePanic(units[0].m_pUnit);
}

bool AUnitCleaner::ChooseUnitToDie(AUnit* killer)
{
	MakePanic(killer);
	return false;
}

void AUnitCleaner::Die()
{
	HurtUnit(DAMAGE_INFINITE, HURT_BY_GAME, nullptr);
}

void AUnitCleaner::HurtUnit(float, UnitHurtType type, AUnit*)
{
	constexpr unsigned char TIME_TO_DISAPPEAR = 20;
	if (HasFlag(FLAG_DEAD))
		return;
	SetFlag(FLAG_DEAD, true);
	m_uiStateTime = TIME_TO_DISAPPEAR;
	m_pSteer->SetSpeed(0.0f);
	m_pSteer->CancelSteerInteraction();
	SetFlag(FLAG_CLEANING, false);
	GetAnimatableObject()->StopAllUserAnimations(false);
	GetAnimatableObject()->SetAutoBlend(false);
	SetMovement(false);
	FireStaff();
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_STAFF_FATALITIES_COUNT, 1.0f);
	if (type != HURT_BY_DINOSAUR)
		GetAnimatableObject()->PlayAnim(GetDeathAnimation(), false, true);
}

void AUnitCleaner::MakePanic(AUnit*)
{
	if (HasFlag(FLAG_DEAD))
		return;
	if (!HasFlag(FLAG_PANIC))
	{
		if (HasFlag(FLAG_FIRED))
		{
			Die();
			return;
		}
		OrdersBroken();
		if (IsDying())
			return;
		SetFlag(FLAG_PANIC, true);
		m_pSteer->CancelSteerInteraction();
		SetFlag(FLAG_CLEANING, false);
		GetAnimatableObject()->StopAllUserAnimations(false);
		GetAnimatableObject()->SetAutoBlend(true);
		if (m_pSteer->GetCurrentRoadPoint())
			SetSpeedMode(SETMODE_DESIRED, 1.0f, true);
	}
	m_uiStateTime = PANIC_TIME;
}

void AUnitCleaner::StopPanic()
{
	if (HasFlag(FLAG_DEAD) || !HasFlag(FLAG_PANIC))
		return;
	SetFlag(FLAG_PANIC, false);
	m_uiStateTime = 0;
	m_pSteer->CancelSteerInteraction();
	GetAnimatableObject()->StopAllUserAnimations(false);
	GetAnimatableObject()->SetAutoBlend(true);
	SetSpeedMode(SETMODE_DESIRED, 1.0f, false);
}

void AUnitCleaner::UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason)
{
	AUnit::UnitHasExitedBuilding(building, reason);
	if (!AParkManager::GetParkManager()->IsEmergencyMode() || IsDying())
		return;
	DropTask();
	MakePanic(nullptr);
}

void AUnitCleaner::OnParkEmergencyModeChange(bool isEmergency)
{
	if (!isEmergency)
	{
		StopPanic();
		return;
	}
	if (GetCurrentlyInsideBuilding() || HasFlag(FLAG_FIRED) || HasFlag(FLAG_DEAD))
		return;
	DropTask();
	MakePanic(nullptr);
}

} // namespace jpog
