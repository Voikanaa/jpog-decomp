#include "game/AUnitFood.h"

#include "game/ACreatureSteer.h"
#include "game/ADinoPerception.h"
#include "game/ADrive.h"
#include "game/ADynamicsSteer.h"
#include "game/AFoodDispComp.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AUnitTerritory.h"
#include "game/AUnitTraits.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(AUnitFood, AActiveUnit, 0x30000)

AUnitOrders* AUnitFood::ms_poUnitOrders;
const float AUnitFood::scm_fHealthLeech = 0.4f;

namespace
{

constexpr int NUM_DINO_TRAITS = 18;
constexpr int LOD_DORMANT = 2;
constexpr float KILL_DAMAGE = -1.0f; // all of its health
constexpr int HURT_TOO_MANY = 7;     // a type of AUnit::HurtUnit
constexpr float FENCE_LEECH = 10.0f;
constexpr float PARTIAL_LEECH = 3.0f;

// How fast it dies where it can't be reached.
float GetLeech(unsigned int content, float leech)
{
	if (content == ASimJPTerrain::s_uiFence || content == ASimJPTerrain::s_uiBuilding)
		return leech * FENCE_LEECH;
	if (content == ASimJPTerrain::s_uiPartialObstructedBuilding)
		return leech * PARTIAL_LEECH;
	if (content != ASimJPTerrain::s_uiFreeBuilding && content < ASimJPTerrain::s_uiFreeBuildingHighRectBL)
		return leech;
	return leech + leech;
}

} // namespace

AUnitFood::AUnitFood() = default;

AUnitFood::~AUnitFood() = default;

AUnitOrders* AUnitFood::GetOrders()
{
	return StaticGetOrders();
}

AUnitOrders* AUnitFood::StaticGetOrders()
{
	if (!ms_poUnitOrders)
	{
		ms_poUnitOrders = new AUnitOrders(*AUnit::StaticGetOrders());
		InsertOrders();
	}
	return ms_poUnitOrders;
}

void AUnitFood::InsertOrders()
{
}

int AUnitFood::GetTraitIndex(const Toshi::TCString& name)
{
	for (int i = 0; i < NUM_DINO_TRAITS; ++i)
		if (name.CompareNoCase(AUnitTraits::GetTraitStringDirect(ETRAIT_DINO, i), -1) == 0)
			return i; // quirk `unit-traits-base`: without the traits of the base classes
	return AActiveUnit::GetTraitIndex(name);
}

int AUnitFood::GetNumTraits() const
{
	return TRAIT_HUNGER_THIRST_STRESS + 1;
}

bool AUnitFood::Serialise(ASaveData& data)
{
	const bool isDone = AActiveUnit::Serialise(data);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pDispenser);
	return isDone;
}

bool AUnitFood::Deserialise(ASaveData& data)
{
	const unsigned int version = data.GetClassVersionMajor(m_sClass);
	// Bales were once like animals, so older games also have these for them.
	const bool isOldBale = version < 3 && Toshi::TSystem::StringCompare(GetClass().GetName(), "AUnitFoodBale", -1) == 0;
	if (isOldBale)
	{
		m_pDriveManager = new ADriveManager;
		m_pDriveManager->Create(*this);
		m_pActivePerception = new ADinoPerception;
		m_pTerritory = new AUnitTerritory;
	}
	const bool isDone = AActiveUnit::Deserialise(data);
	if (version > 1)
		AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pDispenser);
	if (isOldBale)
	{
		delete m_pDriveManager;
		delete m_pActivePerception;
		delete m_pTerritory;
		m_pDriveManager = nullptr;
		m_pActivePerception = nullptr;
		m_pTerritory = nullptr;
	}
	return isDone;
}

bool AUnitFood::OnCreate()
{
	return AActiveUnit::OnCreate();
}

void AUnitFood::OnDestroy()
{
	if (AUnit* dispenser = GetUnitFromProxy(m_pDispenser))
		static_cast<AFoodDispComp*>(static_cast<AVisibleUnit*>(dispenser)->GetComponent(AFoodDispComp::m_sClass))
		    ->SpawnedUnitHasDied();
	AActiveUnit::OnDestroy();
}

TClass& AUnitFood::GetSteerClass() const
{
	return ACreatureSteer::m_sClass;
}

void AUnitFood::Imp_UpdateControl(float time)
{
	if (static_cast<int>(GetSimLOD()) != LOD_DORMANT && !IsUnitDead())
	{
		TVector3 position;
		m_pSteer->GetPosition(position);
		const unsigned int content =
		    AParkManager::GetTerrain()->GetFlags(static_cast<unsigned int>(TMath::RoundToInt(position.x)),
		                                         static_cast<unsigned int>(TMath::RoundToInt(position.z)));
		SetTrait(TRAIT_HEALTH, GetTrait(TRAIT_HEALTH) - GetLeech(content, scm_fHealthLeech * m_fDeltaTime));
		m_afVars[VAR_FOOD_ENERGY] = TMath::DecrMinf(m_afVars[VAR_FOOD_ENERGY], m_fDeltaTime * m_afDriveRates[0], 0.0f);
	}
	AActiveUnit::Imp_UpdateControl(time);
}

// A tumbling one that lies still starts again, from the new height.
void AUnitFood::RefreshObject()
{
	if (IsDying() || !m_pSteer->IsA(ADynamicsSteer::m_sClass) || !static_cast<ADynamicsSteer*>(m_pSteer)->IsAtRest())
		return;
	const TVector3 stop(0.0f, 0.0f, 0.0f);
	m_pSteer->SetVelocity(stop);
	TVector3 position = m_pSteer->GetPosition();
	AParkManager::GetTerrain()->SafeGetHeight(position);
	static_cast<ASteer*>(m_pSteer)->SetPosition(position);
}

void AUnitFood::SetDispenserOwner(AUnit* dispenser)
{
	m_pDispenser = jpog::GetUnitProxy(*dispenser);
}

void AUnitFood::DestroyOldestUnits(const TClass& type, int count, bool isAtOnce)
{
	AUnitManager& manager = *AUnitManager::GetUnitManager();
	const Toshi::TNodeList<AUnit>& units = manager.GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!type.IsExactly(unit->GetClass()) || (!unit->IsDying() && unit->GetCurrentlyInsideBuilding() != nullptr))
			continue;
		--count;
		if (!unit->IsDying())
		{
			if (isAtOnce)
				manager.DestroyUnit(unit);
			else if (!unit->IsUnitDead())
				unit->HurtUnit(KILL_DAMAGE, static_cast<UnitHurtType>(HURT_TOO_MANY), nullptr);
		}
		if (count == 0)
			return;
	}
}
