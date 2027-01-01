#include "game/ADinoPerception.h"

#include "game/AActiveUnit.h"
#include "game/AConstants.h"
#include "game/ACreatureSteer.h"
#include "game/ADNAManager.h"
#include "game/ADinoInfo.h"
#include "game/ADinoList.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/ASteerManager.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AUnitNNPerception.h"
#include "game/AUnitTraits.h"
#include "game/AVisitorInterface.h"
#include "game/GameKernel.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/time/THPTimer.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

using Toshi::TClass;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(ADinoPerception, APerception, 0x10002)

namespace
{

constexpr float MIN_VISIBILITY = 0.2f;
constexpr int MAX_UNITS_OF_TYPE[ADinoPerception::NUM_UNIT_TYPES] = {7, 0, 6, 7, 5};

float GetTime()
{
	return jpog::GetGameKernel()->GetSystemTimer()->GetCurrent();
}

AUnit* FindUnit(unsigned int id)
{
	return AUnitManager::GetUnitManager()->UnitRetrieveByUID_TempPtr(id);
}

ASteer& GetSteer(const AUnit& unit)
{
	return const_cast<AUnit&>(unit).GetSteer();
}

// A time that was saved when the timer was at `savedNow`.
float AdjustTime(float time, float savedNow, float now)
{
	return now + -(-time + savedNow);
}

// 1 beside the unit and 0 where it can't see any more.
float GetNearness(const AUnit& self, float distanceSq)
{
	const float visual = self.GetTrait(TRAIT_VISUAL);
	const float nearness = -(distanceSq / (visual * visual)) + 1.0f;
	return std::clamp(nearness, 0.0f, 1.0f);
}

} // namespace

ADinoPerception::ADinoPerception() : m_vWaterPosition(TVector3::VEC_ZERO), m_fWaterValidity(5.0f)
{
	m_oWater.m_fMagnitude = 1.0f;
}

ADinoPerception::~ADinoPerception() = default;

void ADinoPerception::ForceRefresh()
{
	m_oCache.m_bRefresh = true;
}

float ADinoPerception::GetDanger(AvailabilityType type, const AUnit& self, AUnit** other)
{
	if (other)
		*other = nullptr;
	const APUnitAnalysisCacheData* data = GetHighestUnit(type, self, DefaultCmpFn, nullptr);
	if (!data)
		return 0.0f;
	AUnit* unit = FindUnit(data->m_uiUnitUID);
	if (other)
		*other = unit;
	if (!unit || unit->IsUnitDead() || unit->GetCurrentlyInsideBuilding())
		return 0.0f;
	return GetNearness(self, data->m_fDistanceSq);
}

float ADinoPerception::GetTerritoryRating(const AUnit&) const
{
	return 0.0f;
}

float ADinoPerception::GetHighestAvailability(AvailabilityType type, const AUnit& self)
{
	const APUnitAnalysisCacheData* data = GetHighestUnit(type, self, DefaultCmpFn, nullptr);
	if (!data)
		return 0.0f;
	const AUnit* unit = FindUnit(data->m_uiUnitUID);
	if (unit && unit->IsLure())
		return 1.0f;
	return GetNearness(self, data->m_fDistanceSq);
}

unsigned int ADinoPerception::GetHighestUnitUID(AvailabilityType type, const AUnit& self)
{
	return GetHighestUnitUID(type, self, DefaultCmpFn);
}

unsigned int ADinoPerception::GetHighestUnitUID(AvailabilityType type, const AUnit& self, Filter filter)
{
	const APUnitAnalysisCacheData* data = GetHighestUnit(type, self, filter, nullptr);
	return data ? data->m_uiUnitUID : 0;
}

unsigned int ADinoPerception::GetHighestUnitUID(const AUnit& self, Filter filter)
{
	const APUnitAnalysisCacheData* data = m_oCache.GetClosestOfAnyType(self, filter);
	return data ? data->m_uiUnitUID : 0;
}

// The place isn't used: the original passes null.
unsigned int ADinoPerception::GetHighestUnitUID_PosOffset(AvailabilityType type, const AUnit& self, const TVector3&)
{
	const APUnitAnalysisCacheData* data = GetHighestUnit(type, self, DefaultCmpFn, nullptr);
	return data ? data->m_uiUnitUID : 0;
}

int ADinoPerception::GetAvailabilityCount(AvailabilityType type)
{
	switch (type)
	{
	case AVAILABILITY_FRIEND:
	case AVAILABILITY_MATE:
	case AVAILABILITY_PLAY:
		return m_oCache.m_aiCounts[NNPERCEPTION_SOCIAL];
	case AVAILABILITY_FOOD:
		return m_oCache.m_aiCounts[NNPERCEPTION_FOOD];
	case AVAILABILITY_WATER:
		return m_oCache.m_aiCounts[NNPERCEPTION_DRINK];
	case AVAILABILITY_COMPETITOR:
		return m_oCache.m_aiCounts[NNPERCEPTION_COMPETITOR];
	case AVAILABILITY_AGGRESSOR:
		return m_oCache.m_aiCounts[NNPERCEPTION_THREAT];
	default:
		return 0;
	}
}

bool ADinoPerception::GetHighestAvailabilityPos(AvailabilityType type, const AUnit& self, TVector3& position)
{
	const APUnitAnalysisCacheData* data = GetHighestUnit(type, self, DefaultCmpFn, nullptr);
	if (!data)
		return false;
	if (type == AVAILABILITY_WATER)
	{
		position = m_vWaterPosition;
		return true;
	}
	const AUnit* unit = FindUnit(data->m_uiUnitUID);
	if (!unit)
		return false;
	position = GetSteer(*unit).GetPosition();
	return true;
}

bool ADinoPerception::GetClosestWaterHeight(const AUnit& self, TVector3& position, float height)
{
	if (!GetClosestWater(self, DefaultCmpFn, &height))
		return false;
	position = m_vWaterPosition;
	return true;
}

float ADinoPerception::GetSpeciesCrowding(const AUnit& self)
{
	return m_oCache.GetSpeciesCrowding(self);
}

void ADinoPerception::AddUnitToPerception(const AUnit& self, const AUnit& other, bool isSeen)
{
	constexpr float ANY_DISTANCE = 1000000.0f;
	if (m_oCache.CanAdd(self, other) && (!isSeen || IsDetectable(self, other)))
		m_oCache.Add(self, const_cast<AUnit&>(other), GetTime(), ANY_DISTANCE, nullptr);
}

void ADinoPerception::ExcludeUnitTemporary(const AUnit&, const AUnit&)
{
}

int ADinoPerception::GetUnitCount(const AUnit& self, Filter filter)
{
	return m_oCache.Count(self, filter);
}

bool ADinoPerception::Serialise(ASaveData& data)
{
	data.StartSubSection("Perception");
	data.PutValue("TimeAdj", GetTime());
	data.PutValue("ID", m_oWater.m_uiUnitUID);
	data.PutValue("DistSq", m_oWater.m_fDistanceSq);
	data.PutValue("Type", static_cast<unsigned int>(m_oWater.m_eType));
	data.PutValue("Mag", m_oWater.m_fMagnitude);
	data.PutValue("Time", m_oWater.m_fTime);
	data.PutValue("Invalidate", m_oWater.m_fValidity);
	data.PutValue("WaterPos", m_vWaterPosition);
	m_oCache.Serialise(data);
	data.EndSubSection("Perception");
	return true;
}

bool ADinoPerception::Deserialise(ASaveData& data)
{
	data.StartSubSection("Perception");
	float savedNow = 0.0f;
	data.GetValue("TimeAdj", savedNow);
	data.GetValue("ID", m_oWater.m_uiUnitUID);
	data.GetValue("DistSq", m_oWater.m_fDistanceSq);
	unsigned int type = NNPERCEPTION_NONE;
	data.GetValue("Type", type);
	m_oWater.m_eType = static_cast<NNPERCEPTION_OUTPUTS>(type);
	data.GetValue("Mag", m_oWater.m_fMagnitude);
	data.GetValue("Time", m_oWater.m_fTime);
	data.GetValue("Invalidate", m_oWater.m_fValidity);
	data.GetValue("WaterPos", m_vWaterPosition);
	m_oWater.m_fTime = AdjustTime(m_oWater.m_fTime, savedNow, GetTime());
	m_oCache.Deserialise(data);
	data.EndSubSection("Perception");
	return true;
}

void ADinoPerception::PrintDebugData()
{
}

void ADinoPerception::DeactivateUnitCache(const TNodeList<APUnitAnalysisCacheData>& units)
{
	for (APUnitAnalysisCacheData* data = units.Begin(); data != units.End(); data = data->Next())
	{
		if (!data->m_bCounted)
			continue;
		data->m_bCounted = false;
		AUnit* unit = FindUnit(data->m_uiUnitUID);
		if (unit && !unit->IsDying())
			static_cast<AVisitorInterface*>(unit)->DecrementDinoInterest();
	}
}

const ADinoPerception::APUnitAnalysisCacheData* ADinoPerception::GetHighestUnit(AvailabilityType type,
                                                                                const AUnit& self, Filter filter,
                                                                                const TVector3* position)
{
	NNPERCEPTION_OUTPUTS unitType = NNPERCEPTION_NONE;
	switch (type)
	{
	case AVAILABILITY_FRIEND:
	case AVAILABILITY_MATE:
	case AVAILABILITY_PLAY:
		unitType = NNPERCEPTION_SOCIAL;
		break;
	case AVAILABILITY_FOOD:
		unitType = NNPERCEPTION_FOOD;
		break;
	case AVAILABILITY_WATER:
		return GetClosestWater(self, filter, nullptr);
	case AVAILABILITY_COMPETITOR:
		unitType = NNPERCEPTION_COMPETITOR;
		break;
	case AVAILABILITY_AGGRESSOR:
		unitType = NNPERCEPTION_THREAT;
		break;
	case AVAILABILITY_LURE:
		return GetClosestLure(self, filter);
	default:
		return nullptr;
	}
	return position ? m_oCache.GetClosestTo(unitType, self, filter, *position)
	                : m_oCache.GetClosest(unitType, self, filter);
}

bool ADinoPerception::IsDetectable(const AUnit& self, const AUnit& other)
{
	constexpr float COS_150_DEGREES = -0.8660254f;
	const TVector3 facing = GetSteer(self).GetFacingDir();
	const TVector3 otherFacing = GetSteer(other).GetFacingDir();
	return TVector3::DotProduct(facing, otherFacing) < COS_150_DEGREES;
}

const ADinoPerception::APUnitAnalysisCacheData* ADinoPerception::GetClosestWater(const AUnit& self, Filter,
                                                                                 float* height)
{
	constexpr int STEP = 4; // also the size of the cells of ASteerManager
	const ASimJPTerrain* terrain = AParkManager::GetTerrain();
	const float now = GetTime();
	if (-m_oWater.m_fTime + now < m_oWater.m_fValidity)
	{
		if (m_oWater.m_eType != NNPERCEPTION_DRINK)
			return nullptr;
		if (terrain->IsWater(static_cast<int>(m_vWaterPosition.x), static_cast<int>(m_vWaterPosition.z)))
			return &m_oWater;
		m_oWater.m_eType = NNPERCEPTION_NONE;
		return nullptr;
	}

	if (terrain == nullptr) // not in the original, which always has one
		return nullptr;

	const int visual = static_cast<int>(self.GetTrait(TRAIT_VISUAL));
	ACreatureSteer& steer = static_cast<ACreatureSteer&>(GetSteer(self));
	const TVector3 position = steer.GetPosition();
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.z);
	const float maxHeight = height ? *height : -jpog::GetWaterHeight() + -0.1f;
	bool isFound = false;
	int offsetX = visual + STEP;
	int offsetZ = visual + STEP;
	for (int waterX = std::max(x - visual, 0); waterX <= x + visual; waterX += STEP)
	{
		for (int waterZ = std::max(z - visual, 0); waterZ <= z + visual; waterZ += STEP)
		{
			if (!terrain->IsWater(waterX, waterZ) ||
			    std::abs(waterZ - z) + std::abs(waterX - x) >= std::abs(offsetX) + std::abs(offsetZ))
				continue;
			const float waterHeight = terrain->GetHeightField()->GetHeight(static_cast<unsigned int>(waterX),
			                                                               static_cast<unsigned int>(waterZ));
			if (waterHeight >= maxHeight ||
			    !ASteerManager::GetSteerManager()->IsPassable(waterX / STEP, waterZ / STEP, steer.GetLevel()))
				continue;
			float visibility = 0.0f;
			terrain->IsLineObstructed(x, z, waterX, waterZ, &visibility, true, true);
			if (visibility < MIN_VISIBILITY)
				continue;
			isFound = true;
			offsetX = waterX - x;
			offsetZ = waterZ - z;
		}
	}
	if (!isFound)
		return nullptr;
	m_oWater.m_uiUnitUID = 0;
	m_oWater.m_eType = NNPERCEPTION_DRINK;
	m_oWater.m_fDistanceSq = static_cast<float>(offsetX * offsetX + offsetZ * offsetZ);
	m_oWater.m_fTime = now;
	m_oWater.m_fValidity = m_fWaterValidity;
	m_oWater.m_fMagnitude = 1.0f;
	m_vWaterPosition = TVector3(static_cast<float>(x + offsetX), 0.0f, static_cast<float>(z + offsetZ));
	AParkManager::GetTerrain()->SafeGetHeight(m_vWaterPosition);
	return &m_oWater;
}

const ADinoPerception::APUnitAnalysisCacheData* ADinoPerception::GetClosestLure(const AUnit& self, Filter)
{
	constexpr float MAX_DISTANCE_SQ = 10000.0f;
	if (!self.IsDinosaur())
		return nullptr;
	AActiveUnit& dinosaur = const_cast<AActiveUnit&>(static_cast<const AActiveUnit&>(self));
	if (!dinosaur.IsNearLure())
		return nullptr;
	const TManagedPtr<AUnitProxy>& proxy = dinosaur.GetNearbyLure();
	const AUnit* lure = proxy ? proxy->GetUnit() : nullptr;
	if (lure)
	{
		const float distanceSq = TVector3::DistanceSq(GetSteer(self).GetPosition(), GetSteer(*lure).GetPosition());
		if (distanceSq <= MAX_DISTANCE_SQ)
		{
			m_oLure.m_fDistanceSq = distanceSq;
			m_oLure.m_uiUnitUID = lure->GetUID();
			return &m_oLure;
		}
	}
	dinosaur.SetNoLongerNearLure();
	return nullptr;
}

bool ADinoPerception::DefaultCmpFn(const AUnit&, const AUnit&, const AUnit*, bool&)
{
	return true;
}

// The units

ADinoPerception::UnitCache::UnitCache() : m_bRefresh(true), m_fTimeStamp(0.0f), m_aiCounts()
{
	for (APUnitAnalysisCacheData& data : m_aData)
		m_oFree.InsertTail(&data);
}

ADinoPerception::UnitCache::~UnitCache()
{
	DeactivateUnitCache(m_oUnits);
	// The lists don't own them.
	while (!m_oFree.IsEmpty())
		m_oFree.Remove(m_oFree.Begin());
	while (!m_oUnits.IsEmpty())
		m_oUnits.Remove(m_oUnits.Begin());
}

bool ADinoPerception::UnitCache::Refresh(const AUnit& self, float time)
{
	constexpr unsigned int MAX_NEAR_UNITS = 70;
	constexpr float RETRY_TIME = 1.0f;
	if (m_bRefresh)
	{
		std::fill(std::begin(m_aiCounts), std::end(m_aiCounts), 0);
		float distances[NUM_UNIT_TYPES] = {};
		m_bRefresh = false;
		DeactivateUnitCache(m_oUnits);
		m_oFree.TakeAll(m_oUnits);
		unsigned int count = 0;
		const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
		    GetSteer(self).GetPosition(), self.GetTrait(TRAIT_VISUAL), count, false, MAX_NEAR_UNITS, false, nullptr);
		if (count == 0)
			return false;
		for (unsigned int i = 0; i < count; ++i)
		{
			AUnit& unit = *units[i].m_pUnit;
			if (unit.GetUID() != self.GetUID() && unit.GetNNPerception() && !unit.IsWaste())
				Add(self, unit, time, units[i].m_fReach, distances);
		}
	}
	if (!m_oUnits.IsEmpty())
		return true;
	if (-m_fTimeStamp + time > RETRY_TIME)
	{
		m_bRefresh = true;
		m_fTimeStamp = time;
	}
	return false;
}

void ADinoPerception::UnitCache::Add(const AUnit& self, AUnit& unit, float time, float distance, float* distances)
{
	constexpr float MAX_THREAT_SCALE = 10.0f;
	if (const_cast<AUnit&>(self).GetLineToUnitVisiblityRating(unit) < MIN_VISIBILITY)
		return;
	// Those that have killed more are a bigger threat.
	float threatScale = (-self.GetKillExpScore() + unit.GetKillExpScore()) + 1.0f;
	TMath::Clip(threatScale, 0.0f, MAX_THREAT_SCALE);
	const NNPERCEPTION_OUTPUTS type = self.GetNNPerception()->GetOutputType(unit, NNPERCEPTION_THREAT, threatScale);
	if (type == NNPERCEPTION_NONE)
		return;
	if (m_aiCounts[type] >= MAX_UNITS_OF_TYPE[type])
	{
		// Quirk `perception-nearer`: one that is nearer than others comes in too, but the original doesn't remove the
		// one that is further away.
		if (!distances || distance > distances[type])
			return;
		--m_aiCounts[type];
	}
	APUnitAnalysisCacheData* data = TakeFree();
	if (!data)
		return;
	data->m_eType = type;
	data->m_uiUnitUID = unit.GetUID();
	data->m_bCounted = unit.IsVisitor();
	if (data->m_bCounted)
		static_cast<AVisitorInterface&>(unit).IncrementDinoInterest();
	data->m_fTime = time;
	data->m_fValidity = 1.0f;
	data->m_fMagnitude = 1.0f;
	data->m_fDistanceSq = 1.0f;
	++m_aiCounts[type];
	if (distances)
		distances[type] = std::max(distances[type], distance);
}

bool ADinoPerception::UnitCache::CanAdd(const AUnit& self, const AUnit& unit) const
{
	if (unit.GetUID() == self.GetUID() || m_oUnits.Count() >= MAX_UNITS)
		return false;
	for (const APUnitAnalysisCacheData* data = m_oUnits.Begin(); data != m_oUnits.End(); data = data->Next())
	{
		if (data->m_uiUnitUID == unit.GetUID())
			return false;
	}
	return true;
}

const ADinoPerception::APUnitAnalysisCacheData* ADinoPerception::UnitCache::GetClosest(NNPERCEPTION_OUTPUTS type,
                                                                                       const AUnit& self, Filter filter)
{
	const float now = GetTime();
	if (!Refresh(self, now))
		return nullptr;
	const float visual = self.GetTrait(TRAIT_VISUAL);
	const float visualSq = visual * visual;
	const APUnitAnalysisCacheData* best = nullptr;
	const AUnit* bestUnit = nullptr;
	for (APUnitAnalysisCacheData* data = m_oUnits.Begin(); data != m_oUnits.End(); data = data->Next())
	{
		CheckTime(*data, now);
		if (type != NNPERCEPTION_NONE && data->m_eType != type)
			continue;
		const AUnit* unit = FindUnit(data->m_uiUnitUID);
		bool isLast = false;
		if (!unit || !filter(self, *unit, bestUnit, isLast))
			continue;
		TVector3 distance = GetSteer(*unit).GetPosition() - GetSteer(self).GetPosition();
		distance.y = 0.0f;
		data->m_fDistanceSq = distance.MagnitudeSq();
		const float visibility = unit->GetVisibility();
		const float visibilitySq = visibility * visibility;
		// The original goes on after the last one.
		if (isLast ||
		    (data->m_fDistanceSq <= visibilitySq * visualSq && (!best || best->m_fDistanceSq > data->m_fDistanceSq)))
		{
			best = data;
			bestUnit = unit;
		}
	}
	return best;
}

const ADinoPerception::APUnitAnalysisCacheData* ADinoPerception::UnitCache::GetClosestOfAnyType(const AUnit& self,
                                                                                                Filter filter)
{
	return GetClosest(NNPERCEPTION_NONE, self, filter);
}

const ADinoPerception::APUnitAnalysisCacheData* ADinoPerception::UnitCache::GetClosestTo(NNPERCEPTION_OUTPUTS type,
                                                                                         const AUnit& self,
                                                                                         Filter filter,
                                                                                         const TVector3& position)
{
	const float now = GetTime();
	if (!Refresh(self, now))
		return nullptr;
	const APUnitAnalysisCacheData* best = nullptr;
	const AUnit* bestUnit = nullptr;
	float bestDistanceSq = 0.0f;
	for (const APUnitAnalysisCacheData* data = m_oUnits.Begin(); data != m_oUnits.End(); data = data->Next())
	{
		CheckTime(*data, now);
		if (data->m_eType != type)
			continue;
		const AUnit* unit = FindUnit(data->m_uiUnitUID);
		bool isLast = false;
		if (!unit || !filter(self, *unit, bestUnit, isLast))
			continue;
		const float distanceSq = (GetSteer(*unit).GetPosition() - position).MagnitudeSq();
		if (isLast || !best || bestDistanceSq >= distanceSq)
		{
			best = data;
			bestUnit = unit;
			bestDistanceSq = distanceSq;
		}
	}
	return best;
}

int ADinoPerception::UnitCache::Count(const AUnit& self, Filter filter) const
{
	int count = 0;
	for (const APUnitAnalysisCacheData* data = m_oUnits.Begin(); data != m_oUnits.End(); data = data->Next())
	{
		const AUnit* unit = FindUnit(data->m_uiUnitUID);
		bool isLast = false;
		if (unit && filter(self, *unit, nullptr, isLast))
			++count;
	}
	return count;
}

// How much the other species around disturb the dinosaur.
float ADinoPerception::UnitCache::GetSpeciesCrowding(const AUnit& self) const
{
	const auto getSpecies = [](const AUnit& unit)
	{ return const_cast<AUnitDinosaur&>(static_cast<const AUnitDinosaur&>(unit)).GetDinoIndex(); };
	const unsigned short selfId = self.GetUnitFlagID();
	const int selfSpecies = getSpecies(self);
	const ADinoList& species = *AParkManager::GetDNAManager()->GetDinoList();
	unsigned int seen = 1u << (selfSpecies & 31); // a bit for each species
	unsigned int otherEra = 0;
	unsigned int notFriends = 0;
	for (const APUnitAnalysisCacheData* data = m_oUnits.Begin(); data != m_oUnits.End(); data = data->Next())
	{
		const AUnit* unit = FindUnit(data->m_uiUnitUID);
		if (!unit || unit->IsDying() || !unit->IsDinosaur() || unit->IsUnitDead())
			continue;
		const int unitSpecies = getSpecies(*unit);
		const unsigned int bit = 1u << (unitSpecies & 31);
		if (seen & bit)
			continue;
		seen |= bit;
		if (unitSpecies == selfSpecies)
			continue;
		if (species.GetDinoInfo(unitSpecies)->GetPeriod() != species.GetDinoInfo(selfSpecies)->GetPeriod())
			otherEra |= bit;
		else if (!unit->IsPreferredPrey(selfId) && !unit->IsPlaymate(selfId))
			notFriends |= bit;
	}
	float crowding = 0.0f;
	for (int i = 0; i < species.GetNumDinoTypes(); ++i)
	{
		const unsigned int bit = 1u << (i & 31);
		if (otherEra & bit)
			crowding += AConstants::GetFloatConstant(AConstantTypes::DinoCrowdWeightSpeciesOtherEra);
		else if (notFriends & bit)
			crowding += AConstants::GetFloatConstant(AConstantTypes::DinoCrowdWeightSpeciesSameEraNotFriend);
	}
	return std::min(crowding, 1.0f);
}

void ADinoPerception::UnitCache::Serialise(ASaveData& data) const
{
	const auto isSaved = [](const APUnitAnalysisCacheData& unitData)
	{
		AUnit* unit = FindUnit(unitData.m_uiUnitUID);
		return unit && unit->IsSerialiseable();
	};
	data.PutValue("TimeAdj", GetTime());
	data.PutValue("TimeStamp", m_fTimeStamp);
	data.PutValue("Refresh", m_bRefresh);
	int count = 0;
	for (const APUnitAnalysisCacheData* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
		count += isSaved(*unit);
	data.PutValue("Units", count);
	for (const APUnitAnalysisCacheData* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (!isSaved(*unit))
			continue;
		data.PutValue("ID", unit->m_uiUnitUID);
		data.PutValue("DistSq", unit->m_fDistanceSq);
		data.PutValue("Type", static_cast<unsigned int>(unit->m_eType));
		data.PutValue("Mag", std::isfinite(unit->m_fMagnitude) ? unit->m_fMagnitude : 0.0f);
		data.PutValue("Time", unit->m_fTime);
		data.PutValue("Invalidate", unit->m_fValidity);
	}
}

void ADinoPerception::UnitCache::Deserialise(ASaveData& data)
{
	const float now = GetTime();
	float savedNow = 0.0f;
	data.GetValue("TimeAdj", savedNow);
	data.GetValue("TimeStamp", m_fTimeStamp);
	data.GetValue("Refresh", m_bRefresh);
	if (data.GetClassVersionMinor(m_sClass) < 2)
	{
		int friends = 0;
		data.GetValue("Friends", friends);
	}
	m_fTimeStamp = AdjustTime(m_fTimeStamp, savedNow, now);
	m_oFree.TakeAll(m_oUnits);
	int count = 0;
	data.GetValue("Units", count);
	for (int i = 0; i < count; ++i)
	{
		APUnitAnalysisCacheData* unit = TakeFree();
		if (!unit)
			break; // the original crashes, but it doesn't save more
		data.GetValue("ID", unit->m_uiUnitUID);
		data.GetValue("DistSq", unit->m_fDistanceSq);
		unsigned int type = NNPERCEPTION_NONE;
		data.GetValue("Type", type);
		unit->m_eType = static_cast<NNPERCEPTION_OUTPUTS>(type);
		data.GetValue("Mag", unit->m_fMagnitude);
		data.GetValue("Time", unit->m_fTime);
		data.GetValue("Invalidate", unit->m_fValidity);
		unit->m_fTime = AdjustTime(unit->m_fTime, savedNow, now);
		unit->m_bCounted = false;
	}
}

void ADinoPerception::UnitCache::CheckTime(const APUnitAnalysisCacheData& data, float time)
{
	if (-data.m_fTime + time > data.m_fValidity)
	{
		m_bRefresh = true;
		m_fTimeStamp = time;
	}
}

ADinoPerception::APUnitAnalysisCacheData* ADinoPerception::UnitCache::TakeFree()
{
	if (m_oFree.IsEmpty())
		return nullptr;
	APUnitAnalysisCacheData* data = m_oFree.Last();
	m_oFree.Remove(data);
	m_oUnits.InsertTail(data);
	return data;
}
