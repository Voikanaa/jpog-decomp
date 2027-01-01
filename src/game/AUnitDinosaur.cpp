#include "game/AUnitDinosaur.h"

#include "game/AAccessor.h"
#include "game/AAnimatableObject.h"
#include "game/AConstants.h"
#include "game/ACreatureSteer.h"
#include "game/ADNAManager.h"
#include "game/ADinoList.h"
#include "game/ADinoPerception.h"
#include "game/ADrive.h"
#include "game/AMiniGameState.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitTerritory.h"
#include "game/AUnitTraits.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TVector3;
using Types = AConstantTypes;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AUnitDinosaur, AActiveUnit, 0x20001)
JPOG_DEFINE_CREATE_FUNCTIONS(AUnitDinosaur)

namespace
{

constexpr int CHEAT_BLENDED_MATERIAL = 16;
constexpr float MUSTER_RANGE = 30.0f;

} // namespace

const float AUnitDinosaur::ms_fFixedStartingAge = 300.0f;
const float AUnitDinosaur::ms_fInitialSizeRatio = 0.6f;
const float AUnitDinosaur::ms_fJuvenileAge = 0.001f * 300.0f;
const float AUnitDinosaur::ms_fYoungAdultAge = 0.001f * 300.0f;
const float AUnitDinosaur::ms_fMatureAdultAge = 0.001f * 300.0f;

const char* AUnitDinosaur::m_szKillCause[KILL_CAUSE_COUNT] = {
    "none", "natural", "retired", "dino", "disease", "electric", "malnutrition", "disaster", "stress"};

AUnitDinosaur::AUnitDinosaur()
    : m_fMaxSize(0.0f), m_iDNALevel(0), m_iDinoIndex(-1), m_uiCountIdentifier(0), m_eAgeCategory(AGE_JUVENILE),
      m_fWalkSpeed(1.0f), m_fRunSpeed(1.0f), m_uiDinoFlags(0), m_uiDisease(0), m_fSeverity(0.0f), m_afVaccineEndTimes{},
      m_fExpScore(0.0f), m_iKills(0), m_uiKillCause(KILL_CAUSE_NONE), m_iMusterPriority(0), m_fHealthFlashTime(0.0f),
      m_fHealAmount(0.0f), m_uiSerum(0), m_fSerumEndTime(0.0f), m_fRampageTime(0.0f), m_fInvMaxRampageTime(1.0f),
      m_uiTreeMagnitude(0)
{
}

AUnitDinosaur::~AUnitDinosaur() = default;

// Creation

bool AUnitDinosaur::OnCreate()
{
	m_oSteerTraits = *m_pTypeInfo->GetSteerTraits();
	const bool isCreated = AActiveUnit::OnCreate();
	ADinoList& dinosaurs = *AParkManager::GetDNAManager()->GetDinoList();
	m_iDinoIndex = std::max(dinosaurs.FindDinosaur(m_pTypeInfo->GetTypeName()), 0);

	m_pActivePerception = new ADinoPerception();
	m_pTerritory = new AUnitTerritory();
	m_pDriveManager = new ADriveManager();
	m_pDriveManager->Create(*this);
	m_fWalkSpeed = GetAnimatableObject()->GetWalkAnimSpeed();
	m_fRunSpeed = GetAnimatableObject()->GetRunAnimSpeed();

	dinosaurs.HaveCreatedDinosaur(m_iDinoIndex);
	SetDinoFlag(DINO_COUNTED, true);
	m_iDNALevel = GetDinoInfo()->GetDNALevel();
	m_afVars[VAR_AGE] = GetDinoInfo()->GetIncubationPeriod(false);
	SetAgeCategory();
	OnAgeChange(static_cast<EDINOAGECATEGORY>(1), m_eAgeCategory);
	m_fMaxSize = 1.0f;

	const AResearchItem* lethalGene =
	    AParkManager::GetResearchManager()->FindItemByName(Toshi::TSystem::GetCStringPool()->Get("HatcheryLethalGene"));
	if (lethalGene && lethalGene->GetStatus() == AResearchManager::RESEARCH_DONE)
		SetDinoFlag(DINO_LETHAL_GENE_AVAILABLE, true);

	float huntLevel = 1.0f;
	if (HasFlags(STATE_ENRAGED))
	{
		m_afVars[VAR_FOOD_ENERGY] = 1.0f;
		huntLevel = AConstants::GetFloatConstant(Types::DinoInitialHuntLevel);
	}
	m_afVars[VAR_HUNT] = IsCarnivore() ? (2.0f * m_afTraits[TRAIT_PREDATOR_NEED]) * huntLevel : huntLevel;
	SetCreatureSteerTraits();
	SetDNAModData(true);
	UpdateDinoSize();
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_DINO_POPULATION, 1.0f);
	m_uiTreeMagnitude = 0xFF;
	if (jpog::IsCheatActive(CHEAT_BLENDED_MATERIAL))
		GetAnimatableObject()->SetMaterialBlend(1, -1, -1, -1);
	return isCreated;
}

void AUnitDinosaur::OnDestroy()
{
	if (HasDinoFlag(DINO_COUNTED))
		RemoveFromStatistics();
	AActiveUnit::OnDestroy();
}

void AUnitDinosaur::RemoveFromStatistics()
{
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_DINO_POPULATION, -1.0f);
	AParkManager::GetDNAManager()->GetDinoList()->HaveDestroyedDinosaur(this);
	SetDinoFlag(DINO_COUNTED, false);
}

TClass& AUnitDinosaur::GetSteerClass() const
{
	return ACreatureSteer::m_sClass;
}

void AUnitDinosaur::SetAnimBreakpoints()
{
}

// Saving

bool AUnitDinosaur::Serialise(ASaveData& data)
{
	AActiveUnit::Serialise(data);
	data.StartSubSection("Dinos");
	data.PutValue("MaxSize", m_fMaxSize);
	data.PutValue("DNALevel", m_iDNALevel);
	data.PutValue("AgeCat", static_cast<unsigned int>(m_eAgeCategory));
	data.PutValue("Disease", m_uiDisease);
	data.PutValue("Severity", m_fSeverity);
	data.PutValue("NumVaccines", static_cast<int>(DISEASE_COUNT));
	for (const float endTime : m_afVaccineEndTimes)
		data.PutValue("VaccineEndTime", endTime);
	data.PutValue("ExpScore", m_fExpScore);
	data.PutValue("Kills", m_iKills);
	data.PutValue("KillCause", m_uiKillCause);
	data.PutValue("Serum", m_uiSerum);
	data.PutValue("SerumEndTime", m_fSerumEndTime);
	jpog::SerialiseMod(m_oDNAMod, data);
	SetDinoFlag(DINO_STUCK, false);
	data.PutValue("DinoFlags", m_uiDinoFlags);
	data.EndSubSection("Dinos");
	return true;
}

bool AUnitDinosaur::Deserialise(ASaveData& data)
{
	const unsigned short version = data.GetClassVersionMajor(m_sClass);
	AActiveUnit::Deserialise(data);
	data.StartSubSection("Dinos");
	data.GetValue("MaxSize", m_fMaxSize);
	data.GetValue("DNALevel", m_iDNALevel);
	unsigned int ageCategory = m_eAgeCategory;
	data.GetValue("AgeCat", ageCategory);
	m_eAgeCategory = static_cast<EDINOAGECATEGORY>(ageCategory);
	data.GetValue("Disease", m_uiDisease);
	data.GetValue("Severity", m_fSeverity);
	int numVaccines = DISEASE_COUNT;
	data.GetValue("NumVaccines", numVaccines); // not used
	for (float& endTime : m_afVaccineEndTimes)
		data.GetValue("VaccineEndTime", endTime);
	data.GetValue("ExpScore", m_fExpScore);
	data.GetValue("Kills", m_iKills);
	if (version == 0)
		m_uiKillCause = KILL_CAUSE_NONE;
	else
		data.GetValue("KillCause", m_uiKillCause);
	data.GetValue("Serum", m_uiSerum);
	data.GetValue("SerumEndTime", m_fSerumEndTime);
	jpog::DeserialiseMod(m_oDNAMod, data);

	// OnCreate has counted it as alive.
	ADinoList& dinosaurs = *AParkManager::GetDNAManager()->GetDinoList();
	if (version < 2)
	{
		if (GetVar(VAR_HEALTH) <= 0.0f)
		{
			SetDinoFlag(DINO_COUNTED, false);
			dinosaurs.HaveDestroyedDinosaur(this);
		}
	}
	else
	{
		data.GetValue("DinoFlags", m_uiDinoFlags);
		if (!HasDinoFlag(DINO_COUNTED))
			dinosaurs.HaveDestroyedDinosaur(this);
	}
	data.EndSubSection("Dinos");
	LoadBaseDriveRates();
	SetDNAModData(false);
	OnAgeChange(static_cast<EDINOAGECATEGORY>(0), m_eAgeCategory);
	UpdateDinoSize();
	return true;
}

// Age and size

void AUnitDinosaur::UpdateAge(float time)
{
	m_afVars[VAR_AGE] = time + m_afVars[VAR_AGE];
	if (m_afVars[VAR_AGE] >= GetLifespan())
	{
		if (m_afVars[VAR_HEALTH] > 0.0f)
			m_afVars[VAR_HEALTH] =
			    -(AConstants::GetFloatConstant(Types::DinoOldAgeHealthLeech) * time) + m_afVars[VAR_HEALTH];
		if (IsUnitDead())
			SetKillCause(KILL_CAUSE_NATURAL);
		return;
	}

	const EDINOAGECATEGORY category = m_eAgeCategory;
	float end; // of the category
	if (category == AGE_JUVENILE)
		end = ms_fJuvenileAge;
	else if (category == AGE_YOUNG_ADULT)
		end = ms_fYoungAdultAge;
	else if (category == AGE_MATURE_ADULT)
		end = ms_fMatureAdultAge;
	else
		return;
	if (GetAgeInYears() >= end)
	{
		SetAgeCategory();
		OnAgeChange(category, m_eAgeCategory);
	}
	UpdateDinoSize();
}

void AUnitDinosaur::SetAgeCategory()
{
	const float age = GetAgeInYears();
	if (age < ms_fJuvenileAge)
		m_eAgeCategory = AGE_JUVENILE;
	else if (age < ms_fYoungAdultAge)
		m_eAgeCategory = AGE_YOUNG_ADULT;
	else if (age < ms_fMatureAdultAge)
		m_eAgeCategory = AGE_MATURE_ADULT;
	else
		m_eAgeCategory = AGE_OLD_ADULT;
}

void AUnitDinosaur::UpdateDinoSize()
{
}

void AUnitDinosaur::OnAgeChange(EDINOAGECATEGORY, EDINOAGECATEGORY)
{
}

float AUnitDinosaur::GetAgeInYears() const
{
	return m_afVars[VAR_AGE] * AParkManager::OO_GAMEYEARS_TO_ACTUALSECONDS;
}

float AUnitDinosaur::GetLifespan()
{
	return GetDinoInfo()->GetLifeSpan(m_iDNALevel);
}

void AUnitDinosaur::SetSize(float size)
{
	AAnimatableObject& object = *GetAnimatableObject();
	object.SetModelSize(size);
	object.SetWalkAnimSpeed(m_fWalkSpeed / size);
	object.SetRunAnimSpeed(m_fRunSpeed / size);
}

void AUnitDinosaur::SetSizeDeltaIncr(float delta, float max)
{
	AAnimatableObject& object = *GetAnimatableObject();
	object.SetModelSizeDeltaIncr(delta, max);
	object.SetWalkAnimSpeed(m_fWalkSpeed / object.GetModelSize());
	object.SetRunAnimSpeed(m_fRunSpeed / object.GetModelSize());
}

void AUnitDinosaur::SetSizeDeltaDecr(float delta, float min)
{
	AAnimatableObject& object = *GetAnimatableObject();
	object.SetModelSizeDeltaDecr(delta, min);
	object.SetWalkAnimSpeed(m_fWalkSpeed / object.GetModelSize());
	object.SetRunAnimSpeed(m_fRunSpeed / object.GetModelSize());
}

float AUnitDinosaur::GetDinosaurSize() const
{
	AAnimatableObject* object = GetAnimatableObject();
	return object ? object->GetModelSize() * m_afTraits[TRAIT_SIZE] : 0.0f;
}

const Toshi::TSphere& AUnitDinosaur::GetBoundingSphere() const
{
	constexpr int SIZE_GROUP_LARGE = 1;
	if (GetDinoInfo()->GetSizeGroup() == SIZE_GROUP_LARGE)
		return AVisibleUnit::GetBoundingSphere();
	AUnit* self = const_cast<AUnitDinosaur*>(this);
	TVector3 centre;
	AMiniGameState::GetUnitCollisionCentre(self, centre);
	m_oBoundingSphere = Toshi::TSphere(centre, AMiniGameState::GetUnitCollisionRadius(self));
	return m_oBoundingSphere;
}

void AUnitDinosaur::EnableShadow(bool isEnabled)
{
	MoveUnderSceneGraphNode(GetSceneGraphNode(isEnabled ? SHADOW_ON : SHADOW_OFF));
}

// Genes

float AUnitDinosaur::GetGeneRatio(float value, float base, float scale, float down, float up)
{
	const float change = std::clamp((value - base) * scale, -1.0f, 1.0f);
	return 1.0f + change * (change < 0.0f ? down : up);
}

void AUnitDinosaur::SetDNAModData(bool isNew)
{
	const ADinoInfo& info = *GetDinoInfo();
	if (isNew)
		m_oDNAMod = info.GetDNAMod();
	const float walkScale = LoadBaseWalkSpeedScale();
	const float runScale = LoadBaseRunSpeedScale();
	const auto getRatio = [this, &info](AGeneticMod::Gene gene, float down, float up)
	{
		return GetGeneRatio(static_cast<float>(m_oDNAMod.m_aGenes[gene]),
		                    static_cast<float>(info.GetDefaultDNAMod().m_aGenes[gene]), 1.0f / 4.0f, down, up);
	};

	const float maxSpeed = m_pTypeInfo->GetSteerTraits()->m_fMaxSpeed;
	m_oSteerTraits.m_fMaxSpeed = getRatio(AGeneticMod::GENE_SPEED, 0.5f, 1.0f) * maxSpeed;
	m_fWalkSpeed = m_oSteerTraits.m_fMaxSpeed * (walkScale / maxSpeed);
	GetAnimatableObject()->SetWalkAnimSpeed(m_fWalkSpeed);
	m_fRunSpeed = (runScale / maxSpeed) * m_oSteerTraits.m_fMaxSpeed;
	GetAnimatableObject()->SetRunAnimSpeed(m_fRunSpeed);

	float& tiredness = m_afDriveRates[VAR_SLEEPYNESS];
	tiredness = tiredness / getRatio(AGeneticMod::GENE_ENERGY, 0.875f, 2.0f);
	float& hunger = m_afDriveRates[VAR_FOOD_ENERGY];
	hunger = getRatio(AGeneticMod::GENE_APPETITE, 0.5f, 1.0f) * hunger;
	// The original also calculates the ratio of the aggression, but doesn't use it.
	if (m_oDNAMod.m_aGenes[AGeneticMod::GENE_AGGRESSION] < 0)
	{
		SetFlags(STATE_ENRAGED, false);
		m_afVars[VAR_STRESS] = 0.0f;
	}
}

const AGeneticMod& AUnitDinosaur::GetDNAMod() const
{
	return m_oDNAMod;
}

bool AUnitDinosaur::HasLethalGene() const
{
	return m_oDNAMod.m_aGenes[AGeneticMod::GENE_LETHAL] > 0;
}

// The species

const ADinoInfo* AUnitDinosaur::GetDinoInfo() const
{
	return AParkManager::GetDNAManager()->GetDinoList()->GetDinoInfo(m_iDinoIndex);
}

int AUnitDinosaur::GetDinoIndex()
{
	return m_iDinoIndex;
}

bool AUnitDinosaur::IsCarnivore() const
{
	constexpr int FOOD_GROUP_CARNIVORE = 1;
	return GetDinoInfo()->GetFoodGroup() == FOOD_GROUP_CARNIVORE;
}

bool AUnitDinosaur::IsProperDinosaur() const
{
	return !GetDinoInfo()->IsSpecial();
}

bool AUnitDinosaur::DoesHaveUnitCountIdentifier()
{
	return true;
}

void AUnitDinosaur::SetUnitCountIdentifier(unsigned int identifier)
{
	m_uiCountIdentifier = identifier;
}

unsigned int AUnitDinosaur::GetUnitCountIdentifier()
{
	return m_uiCountIdentifier;
}

int AUnitDinosaur::GetTraitIndex(const TCString& name)
{
	constexpr int NUM_DINO_TRAITS = 18;
	for (int i = 0; i < NUM_DINO_TRAITS; ++i)
		if (name.CompareNoCase(AUnitTraits::GetTraitStringDirect(ETRAIT_DINO, i), -1) == 0)
			return i; // quirk `unit-traits-base`: without the traits of the base classes
	return AActiveUnit::GetTraitIndex(name);
}

int AUnitDinosaur::GetNumTraits() const
{
	return TRAIT_HUNGER_THIRST_STRESS + 1;
}

// Movement

const ASteerTraits* AUnitDinosaur::GetUnitSteerTraits()
{
	return &m_oSteerTraits;
}

void AUnitDinosaur::SetMass(float mass)
{
	m_oSteerTraits.m_fMass = mass;
}

void AUnitDinosaur::SetRadius(float radius)
{
	m_oSteerTraits.m_fRadius = radius;
}

AParam AUnitDinosaur::SetMusterSteering(const AParams& params)
{
	if (params.GetParam(0).GetBool())
	{
		m_oSteerTraits.m_fAcceleration = 0.6f;
		m_oSteerTraits.m_fDeceleration = 1.0f;
		m_oSteerTraits.m_fMaxTurnRate = 5.0f;
	}
	else
	{
		const ASteerTraits& traits = *m_pTypeInfo->GetSteerTraits();
		m_oSteerTraits.m_fAcceleration = traits.m_fAcceleration;
		m_oSteerTraits.m_fDeceleration = traits.m_fDeceleration;
		m_oSteerTraits.m_fMaxTurnRate = traits.m_fMaxTurnRate;
	}
	return AParam();
}

float AUnitDinosaur::GetMusterRange()
{
	return MUSTER_RANGE;
}

void AUnitDinosaur::MusterUnit(const TVector3& position, const AUnit& unit, EMUSTERPRIORITY priority)
{
	if (HasMusterTarget() && priority < m_iMusterPriority)
		return;
	m_vMusterDirection = position;
	m_iMusterPriority = priority;
	m_pMusterTarget = jpog::GetUnitProxy(unit);
}

void AUnitDinosaur::SetStuckFlag(bool isStuck)
{
	SetDinoFlag(DINO_STUCK, isStuck);
}

bool AUnitDinosaur::GetStuckFlag() const
{
	return HasDinoFlag(DINO_STUCK);
}

void AUnitDinosaur::SetTreeUpdateNeeded(bool isNeeded)
{
	SetDinoFlag(DINO_TREE_UPDATE_QUEUED, isNeeded);
}

bool AUnitDinosaur::IsTreeUpdateQueued()
{
	return HasDinoFlag(DINO_TREE_UPDATE_QUEUED);
}

void AUnitDinosaur::SetSurroungTreeMag(float magnitude)
{
	m_uiTreeMagnitude = static_cast<unsigned char>(static_cast<int>(magnitude * 255.0f));
}

float AUnitDinosaur::GetSpeciesCrowding() const
{
	return m_pActivePerception->GetSpeciesCrowding(*this);
}

// Filters for the unit manager

bool AUnitDinosaur::MatchIsDinosaur(AUnit* unit)
{
	return unit->IsDinosaur();
}

bool AUnitDinosaur::MatchIsLiveDinosaur(AUnit* unit)
{
	return unit->IsDinosaur() && !unit->IsUnitDead();
}

bool AUnitDinosaur::MatchIsLiveHerbivoreDinosaur(AUnit* unit)
{
	return MatchIsLiveDinosaur(unit) && !static_cast<AUnitDinosaur*>(unit)->IsCarnivore();
}

bool AUnitDinosaur::MatchIsLiveCarnivoreDinosaur(AUnit* unit)
{
	return MatchIsLiveDinosaur(unit) && static_cast<AUnitDinosaur*>(unit)->IsCarnivore();
}

bool AUnitDinosaur::MatchIsLiveSickDinosaur(AUnit* unit)
{
	return MatchIsLiveDinosaur(unit) && unit->IsSick();
}

bool AUnitDinosaur::MatchIsLiveSickHerbivoreDinosaur(AUnit* unit)
{
	return MatchIsLiveHerbivoreDinosaur(unit) && unit->IsSick();
}

bool AUnitDinosaur::MatchIsLiveSickCarnivoreDinosaur(AUnit* unit)
{
	return MatchIsLiveCarnivoreDinosaur(unit) && unit->IsSick();
}

bool AUnitDinosaur::MatchIsLiveEnragedDinosaur(AUnit* unit)
{
	if (!MatchIsLiveDinosaur(unit))
		return false;
	const AUnitDinosaur& dinosaur = *static_cast<AUnitDinosaur*>(unit);
	return dinosaur.IsEnraged() && !dinosaur.IsComatose();
}

bool AUnitDinosaur::MatchIsLiveEnragedHerbivoreDinosaur(AUnit* unit)
{
	return MatchIsLiveEnragedDinosaur(unit) && !static_cast<AUnitDinosaur*>(unit)->IsCarnivore();
}

bool AUnitDinosaur::MatchIsLiveEnragedCarnivoreDinosaur(AUnit* unit)
{
	return MatchIsLiveEnragedDinosaur(unit) && static_cast<AUnitDinosaur*>(unit)->IsCarnivore();
}
