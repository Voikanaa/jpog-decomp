#include "game/AEnclosureAnalyser.h"

#include "game/AActionValues.h"
#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/ADinoList.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "game/WeightedChoice.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;
using Types = AConstantTypes;

namespace
{

constexpr unsigned char DRIVE_SEDATED = 4;
constexpr unsigned char DRIVE_SLEEP = 8;

enum EventText : int
{
	TEXT_SICK = 0x1067,
	TEXT_CROWDED = 0x1068,
	TEXT_HUMAN = 0x107F // the victim of an attack
};

float GetConstant(Types::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

int GetConstant(Types::eIntConstants constant)
{
	return AConstants::GetIntConstant(constant);
}

const ADinoList& GetDinoList()
{
	return *AParkManager::GetDNAManager()->GetDinoList();
}

TVector3 GetPosition(const AUnit& unit)
{
	return const_cast<AUnit&>(unit).GetSteer().GetPosition();
}

float GetWorth(const ADinoInfo& species)
{
	return static_cast<float>(species.GetWorth()) / static_cast<float>(ADinoConstants::DINO_WORTH_MAX);
}

// What some dinosaurs of a class add to a quality.
float GetClassEffect(int count, Types::eFloatConstants max, Types::eFloatConstants fullCount)
{
	return GetConstant(max) * std::min(static_cast<float>(count) / GetConstant(fullCount), 1.0f);
}

TLString GetVictimName(const AUnit& unit)
{
	if (unit.IsHuman())
		return Toshi::TSystem::GetLocale()->Get(TEXT_HUMAN);
	if (unit.IsBuilding())
		return unit.GetTypeInfo()->GetScreenName();
	return unit.GetScreenName();
}

} // namespace

JPOG_DEFINE_CLASS_WITH_VERSION(AEnclosureAnalyser, TObject, 0x30000)

const unsigned int AEnclosureAnalyser::s_ui32Max_UnitsToPerceive = 200;
const float AEnclosureAnalyser::s_fPerceiveRefreshDelay = 8.0f;

AEnclosureAnalyser::AEnclosureAnalyser()
{
	m_oActionListener.Connect(&AUnitManager::GetUnitManager()->GetActionEmitter(), this, OnAUnitActionEvent, 0);
}

AEnclosureAnalyser::~AEnclosureAnalyser()
{
	m_oActionListener.Disconnect();
}

bool AEnclosureAnalyser::Create()
{
	return false;
}

bool AEnclosureAnalyser::Create(AUnit& owner, float radius, float minQuality)
{
	m_fPerceptionRadius = radius;
	m_fMinQualityValue = minQuality;
	m_oQualities.Smooth(1.0f, minQuality);
	SetOwner(&owner);
	return static_cast<bool>(m_pOwner);
}

void AEnclosureAnalyser::SetOwner(AUnit* owner)
{
	m_pOwner = jpog::GetUnitProxy(*owner);
}

AUnit& AEnclosureAnalyser::GetOwner() const
{
	return *m_pOwner->GetUnit();
}

bool AEnclosureAnalyser::Serialise(ASaveData& data)
{
	m_oQualities.Serialise(data);
	data.PutValue("PerceptionRadius", m_fPerceptionRadius);
	for (const unsigned char count : m_aucClassIndividualCount)
		data.PutValue("ClassIndividualCount", static_cast<int>(count));
	data.PutValue("PerceptionRefreshTime", m_fPerceptionRefreshTime);
	data.PutValue("LocalTerrainScore", m_fLocalTerrainScore);
	data.PutValue("m_fMinQualityValue", m_fMinQualityValue);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pOwner);
	data.PutValue("DinoEraCount", m_aiDinoEraCount, ADinoConstants::PERIOD_COUNT);
	data.PutValue("PerceptionDirection", m_vPerceptionDirection);
	data.PutValue("NameModifier", m_iNameModifier);
	data.PutValue("Flags", static_cast<unsigned int>(m_iFlags));
	return true;
}

bool AEnclosureAnalyser::Deserialise(ASaveData& data)
{
	m_oQualities.Deserialise(data);
	data.GetValue("PerceptionRadius", m_fPerceptionRadius);
	for (unsigned char& classCount : m_aucClassIndividualCount)
	{
		int count = 0;
		data.GetValue("ClassIndividualCount", count);
		classCount = static_cast<unsigned char>(count);
	}
	data.GetValue("PerceptionRefreshTime", m_fPerceptionRefreshTime);
	data.GetValue("LocalTerrainScore", m_fLocalTerrainScore);
	data.GetValue("m_fMinQualityValue", m_fMinQualityValue);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pOwner);
	const int version = data.GetClassVersionMajor(m_sClass);
	if (version >= 2)
		data.GetValue("DinoEraCount", m_aiDinoEraCount, ADinoConstants::PERIOD_COUNT);
	if (version >= 3)
	{
		data.GetValue("PerceptionDirection", m_vPerceptionDirection);
		data.GetValue("NameModifier", m_iNameModifier);
		unsigned int flags = static_cast<unsigned int>(m_iFlags);
		data.GetValue("Flags", flags);
		m_iFlags = static_cast<int>(flags);
	}
	else
		SetFlag(FLAG_DIRECTED, false);
	m_fEventTime = 0.0f;
	m_sEvent = TLString();
	m_iEventParts = 0;
	return true;
}

void AEnclosureAnalyser::SetFlag(Flags flag, bool isSet)
{
	m_iFlags = isSet ? m_iFlags | flag : m_iFlags & ~flag;
}

bool AEnclosureAnalyser::GetFlag(Flags flag) const
{
	return (m_iFlags & flag) != 0;
}

float AEnclosureAnalyser::GetPerceptionRadius()
{
	return m_fPerceptionRadius;
}

void AEnclosureAnalyser::SetPerceptionRadius(float radius)
{
	m_fPerceptionRadius = radius;
}

void AEnclosureAnalyser::SetPerceptionDirection(const TVector3& direction)
{
	m_vPerceptionDirection = direction;
	SetFlag(FLAG_DIRECTED, true);
}

bool AEnclosureAnalyser::IsValidDirection(const TVector3& offset) const
{
	return !GetFlag(FLAG_DIRECTED) || m_vPerceptionDirection.DotProduct(offset) > 0.0f;
}

void AEnclosureAnalyser::SetOnlyDetectActiveDinos(bool isOnlyActive)
{
	SetFlag(FLAG_ONLY_ACTIVE, isOnlyActive);
}

void AEnclosureAnalyser::FixQualities(bool isFixed)
{
	SetFlag(FLAG_FIXED, isFixed);
	if (!isFixed)
		return;
	m_fEventTime = 0.0f;
	m_sEvent = TLString();
	m_iEventParts = 0;
	m_oQualities.SetVisibleDinosaurs(0);
}

JPOG_CONST_RESULT unsigned int AEnclosureAnalyser::GetPerceivedDinosaurs() const
{
	return m_oQualities.GetDinoSeenMask();
}

const AHQualities& AEnclosureAnalyser::GetCurrentQualities() const
{
	return m_oQualities;
}

float AEnclosureAnalyser::GetExperienceScore()
{
	const int chosen = m_oQualities.GetSpecialisedQuality();
	if (chosen != -1)
		return m_oQualities.GetValueCapped(chosen);
	return m_oQualities.GetOverallScore();
}

bool AEnclosureAnalyser::DetectedAnyDinosaurs()
{
	return m_oQualities.GetDinoSeenMask() != 0;
}

int AEnclosureAnalyser::GetTotalNumDinosaursDetected()
{
	int total = 0;
	for (const unsigned char count : m_aucClassIndividualCount)
		total += count;
	return total;
}

int AEnclosureAnalyser::GetTotalWorthDinosaursDetected()
{
	// Quirk `enclosure-stars`: the original takes the stars of the first four species for those of the four classes.
	int total = 0;
	for (int i = 0; i < ADinoConstants::DINO_CLASS_COUNT; ++i)
		total += m_aucClassIndividualCount[i] * GetDinoList().GetDinoInfo(i)->GetWorth();
	return total;
}

void AEnclosureAnalyser::GetClassSpeciesCount(int* const counts)
{
	std::fill_n(counts, static_cast<int>(ADinoConstants::DINO_CLASS_COUNT), 0);
	const unsigned int seen = m_oQualities.GetDinoSeenMask();
	const ADinoList& dinos = GetDinoList();
	for (int i = 0; i < dinos.GetNumDinoTypes(); ++i)
		if (seen & 1u << i)
			++counts[dinos.GetDinoInfo(i)->GetDinoClass()];
}

void AEnclosureAnalyser::GetClassIndividualCount(int* const counts)
{
	std::copy(std::begin(m_aucClassIndividualCount), std::end(m_aucClassIndividualCount), counts);
}

int AEnclosureAnalyser::GetClassIndividualCountSingle(int dinoClass)
{
	return m_aucClassIndividualCount[dinoClass];
}

int AEnclosureAnalyser::GetBestDinoScore(unsigned int speciesMask)
{
	const ADinoList& dinos = GetDinoList();
	int best = 0;
	for (int i = 0; i < dinos.GetNumDinoTypes(); ++i)
		if (speciesMask & 1u << i)
			best = std::max(best, static_cast<int>(dinos.GetDinoInfo(i)->GetWorth()));
	return best;
}

bool AEnclosureAnalyser::OnUpdate(float time)
{
	if (GetFlag(FLAG_FIXED))
		return true;
	m_oQualities.Smooth(time, m_fMinQualityValue);
	const float refreshTime = -time + m_fPerceptionRefreshTime;
	if (refreshTime < 0.0f)
	{
		m_fPerceptionRefreshTime = s_fPerceiveRefreshDelay;
		UpdateDinosaurPerception();
		UpdateHabitatFinalLevels();
	}
	else
		m_fPerceptionRefreshTime = refreshTime;

	if (m_fEventTime > 0.0f)
	{
		m_fEventTime = m_fEventTime + -time;
		if (m_fEventTime <= 0.0f)
			ResetEvent();
	}
	return true;
}

void AEnclosureAnalyser::ResetEvent()
{
	GetDefaultEventString(m_sEvent);
	m_iEventParts = 0;
	if (m_sEvent != TLString())
		m_fEventTime = GetConstant(Types::EAEventMessageMinTime);
}

void AEnclosureAnalyser::GetDefaultEventString(TLString& text)
{
	if (m_iSickCount > 0)
		text = Toshi::TSystem::GetLocale()->Get(TEXT_SICK);
	else if (m_fCrowding > GetConstant(Types::DinoCrowdTriggerMessageLevel))
		text = Toshi::TSystem::GetLocale()->Get(TEXT_CROWDED);
	else
		text = TLString();
}

TLString AEnclosureAnalyser::GetLastDinosaurEvent()
{
	if (m_iEventParts > 0)
	{
		PPropertyValue values[NUM_EVENT_VALUES];
		const int count = m_iEventParts - 1;
		for (int i = 0; i < count; ++i)
			values[i].SetTLString(m_asEventValues[i]);
		m_sEvent = ALocale::FormatTags(m_sEventFormat, count, values);
		m_iEventParts = 0;
	}
	return m_sEvent;
}

void AEnclosureAnalyser::UpdateVisitorExperience(AVisitorInterface& visitor, float time) const
{
	AEQualities* seen = visitor.GetDinoExperienceQualities();
	if (seen == nullptr)
		return;
	const unsigned int speciesBefore = seen->GetDinoSeenMask();
	const AExperienceModifiers& modifiers = *visitor.GetDinoExperienceModifiers();
	const float before = seen->GetDinosaurExperience(modifiers);
	seen->ApplyHQExperience(m_oQualities, time);
	const float after = seen->GetDinosaurExperience(modifiers);
	visitor.ChangeVisitorDrive(AVisitorInterface::DRIVE_SATISFACTION,
	                           (-before + after) * GetConstant(Types::VisDDinoExpDSat), AVisitorData::VTHOUGHTS_NONE);
	visitor.SetVisitorDrive(AVisitorInterface::DRIVE_DINO_EXPERIENCE, after, AVisitorData::VTHOUGHTS_NONE);
	const unsigned int species = seen->GetDinoSeenMask();
	if (species != speciesBefore && GetBestDinoScore(speciesBefore) < GetBestDinoScore(species))
		visitor.VisitorSeenNewDinoEffect();
}

void AEnclosureAnalyser::FindPerceivedUnits(AProxUnit*& units, unsigned int& count)
{
	units = AUnitManager::GetUnitManager()->VicinityHashCompare(GetPosition(GetOwner()), m_fPerceptionRadius, count,
	                                                            false, s_ui32Max_UnitsToPerceive, false,
	                                                            AUnitDinosaur::MatchIsLiveDinosaur);
}

AUnitDinosaur* AEnclosureAnalyser::FindDinosaur(const TVector3& direction, float angle, float maxHeightDifference)
{
	const TVector3 position = GetPosition(GetOwner());
	const float minCosine = std::fabs(TMath::Cos(angle));
	AProxUnit* units = nullptr;
	unsigned int count = 0;
	FindPerceivedUnits(units, count);
	jpog::WeightedChoice<int> choice;
	for (unsigned int i = 0; i < count; ++i)
	{
		const AUnit& unit = *units[i].m_pUnit;
		bool isVisible = false;
		if (unit.IsDinosaur() && !unit.IsDying() && !unit.IsUnitDead())
		{
			TVector3 offset = GetPosition(unit);
			offset.Subtract(position);
			offset.Normalise();
			const float cosine = offset.x * direction.x + offset.z * direction.z;
			const float heightDifference = std::fabs(-TMath::Sin(direction.y) + TMath::Sin(offset.y));
			isVisible = cosine >= minCosine && maxHeightDifference >= heightDifference;
		}
		choice.Add(isVisible ? 1 : 0);
	}
	if (choice.GetTotal() == 0)
		return nullptr;
	return static_cast<AUnitDinosaur*>(units[choice.Choose()].m_pUnit);
}

void AEnclosureAnalyser::UpdateDinosaurPerception()
{
	const TVector3 position = GetPosition(GetOwner());
	std::fill(std::begin(m_aucClassIndividualCount), std::end(m_aucClassIndividualCount),
	          static_cast<unsigned char>(0));
	std::fill(std::begin(m_aiDinoEraCount), std::end(m_aiDinoEraCount), 0);
	m_iSickCount = 0;
	m_fCrowding = 0.0f;

	AProxUnit* units = nullptr;
	unsigned int unitCount = 0;
	FindPerceivedUnits(units, unitCount);
	unsigned int seenSpecies = 0;
	int count = 0;
	float maxCrowding = 0.0f;
	float totalCrowding = 0.0f;
	for (unsigned int i = 0; i < unitCount; ++i)
	{
		AUnit& unit = *units[i].m_pUnit;
		if (!unit.IsDinosaur() || unit.IsDying() || unit.IsUnitDead())
			continue;
		TVector3 offset = GetPosition(unit);
		offset.Subtract(position);
		if (offset.Magnitude() > m_fPerceptionRadius || !IsValidDirection(offset))
			continue;
		auto& dinosaur = static_cast<AUnitDinosaur&>(unit);
		if (GetFlag(FLAG_ONLY_ACTIVE) &&
		    (dinosaur.GetCurrentDrive() == DRIVE_SEDATED || dinosaur.GetCurrentDrive() == DRIVE_SLEEP))
			continue;

		if (dinosaur.IsSick())
			++m_iSickCount;
		const float crowding = dinosaur.GetSpeciesCrowding();
		totalCrowding = totalCrowding + crowding;
		if (maxCrowding < crowding)
			maxCrowding = crowding;
		const ADinoInfo& species = *dinosaur.GetDinoInfo();
		++m_aucClassIndividualCount[species.GetDinoClass()];
		const unsigned int bit = 1u << dinosaur.GetDinoIndex();
		if (!(seenSpecies & bit))
			++m_aiDinoEraCount[species.GetPeriod()];
		seenSpecies |= bit;
		++count;
	}
	if (count != 0)
	{
		const float maxWeight = GetConstant(Types::EACrowdMaximumWeight);
		const float averageCrowding = totalCrowding / static_cast<float>(count);
		m_fCrowding = maxCrowding * maxWeight + (-maxWeight + 1.0f) * averageCrowding;
	}
	m_oQualities.SetVisibleDinosaurs(seenSpecies);
	if (m_fEventTime <= 0.0f)
		ResetEvent();
}

void AEnclosureAnalyser::UpdateHabitatFinalLevels()
{
	if (GetFlag(FLAG_FIXED))
		return;
	enum // our names for the classes
	{
		SMALL_HERBIVORES,
		LARGE_HERBIVORES,
		SMALL_CARNIVORES,
		LARGE_CARNIVORES
	};
	const unsigned char* counts = m_aucClassIndividualCount;
	float violent = 0.0f;
	if (counts[SMALL_CARNIVORES] > 0)
		violent = GetClassEffect(counts[SMALL_CARNIVORES], Types::EAViolentFinalSCMax, Types::EAViolentFinalSCPop);
	if (counts[LARGE_CARNIVORES] > 0)
		violent =
		    GetClassEffect(counts[LARGE_CARNIVORES], Types::EAViolentFinalLCMax, Types::EAViolentFinalLCPop) + violent;
	float nonViolent = 0.0f;
	if (counts[SMALL_HERBIVORES] > 0)
		nonViolent =
		    GetClassEffect(counts[SMALL_HERBIVORES], Types::EANonViolentFinalSHMax, Types::EANonViolentFinalSHPop);
	if (counts[LARGE_HERBIVORES] > 0)
		nonViolent =
		    GetClassEffect(counts[LARGE_HERBIVORES], Types::EANonViolentFinalLHMax, Types::EANonViolentFinalLHPop) +
		    nonViolent;
	// Quirk `enclosure-herbivores`: the original also has small herbivores improve this one, and then forgets it.
	float environmental = GetAreaAuthenticity();
	ScaleAuthenticityForSurroundings(environmental);
	environmental = GetConstant(Types::EAEnvironmentalFinalRandom) * jpog::GetGameRandom().GetFloat() + environmental;

	TMath::Clip(violent, 0.0f, 1.0f);
	TMath::Clip(nonViolent, 0.0f, 1.0f);
	TMath::Clip(environmental, 0.0f, 1.0f);
	m_oQualities.SetHabitatFinalLevel(AQualities::QUALITY_VIOLENT, violent);
	m_oQualities.SetHabitatFinalLevel(AQualities::QUALITY_NON_VIOLENT, nonViolent);
	m_oQualities.SetHabitatFinalLevel(AQualities::QUALITY_ENVIRONMENTAL, environmental);
}

float AEnclosureAnalyser::GetAreaAuthenticity()
{
	const int maxSpecies = GetConstant(Types::EAAuthMaxDinoEraCount);
	const auto [fewer, more] = std::minmax(m_aiDinoEraCount[0], m_aiDinoEraCount[1]);
	const float eraScore =
	    (static_cast<float>(std::min(more, maxSpecies)) +
	     -(GetConstant(Types::EAAuthPenaltyWrongEra) * static_cast<float>(std::min(fewer, maxSpecies)))) *
	    GetConstant(Types::EAAuthDinoEraAffect) / static_cast<float>(maxSpecies);
	float authenticity = std::max(eraScore, 0.0f) + GetConstant(Types::EAAuthBaseLevel);

	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const Toshi::THeightField& heights = *terrain.GetHeightField();
	const int halfSize = static_cast<int>(m_fPerceptionRadius) / 2;
	const TVector3 position = GetPosition(GetOwner());
	int minX = static_cast<int>(position.x) - halfSize;
	int maxX = minX + halfSize * 2;
	int minZ = static_cast<int>(position.z) - halfSize;
	int maxZ = minZ + halfSize * 2;
	const int sizeX = static_cast<int>(heights.GetFieldSizeX());
	const int sizeZ = static_cast<int>(heights.GetFieldSizeZ());
	TMath::Clip(minX, 0, sizeX);
	TMath::Clip(maxX, 0, sizeX);
	TMath::Clip(minZ, 0, sizeZ);
	TMath::Clip(maxZ, 0, sizeZ);

	int buildings = 0;
	int fences = 0;
	int roads = 0;
	int water = 0;
	int paleoTrees = 0;
	int modernTrees = 0;
	int hills = 0;
	const int step = static_cast<int>(ASimJPTerrain::s_uiTerrainUIBlockSize);
	const float hillHeight = GetConstant(Types::EAAuthHillHeightForAffect) + jpog::GetWaterHeight();
	for (int x = minX; x < maxX; x += step)
		for (int z = minZ; z < maxZ; z += step)
		{
			const unsigned int content = terrain.GetUIFlags(static_cast<unsigned int>(x), static_cast<unsigned int>(z));
			if (content == ASimJPTerrain::s_uiBuilding || content == ASimJPTerrain::s_uiFreeBuilding ||
			    content >= ASimJPTerrain::s_uiFreeBuildingHighRectBL)
				++buildings;
			else if (content == ASimJPTerrain::s_uiFence)
				++fences;
			else if (content == ASimJPTerrain::s_uiRoad)
				++roads;
			else if (content == ASimJPTerrain::s_uiPaleoTree)
				++paleoTrees;
			else if (content == ASimJPTerrain::s_uiModernTree)
				++modernTrees;
			else if (content == ASimJPTerrain::s_uiWater)
				++water;
			if (hillHeight < heights.GetHeight(static_cast<unsigned int>(x), static_cast<unsigned int>(z)))
				++hills;
		}

	const auto addEffect = [&authenticity](int count, Types::eIntConstants maxCount, Types::eFloatConstants effect)
	{
		const int max = GetConstant(maxCount);
		authenticity =
		    static_cast<float>(std::min(count, max)) * GetConstant(effect) / static_cast<float>(max) + authenticity;
	};
	addEffect(buildings, Types::EAAuthMaxBuildingCount, Types::EAAuthBuildingAffect);
	addEffect(fences, Types::EAAuthMaxFenceCount, Types::EAAuthFenceAffect);
	addEffect(roads, Types::EAAuthMaxRoadCount, Types::EAAuthRoadAffect);
	addEffect(water, Types::EAAuthMaxWaterCount, Types::EAAuthWaterAffect);
	addEffect(paleoTrees, Types::EAAuthMaxPaleoTreeCount, Types::EAAuthPaleoTreeAffect);
	addEffect(modernTrees, Types::EAAuthMaxModernTreeCount, Types::EAAuthModernTreeAffect);
	addEffect(hills, Types::EAAuthMaxHillCount, Types::EAAuthHillAffect);
	TMath::Clip(authenticity, 0.0f, 1.0f);
	return authenticity;
}

void AEnclosureAnalyser::ScaleAuthenticityForSurroundings(float& authenticity) const
{
	const int maxSick = static_cast<int>(GetConstant(Types::EASurroundingSickNumber));
	const float sickPart = static_cast<float>(std::min(m_iSickCount, maxSick)) / static_cast<float>(maxSick);
	authenticity = (-(sickPart * GetConstant(Types::EASurroundingSickWeight)) + 1.0f) * authenticity;
	authenticity = (1.0f + -(GetConstant(Types::EASurroundingCrowdWeight) * m_fCrowding)) * authenticity;
}

bool AEnclosureAnalyser::OnAUnitActionEvent(AEnclosureAnalyser* analyser, AUnitManager*,
                                            AUnitManager::AUnitActionEvent* event)
{
	if (analyser->GetFlag(FLAG_FIXED))
		return true;
	const AUnitDinosaur& unit = static_cast<const AUnitDinosaur&>(*event->m_pUnit);
	const AUnit* target = event->m_pTarget;
	TVector3 offset = GetPosition(unit);
	offset.Subtract(GetPosition(analyser->GetOwner()));
	const float distance = offset.Magnitude();
	const float radius = analyser->m_fPerceptionRadius;
	if (radius < distance || !analyser->IsValidDirection(offset))
		return true;

	const ADinoInfo* species = unit.GetDinoInfo();
	float worth = GetWorth(*species);
	if (target != nullptr && target->IsDinosaur())
	{
		const ADinoInfo* targetSpecies = static_cast<const AUnitDinosaur*>(target)->GetDinoInfo();
		if (targetSpecies != species)
			worth = GetWorth(*targetSpecies) * GetConstant(Types::EAEventSecondDinoStarWeight) + worth;
	}
	if (unit.IsSick())
		worth = worth * GetConstant(Types::EASickDinoModifier);
	const float part = distance / radius;
	const float proximity = -(part * part) + 1.0f;
	for (int i = 0; i < AQualities::QUALITY_COUNT; ++i)
	{
		const auto type = static_cast<AQualities::QualityTypes>(i);
		analyser->m_oQualities.ApplyHabitatEffect(type, analyser->GetActionMagnitude(*event, type, proximity) * worth,
		                                          GetConstant(Types::EAEventBaseWeight));
	}

	// Shorter if there is something else to say afterwards.
	TLString defaultText;
	analyser->GetDefaultEventString(defaultText);
	const float minTime = GetConstant(Types::EAEventMessageMinTime);
	const float time = defaultText != TLString() ? minTime : GetConstant(Types::EAEventMessageMaxTime);
	if (analyser->m_fEventTime > -minTime + time)
		return true;
	analyser->m_fEventTime = time;
	analyser->m_sEventFormat =
	    Toshi::TSystem::GetLocale()->Get(AActionValues::GetActionValues().GetMessageId(event->m_eAction));
	analyser->m_asEventValues[0] = unit.GetScreenName();
	if (target != nullptr)
		analyser->m_asEventValues[1] = GetVictimName(*target);
	analyser->m_iEventParts = target != nullptr ? 3 : 2;
	return true;
}

float AEnclosureAnalyser::GetActionMagnitude(const AUnitManager::AUnitActionEvent& event, AQualities::QualityTypes type,
                                             float proximity) const
{
	AActionValues& values = AActionValues::GetActionValues();
	const float value = values.GetValue(event.m_eAction, type);
	if (type >= AQualities::QUALITY_COUNT)
		return value;
	const bool isMinor = values.GetStyle(event.m_eAction) == AActionValues::ACTION_STYLE_1;
	const auto* unit = static_cast<const AUnitDinosaur*>(event.m_pUnit);
	float magnitude = GetVisibility(event) * value * proximity;
	switch (type)
	{
	case AQualities::QUALITY_VIOLENT:
		magnitude = magnitude * (GetEventUnitSize(event) * 0.25f + 0.75f);
		if (isMinor && !unit->IsCarnivore())
			magnitude = magnitude * GetConstant(Types::EAOtherMinimizedTrait);
		return magnitude;
	case AQualities::QUALITY_NON_VIOLENT:
		if (isMinor && unit->IsCarnivore())
			magnitude = magnitude * GetConstant(Types::EAOtherMinimizedTrait);
		return magnitude;
	default:
		break;
	}

	// It looks natural if the species belong together.
	const AUnit* target = event.m_pTarget;
	if (unit != nullptr && target != nullptr && target->GetUnitFlagID() != unit->GetUnitFlagID())
	{
		if (unit->IsPlaymate(target->GetUnitFlagID()) || target->IsPreferredPrey(unit->GetUnitFlagID()))
			magnitude = magnitude * GetConstant(Types::EAAuthModifierPreferredDino);
		else if (!target->IsDinosaur())
			magnitude = 0.0f;
		else if (static_cast<const AUnitDinosaur*>(target)->GetDinoInfo()->GetPeriod() ==
		         unit->GetDinoInfo()->GetPeriod())
			magnitude = magnitude * GetConstant(Types::EAAuthModifierNotPreferredDinoSameEra);
		else
			magnitude = magnitude * GetConstant(Types::EAAuthModifierNotPreferredDinoDiffEra);
	}
	ScaleAuthenticityForSurroundings(magnitude);
	return magnitude;
}

float AEnclosureAnalyser::GetProximity(const AUnitManager::AUnitActionEvent& event) const
{
	if (event.m_pUnit == nullptr)
		return 0.0f;
	TVector3 offset = GetPosition(GetOwner());
	offset.Subtract(GetPosition(*event.m_pUnit));
	return -(offset.Magnitude() / m_fPerceptionRadius) + 1.0f;
}

float AEnclosureAnalyser::GetEventUnitSize(const AUnitManager::AUnitActionEvent& event) const
{
	float size = 0.0f;
	if (event.m_pUnit == nullptr ||
	    !event.m_pUnit->GetTypeInfo()->GetUnitAttribute(size, "PInput_Size", "PerceptionInputs"))
		return 0.0f;
	return size;
}

float AEnclosureAnalyser::GetVisibility(const AUnitManager::AUnitActionEvent&) const
{
	return 1.0f;
}
