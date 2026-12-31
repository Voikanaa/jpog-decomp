#include "game/AFoodDispComp.h"

#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/ADoorAnimation.h"
#include "game/ADynamicsSteer.h"
#include "game/AInteriorNetworkNames.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitFood.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <string>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AFoodDispComp, AUnitComponent, 0x30000)
JPOG_DEFINE_CREATE_FUNCTIONS(AFoodDispComp)

AAccessorTable AFoodDispComp::sm_oAccessorTable;
const float AFoodDispComp::m_cfFreqNone = -1.0f;
const float AFoodDispComp::s_cfNextReleaseDelay = 3.0f;
const float AFoodDispComp::s_cfDoorClosedDelay = 1.0f;
const int AFoodDispComp::ms_aiRegionXShift[] = {1, 1, 0, -1, -1, -1, 0, 1};
const int AFoodDispComp::ms_aiRegionZShift[] = {0, 1, 1, 1, 0, -1, -1, -1};

namespace
{

constexpr int NO_DOOR = -1;
constexpr int TEXT_DISPENSE_MODE = 0x1039; // of MODE_MANUAL
constexpr float TRIGGER_RADIUS = 50.0f;
constexpr unsigned int MAX_TRIGGERS = 50;
constexpr float CHUTE_SIZE = 2.0f; // to each side
constexpr float CHUTE_DIAGONAL = 1.414f;
constexpr unsigned int MAX_IN_CHUTE = 100;
constexpr float SLAVE_DISTANCE = 16.0f;

enum Path : int
{
	PATH_SPLITTER_1,
	PATH_SPLITTER_2,
	PATH_FINISH,
	PATH_UNKNOWN
};

// How a unit tumbles, from the "UnitSpecific" section of its type.
struct Throw
{
	explicit Throw(AUnitFactoryUnitType& type)
	{
		const auto read = [&](auto& value, const char* name) { type.GetUnitAttribute(value, name, "UnitSpecific"); };
		read(rollSpeed, "RollSpeedRatio");
		read(rollSpeedRandom, "VarRollSpeedRatio");
		read(yawSpeed, "YawSpeedRatio");
		read(yawSpeedRandom, "VarYawSpeedRatio");
		read(bounce, "BounceFactor");
		read(bounceRandom, "VarBounceFactor");
		read(friction, "Friction");
		read(frictionRandom, "VarFriction");
		read(offset, "PositionOffset");
	}

	float rollSpeed = 0.0f;
	float rollSpeedRandom = 0.0f;
	float yawSpeed = 0.0f;
	float yawSpeedRandom = 0.0f;
	float bounce = 0.2f;
	float bounceRandom = 0.0f;
	float friction = 0.7f;
	float frictionRandom = 0.0f;
	TVector3 offset = TVector3(0.0f, 0.0f, 0.0f);
};

} // namespace

void AFoodDispComp::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	using Get = void (AFoodDispComp::*)(PPropertyValue&);
	using Set = void (AFoodDispComp::*)(const PPropertyValue&);
	using CanModify = void (AFoodDispComp::*)(bool&, bool&);
	const auto add = [](const char* name, Get get, Set set, CanModify canModify, Set modify)
	{
		sm_oAccessorTable.AddAccessor(
		    name, static_cast<AAccessor::GetMethod>(get), static_cast<AAccessor::SetMethod>(set),
		    static_cast<AAccessor::CanModifyMethod>(canModify), static_cast<AAccessor::SetMethod>(modify));
	};
	add("FoodName", &AFoodDispComp::GetCurrentFoodTypeScreenName, nullptr, &AFoodDispComp::CanModifyFoodType,
	    &AFoodDispComp::ModifyFoodType);
	add("Frequency", &AFoodDispComp::GetFrequency, &AFoodDispComp::SetFrequency, &AFoodDispComp::CanModifyFrequency,
	    nullptr);
	add("DispenseMode", &AFoodDispComp::GetDispenseMode, nullptr, &AFoodDispComp::CanModifyDispenseMode,
	    &AFoodDispComp::ModifyDispenseMode);
	add("DispenseNow", nullptr, nullptr, &AFoodDispComp::CanDispenseNow, &AFoodDispComp::DispenseNow);
	add("PerUseCost", &AFoodDispComp::GetDispenseCost, nullptr, nullptr, nullptr);
	add("ViewDomeFeedingSystem", nullptr, &AFoodDispComp::SetUpgradeEnableFeedingSystem, nullptr, nullptr);
}

void AFoodDispComp::DeinitialiseStatic()
{
}

AFoodDispComp::AFoodDispComp()
    : m_iFoodType(0), m_fFrequency(0.5f), m_iNumSpawned(0), m_fNextReleaseTime(0.0f), m_eMode(MODE_AUTO),
      m_iDoorAnim(NO_DOOR), m_fAutoTime(0.0f), m_bUnknown30(false), m_bUnknown31(false), m_fThrowSpeed(0.0f),
      m_fThrowSpeedRandom(0.0f), m_fThrowUp(0.0f), m_fThrowUpRandom(0.0f), m_fThrowHeight(0.0f),
      m_ucFlags(FLAG_ENABLED | FLAG_CHECKS_CHUTE), m_bIsLeftFree(false), m_bIsRightFree(false), m_fBusyTime(0.0f),
      m_fDoorTime(0.0f), m_fNextReleaseDelay(s_cfNextReleaseDelay), m_fDoorClosedDelay(s_cfDoorClosedDelay)
{
}

AFoodDispComp::~AFoodDispComp() = default;

void AFoodDispComp::Initialise(AUnit& owner, const PProperties* properties)
{
	AUnitComponent::Initialise(owner, properties);
	if (const PPropertyValue* isEnabled = AUnitFactoryUnitType::GetUnitAttribute("Enabled", properties))
		SetFlag(FLAG_ENABLED, isEnabled->GetBoolean());
	if (const PPropertyValue* frequency = AUnitFactoryUnitType::GetUnitAttribute("InitialFrequency", properties))
		m_fFrequency = frequency->GetFloat();
	const auto read = [&](auto& value, const char* name)
	{ AUnitFactoryUnitType::GetUnitAttribute(value, name, properties); };
	int isForCarnivores = 0;
	int isThrowing = 0;
	read(m_iDoorAnim, "DoorAnim");
	read(isForCarnivores, "CarnivoreType");
	SetFlag(FLAG_CARNIVORES, isForCarnivores != 0);
	read(isThrowing, "ThrowUnits");
	SetFlag(FLAG_THROWS, isThrowing != 0);
	read(m_fThrowSpeed, "ThrowInitialSpeed");
	read(m_fThrowSpeedRandom, "ThrowVarInitialSpeed");
	read(m_fThrowUp, "ThrowInitialUp");
	read(m_fThrowUpRandom, "ThrowVarInitialUp");
	read(m_fThrowHeight, "ThrowInitialYPos");
	read(m_fNextReleaseDelay, "NextReleaseDelay");
	read(m_fDoorClosedDelay, "DoorClosedDelay");
	ResetReleaseTime();
}

bool AFoodDispComp::Serialise(ASaveData& data)
{
	data.PutValue("CurrentFoodType", m_iFoodType);
	data.PutValue("Frequency", m_fFrequency);
	data.PutValue("NumberSpawned", m_iNumSpawned);
	data.PutValue("NextReleaseTime", m_fNextReleaseTime);
	data.PutValue("OperationMode", m_eMode);
	data.PutValue("Flags", m_ucFlags);
	data.PutValue("DelayForNextRelease", m_fBusyTime);
	data.PutValue("DelayForDoorClosed", m_fDoorTime);
	return true;
}

bool AFoodDispComp::Deserialise(ASaveData& data)
{
	const unsigned int version = data.GetClassVersionMajor(m_sClass);
	data.GetValue("CurrentFoodType", m_iFoodType);
	data.GetValue("Frequency", m_fFrequency);
	data.GetValue("NumberSpawned", m_iNumSpawned);
	data.GetValue("NextReleaseTime", m_fNextReleaseTime);
	data.GetValue("OperationMode", m_eMode);
	data.GetValue("Flags", m_ucFlags);
	if (version >= 3)
	{
		data.GetValue("DelayForNextRelease", m_fBusyTime);
		data.GetValue("DelayForDoorClosed", m_fDoorTime);
	}
	else
	{
		m_fBusyTime = 0.0f;
		m_fDoorTime = 0.0f;
	}
	if (version < 2)
		m_iNumSpawned = 0;
	return true;
}

AAccessorTable* AFoodDispComp::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

const TClass* AFoodDispComp::GetStaticDataClass()
{
	return &AVisFoodData::m_sClass;
}

// --- Paths ---

int AFoodDispComp::GetPathCodeForName(const TPCString& name)
{
	const Toshi::TCString& text = name.GetCString();
	if (text.CompareNoCase("Splitter1", -1) == 0)
	{
		SetFlag(FLAG_HAS_SPLITTER, true);
		return PATH_SPLITTER_1;
	}
	if (text.CompareNoCase("Splitter2", -1) == 0)
	{
		SetFlag(FLAG_HAS_SPLITTER, true);
		return PATH_SPLITTER_2;
	}
	return text.CompareNoCase("Finish", -1) == 0 ? PATH_FINISH : PATH_UNKNOWN;
}

bool AFoodDispComp::IsPathAllowed(const AUnit&, int path)
{
	return path != PATH_SPLITTER_2;
}

void AFoodDispComp::UnitExitedPath(AUnit&, int)
{
	m_fDoorTime = m_fDoorClosedDelay;
	m_fBusyTime = m_fNextReleaseDelay;
}

// --- The food ---

const AVisFoodData* AFoodDispComp::GetFoodDispData() const
{
	return static_cast<const AVisFoodData*>(GetUnitStaticData());
}

AVisFoodData* AFoodDispComp::GetFoodDispData()
{
	return static_cast<AVisFoodData*>(GetUnitStaticData());
}

float AFoodDispComp::GetCurrentFoodQuality() const
{
	return GetFoodDispData()->GetFoodTypeQuality(m_iFoodType);
}

int AFoodDispComp::GetCurrentFoodCost() const
{
	return GetFoodDispData()->GetFoodTypeCost(m_iFoodType);
}

float AFoodDispComp::GetCurrentFoodDelay() const
{
	return GetFoodDispData()->GetFoodTypeDelay(m_iFoodType);
}

const TPCString& AFoodDispComp::GetCurrentFoodCodeName() const
{
	return GetFoodDispData()->GetFoodTypeCodeName(m_iFoodType);
}

const Toshi::TLString& AFoodDispComp::GetCurrentFoodName() const
{
	return GetFoodDispData()->GetFoodTypeScreenName(m_iFoodType);
}

int AFoodDispComp::GetCurrentFoodType() const
{
	return m_iFoodType;
}

float AFoodDispComp::GetFrequency() const
{
	return m_fFrequency;
}

// --- Releasing it ---

AUnitBuilding* AFoodDispComp::GetBuilding()
{
	return static_cast<AUnitBuilding*>(GetOwner());
}

bool AFoodDispComp::GetFlag(Flags flag)
{
	return (m_ucFlags & flag) != 0;
}

void AFoodDispComp::SetFlag(Flags flag, bool isSet)
{
	SetFlagBits(flag, isSet);
}

void AFoodDispComp::SetFlagBits(int flags, bool isSet)
{
	m_ucFlags = static_cast<unsigned char>(isSet ? m_ucFlags | flags : m_ucFlags & ~flags);
}

bool AFoodDispComp::HasReachedLimit()
{
	return m_iNumSpawned == GetFoodDispData()->GetMaxReleasedHardLimit() && GetFoodDispData()->GetNumReleased() >= 0;
}

void AFoodDispComp::Imp_UpdateControl(float time)
{
	if (m_fBusyTime > 0.0f)
	{
		m_fBusyTime -= time;
		if (!(m_fBusyTime > 0.0f))
			SetFlag(FLAG_BUSY, false);
	}
	if (m_fDoorTime > 0.0f)
	{
		m_fDoorTime -= time;
		if (!(m_fDoorTime > 0.0f))
			SetDoorsOpen(false);
	}
	if (GetFlag(FLAG_WAITING_FOR_DOOR))
	{
		WaitForDoor();
		return;
	}
	if (m_eMode != MODE_AUTO || AParkManager::GetParkManager()->IsPaused())
		return;
	m_fAutoTime += time;
	if (!(m_fAutoTime > AConstants::GetFloatConstant(AConstantTypes::FoodDispAutoCheckPeriod)))
		return;
	m_fAutoTime = 0.0f;
	if (!CheckForAutoRelease())
		return;
	m_fAutoTime = -AConstants::GetFloatConstant(AConstantTypes::FoodDispAutoWaitPeriod);
	StartReleaseFood();
}

// Whether there are at least as many hungry dinosaurs of its kind as there is food outside.
bool AFoodDispComp::CheckForAutoRelease()
{
	const float hungry = AConstants::GetFloatConstant(AConstantTypes::FoodDispAutoTriggerFoodLevel);
	const float hunting = 1.0f - hungry;
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    GetBuilding()->GetSteer().GetPosition(), TRIGGER_RADIUS, count, true, MAX_TRIGGERS, false, nullptr);
	int numHungry = 0;
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (!unit->IsDinosaur() || unit->IsDying() || unit->IsUnitDead())
			continue;
		const float food = unit->GetVar(AActiveUnit::VAR_FOOD_ENERGY);
		const float hunt = unit->GetVar(AActiveUnit::VAR_HUNT);
		const bool isCarnivore = static_cast<AUnitDinosaur*>(unit)->IsCarnivore();
		if (!(hungry > food) && (!isCarnivore || hunting > hunt))
			continue;
		if (GetFlag(FLAG_CARNIVORES) == isCarnivore && ++numHungry >= m_iNumSpawned)
			return true;
	}
	return false;
}

void AFoodDispComp::StartReleaseFood()
{
	if (GetBuilding()->IsDamagedStopWorking() || m_iNumSpawned > GetFoodDispData()->GetMaxReleasedForTrigger() ||
	    HasReachedLimit())
		return;
	if (GetFlag(FLAG_CHECKS_CHUTE) && IsChuteObstructed())
		return;
	if (!GetFlag(FLAG_ENABLED) || (GetFlag(FLAG_BUSY) && GetFlag(FLAG_THROWS)))
		return;
	SetDoorsOpen(true);
	SetFlagBits(FLAG_BUSY | FLAG_WAITING_FOR_DOOR, true);
}

void AFoodDispComp::WaitForDoor()
{
	if (!IsDoorFinishedOpening())
		return;
	SetFlag(FLAG_WAITING_FOR_DOOR, false);
	if (GetFlag(FLAG_THROWS))
		m_fBusyTime = m_fNextReleaseDelay;
	ReleaseFood();
}

void AFoodDispComp::ReleaseFood()
{
	ResetReleaseTime();
	const AVisFoodData& data = *GetFoodDispData();
	const int limit = GetFoodDispData()->GetMaxReleasedHardLimit();
	int count = GetFoodDispData()->GetNumReleased();
	if (m_iNumSpawned > GetFoodDispData()->GetMaxReleasedForTrigger())
		return;
	if (count + m_iNumSpawned >= limit)
	{
		if (m_iNumSpawned == limit)
			return;
		count = limit - m_iNumSpawned;
	}
	const std::string name = data.GetFoodTypeCodeName(m_iFoodType).GetCString().GetString(0);
	AUnitManager& manager = *AUnitManager::GetUnitManager();
	AUnitFactoryUnitType* type = manager.GetUnitFactory()->GetUnitType(data.GetFoodTypeCodeName(m_iFoodType));

	const bool isThrowing = GetFlag(FLAG_THROWS);
	if (isThrowing)
		SetDoorsOpen(false);
	bool isBlocked[NUM_REGIONS];
	if (isThrowing || GetFlag(FLAG_HAS_SPLITTER))
	{
		DetermineValidRegions(isBlocked);
		if (isThrowing && std::all_of(isBlocked, isBlocked + NUM_REGIONS, [](bool blocked) { return blocked; }))
			return;
	}
	AUnitBuilding& building = *GetBuilding();
	if (GetFlag(FLAG_HAS_SPLITTER))
	{
		const int region = AUnitBuilding::ConvertVectorToFacing(building.GetSteer().GetFacingDir()) * 2;
		m_bIsLeftFree = !isBlocked[region % NUM_REGIONS];
		m_bIsRightFree = !isBlocked[(region + NUM_REGIONS / 2) % NUM_REGIONS];
	}

	Toshi::TRandom& random = jpog::GetGameRandom();
	for (int i = 0; i < count; ++i)
	{
		const int cost = GetFoodDispData()->GetFoodTypeCost(m_iFoodType);
		AUnit* food = nullptr;
		if (cost <= AParkManager::GetPlayerInfo()->GetPlayerMoney())
		{
			building.GetCommonBuildingComponent()->HaveExpense(cost, APlayerInfo::MONEY_UPKEEP);
			food = manager.CreateUnit(name.c_str(), TVector3::VEC_ZERO, TVector3::VEC_POSX);
		}
		if (food == nullptr)
		{
			if (!isThrowing)
				SetDoorsOpen(false);
			return;
		}
		static_cast<AUnitFood*>(food)->SetDispenserOwner(&building);
		++m_iNumSpawned;
		if (!isThrowing)
		{
			building.UnitEnterBuildingNetwork(*food, static_cast<AInteriorNetworkNames::NetworkTypes>(2), i);
			continue;
		}
		float angle = 0.0f;
		if (!GetRandomAngleInRegion(isBlocked, angle))
		{
			food->UnitExitPark();
			return;
		}
		const Throw tumble(*type);
		TVector3 position = building.GetSteer().GetPosition();
		position.y -= m_fThrowHeight;
		TVector3 velocity = TVector3::VEC_POSX;
		velocity.RotateY(-angle);
		velocity.y = -(random.GetFloat() * m_fThrowUpRandom + m_fThrowUp);
		velocity.Normalise();
		velocity.Multiply(random.GetFloat() * m_fThrowSpeedRandom + m_fThrowSpeed);
		food->SwitchSteeringClass(ADynamicsSteer::m_sClass);
		auto& steer = static_cast<ADynamicsSteer&>(food->GetSteer());
		steer.SetPosition(position);
		steer.SetVelocity(velocity);
		steer.SetRollSpeedBase(random.GetFloat() * tumble.rollSpeedRandom + tumble.rollSpeed);
		steer.SetYawSpeedBase(random.GetFloat() * tumble.yawSpeedRandom + tumble.yawSpeed);
		steer.SetRollSpeedRatio(0.0f);
		steer.SetYawSpeedRatio(0.0f);
		steer.SetBounceFactor(random.GetFloat() * tumble.bounceRandom + tumble.bounce);
		steer.SetFriction(random.GetFloat() * tumble.frictionRandom + tumble.friction);
		steer.SetPositionOffset(tumble.offset);
		static_cast<AVisibleUnit*>(food)->SetVisible(true);
		static_cast<AVisibleUnit*>(food)->SetRender(true);
	}
}

void AFoodDispComp::ResetReleaseTime()
{
	const float delay = GetFoodDispData()->GetFoodTypeDelay(m_iFoodType);
	if (m_fFrequency > 0.0f)
		m_fNextReleaseTime = delay / m_fFrequency + AParkManager::GetParkTime()->GetTotalParkTime();
	else
		m_fNextReleaseTime = TMath::MAXFLOAT;
}

void AFoodDispComp::UpdateReleaseTime()
{
	ResetReleaseTime();
}

void AFoodDispComp::SpawnedUnitHasDied()
{
	if (m_iNumSpawned > 0)
		--m_iNumSpawned;
}

void AFoodDispComp::DebugCreateAllSlaveUnits()
{
	if (GetOwner()->GetTypeInfo()->GetNumUnits() > 1)
		return; // only for the first of its type
	const AVisFoodData& data = *GetFoodDispData();
	const std::string name = data.GetFoodTypeCodeName(m_iFoodType).GetCString().GetString(0);
	const TVector3 centre = GetBuilding()->GetSteer().GetPosition();
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (int left = GetFoodDispData()->GetMaxReleasedHardLimit() - m_iNumSpawned; left > 0; --left)
	{
		TVector3 position = centre;
		position.x += random.GetFloat2() * SLAVE_DISTANCE;
		position.z += random.GetFloat2() * SLAVE_DISTANCE;
		AUnitManager::GetUnitManager()->CreateUnit(name.c_str(), position, TVector3::VEC_POSX);
		++m_iNumSpawned;
	}
}

// --- The surroundings ---

void AFoodDispComp::DetermineValidRegions(bool* const isBlocked)
{
	AUnitBuilding& building = *GetBuilding();
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const TVector2 centre = building.GetFootPrintCentre();
	const TVector2 half = building.GetHalfFootPrint();
	const int halfBlock = static_cast<int>(ASimJPTerrain::s_uiTerrainUIBlockSize >> 1U);
	const int left = static_cast<int>(centre.x - half.x) + halfBlock;
	const int top = static_cast<int>(centre.y - half.y) + halfBlock;
	const int right = static_cast<int>(centre.x + half.x) - halfBlock + 1;
	const int bottom = static_cast<int>(centre.y + half.y) - halfBlock + 1;
	const int width = static_cast<int>(half.x) * 2;
	const int depth = static_cast<int>(half.y) * 2;
	for (int i = 0; i < NUM_REGIONS; ++i)
	{
		const int x = ms_aiRegionXShift[i] * width;
		const int z = ms_aiRegionZShift[i] * depth;
		isBlocked[i] = terrain.IsBuildingInRegion(left + x, top + z, right + x, bottom + z) ||
		               terrain.IsRoadInRegion(left + x, top + z, right + x, bottom + z);
	}
	for (int corner = 1; corner < NUM_REGIONS; corner += 2)
		isBlocked[corner] = isBlocked[corner] || isBlocked[corner - 1] || isBlocked[(corner + 1) % NUM_REGIONS];
}

bool AFoodDispComp::GetRandomAngleInRegion(const bool* const isBlocked, float& angle)
{
	int weights[NUM_REGIONS]; // each with those before it
	int total = 0;
	for (int i = 0; i < NUM_REGIONS; ++i)
	{
		total += isBlocked[i] ? 0 : 1;
		weights[i] = total;
	}
	if (total == 0)
		return false;
	Toshi::TRandom& random = jpog::GetGameRandom();
	const int pick = std::min(
	    static_cast<int>(static_cast<float>(total) * (random.GetFloat() * (1.0f - TMath::FLOATEPSILON))), total);
	const auto region = static_cast<float>(std::upper_bound(weights, weights + NUM_REGIONS, pick) - weights);
	const float step = TMath::TWO_PI / static_cast<float>(NUM_REGIONS);
	angle = ((random.GetFloat() - 0.5f) + region) * step;
	if (angle < 0.0f)
		angle += TMath::TWO_PI;
	return true;
}

void AFoodDispComp::SetDoorsOpen(bool isOpen)
{
	if (m_iDoorAnim == NO_DOOR)
		return;
	auto& door = static_cast<ADoorAnimation&>(GetBuilding()->GetBuildingAnimation(m_iDoorAnim));
	if (isOpen)
		door.RequestDoorOpen();
	else
		door.StopRequestingDoorOpen();
}

bool AFoodDispComp::IsDoorFinishedOpening()
{
	return m_iDoorAnim == NO_DOOR ||
	       static_cast<ADoorAnimation&>(GetBuilding()->GetBuildingAnimation(m_iDoorAnim)).IsFinishedRaising();
}

// Something that moves stands in the middle of the building.
bool AFoodDispComp::IsChuteObstructed()
{
	const TVector2 centre = GetBuilding()->GetFootPrintCentre();
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    centre.GetVector3XZ(), CHUTE_DIAGONAL * CHUTE_SIZE, count, true, MAX_IN_CHUTE, false, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit& unit = *units[i].m_pUnit;
		if (unit.IsDying() || unit.IsBuilding())
			continue;
		const TVector3 position = unit.GetSteer().GetPosition();
		if (position.x >= centre.x - CHUTE_SIZE && position.x <= centre.x + CHUTE_SIZE &&
		    position.z >= centre.y - CHUTE_SIZE && position.z <= centre.y + CHUTE_SIZE)
			return true;
	}
	return false;
}

// --- For the accessors ---

void AFoodDispComp::GetCurrentFoodTypeScreenName(PPropertyValue& value)
{
	value = GetFoodDispData()->GetFoodTypeScreenName(m_iFoodType);
}

void AFoodDispComp::CanModifyFoodType(bool& canDecrease, bool& canIncrease)
{
	const bool isBusy = GetFlag(FLAG_BUSY);
	canDecrease = !isBusy && m_iFoodType > 0;
	canIncrease = !isBusy && m_iFoodType < GetFoodDispData()->GetNumFoodTypes() - 1;
}

void AFoodDispComp::ModifyFoodType(const PPropertyValue& value)
{
	if (GetFlag(FLAG_BUSY))
		return;
	if (value.GetInteger() >= 0)
		m_iFoodType = std::min(m_iFoodType + 1, GetFoodDispData()->GetNumFoodTypes() - 1);
	else
		m_iFoodType = std::max(m_iFoodType - 1, 0);
	ResetReleaseTime();
}

void AFoodDispComp::GetFrequency(PPropertyValue& value)
{
	value = m_fFrequency;
}

void AFoodDispComp::SetFrequency(const PPropertyValue& value)
{
	m_fFrequency = value.GetFloat();
}

void AFoodDispComp::CanModifyFrequency(bool& canDecrease, bool& canIncrease)
{
	canDecrease = m_fFrequency > 0.0f;
	canIncrease = m_fFrequency < 1.0f;
}

void AFoodDispComp::GetDispenseMode(PPropertyValue& value)
{
	value = Toshi::TSystem::GetLocale()->Get(TEXT_DISPENSE_MODE + m_eMode);
}

void AFoodDispComp::CanModifyDispenseMode(bool& canDecrease, bool& canIncrease)
{
	canDecrease = m_eMode > MODE_MANUAL;
	canIncrease = m_eMode < MODE_AUTO;
}

void AFoodDispComp::ModifyDispenseMode(const PPropertyValue& value)
{
	m_eMode += value.GetInteger() >= 0 ? 1 : -1;
	ResetReleaseTime();
}

void AFoodDispComp::CanDispenseNow(bool& canDecrease, bool& canIncrease)
{
	const bool canDispense = m_iNumSpawned < GetFoodDispData()->GetMaxReleasedHardLimit() && !GetFlag(FLAG_BUSY) &&
	                         !(GetFlag(FLAG_CHECKS_CHUTE) && IsChuteObstructed());
	canIncrease = canDispense;
	canDecrease = canDispense;
}

void AFoodDispComp::DispenseNow(const PPropertyValue&)
{
	if (GetBuilding()->IsDamagedStopWorking())
	{
		AUnitBuilding::TriggerDamagedStopWorkingPopup();
		return;
	}
	StartReleaseFood();
	ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(1),
	                                        static_cast<ASoundManager::VOICETYPE>(6));
}

void AFoodDispComp::GetDispenseCost(PPropertyValue& value)
{
	value = GetFoodDispData()->GetFoodTypeCost(m_iFoodType);
}

void AFoodDispComp::SetUpgradeEnableFeedingSystem(const PPropertyValue& value)
{
	SetFlag(FLAG_ENABLED, value.GetBoolean());
}
