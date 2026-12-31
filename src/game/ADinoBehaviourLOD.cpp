#include "game/ADinoBehaviourLOD.h"

#include "game/AActiveUnit.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ADinoBehaviourLOD, ABehavoirSimLOD)

namespace
{

enum Drive
{
	DRIVE_HUNGER = 5,
	DRIVE_THIRST = 6,
	DRIVE_DEFECATE = 7,
	DRIVE_SLEEP = 8,
	DRIVE_EXHAUSTION = 9,
	DRIVE_TERRITORY = 0xA,
	DRIVE_FLEE = 0xB,
	DRIVE_DEFEND = 0xC,
	DRIVE_PLAY = 0xD,
	DRIVE_COMMUNICATE = 0xE,
	DRIVE_MATE = 0xF,
	DRIVE_DIRECTIVE_A = 0x12,
	DRIVE_DIRECTIVE_B = 0x13
};

constexpr float RATE = 0.01f; // per second
constexpr float EATING_RATE = 0.1f;

// Changes one of the unit's variables, which stays from 0 to 1.
void AddToVar(AActiveUnit& unit, unsigned int index, float change)
{
	float value = unit.GetVar(index) + change;
	TMath::Clip(value, 0.0f, 1.0f);
	unit.SetVar(index, value);
}

} // namespace

ADinoBehaviourLOD::ADinoBehaviourLOD()
{
}

ADinoBehaviourLOD::~ADinoBehaviourLOD() = default;

void ADinoBehaviourLOD::UpdateBehaviour(AActiveUnit* unit, ADrivesEnumeration::DRIVES_ENUMERATION drive, float time)
{
	m_fTime = time;
	UpdateGeneral(unit);
	switch (static_cast<int>(drive))
	{
	case DRIVE_HUNGER:
		UpdateHunger(unit);
		break;
	case DRIVE_THIRST:
		UpdateThirst(unit);
		break;
	case DRIVE_DEFECATE:
		UpdateDefecate(unit);
		break;
	case DRIVE_SLEEP:
		UpdateSleep(unit);
		break;
	case DRIVE_EXHAUSTION:
		UpdateExhaustion(unit);
		break;
	case DRIVE_TERRITORY:
		UpdateTerritory(unit);
		break;
	case DRIVE_FLEE:
		UpdateFlee(unit);
		break;
	case DRIVE_DEFEND:
		UpdateDefend(unit);
		break;
	case DRIVE_PLAY:
		UpdatePlay(unit);
		break;
	case DRIVE_COMMUNICATE:
		UpdateCommunicate(unit);
		break;
	case DRIVE_MATE:
		UpdateMate(unit);
		break;
	case DRIVE_DIRECTIVE_A:
	case DRIVE_DIRECTIVE_B:
		UpdateDirective(unit);
		break;
	default:
		break;
	}
}

void ADinoBehaviourLOD::UpdateGeneral(AActiveUnit* unit)
{
	AddToVar(*unit, AActiveUnit::VAR_FOOD_ENERGY, m_fTime * -RATE);
	AddToVar(*unit, AActiveUnit::VAR_WATER, m_fTime * -RATE);
	AddToVar(*unit, AActiveUnit::VAR_WASTE, m_fTime * RATE);
	AddToVar(*unit, AActiveUnit::VAR_SLEEPYNESS, m_fTime * RATE);
}

// Eats, which the original only does if there is a target. Its health falls while it is full.
void ADinoBehaviourLOD::UpdateHunger(AActiveUnit* unit)
{
	if (unit->GetVar(AActiveUnit::VAR_FOOD_ENERGY) >= 1.0f)
		AddToVar(*unit, AActiveUnit::VAR_HEALTH, -(m_fTime * RATE));
	m_eDrive = static_cast<ADrivesEnumeration::DRIVES_ENUMERATION>(DRIVE_HUNGER);
	if (unit->GetTargetedUnit())
		AddToVar(*unit, AActiveUnit::VAR_FOOD_ENERGY, -EATING_RATE * m_fTime);
}

void ADinoBehaviourLOD::UpdateThirst(AActiveUnit* unit)
{
	const TVector3 position = unit->GetSteer().GetPosition();
	if (AParkManager::GetTerrain()->IsWater(static_cast<int>(position.x), static_cast<int>(position.z)))
		AddToVar(*unit, AActiveUnit::VAR_WATER, m_fTime * -RATE);
}

// Goes home first, unless it is too tired.
void ADinoBehaviourLOD::UpdateSleep(AActiveUnit* unit)
{
	constexpr float TIRED = 0.98f;
	constexpr float RADIUS = 0.9f;
	if (unit->IsUnitInsideTerritory(RADIUS) || unit->GetVar(AActiveUnit::VAR_SLEEPYNESS) >= TIRED)
		AddToVar(*unit, AActiveUnit::VAR_SLEEPYNESS, -RATE * m_fTime);
	else
		unit->SeekRandomPointInsideTerritory(RADIUS);
}

void ADinoBehaviourLOD::UpdateDefecate(AActiveUnit* unit)
{
	AddToVar(*unit, AActiveUnit::VAR_WASTE, -RATE * m_fTime);
}

void ADinoBehaviourLOD::UpdateExhaustion(AActiveUnit* unit)
{
	AddToVar(*unit, AActiveUnit::VAR_USABLE_ENERGY, m_fTime * RATE);
}

void ADinoBehaviourLOD::UpdateFlee(AActiveUnit* unit)
{
	if (unit->GetTargetedUnit())
		m_eDrive = static_cast<ADrivesEnumeration::DRIVES_ENUMERATION>(DRIVE_FLEE);
}

// The fight has no result yet in the original.
void ADinoBehaviourLOD::SimFight(AActiveUnit* unit)
{
	if (unit->HasTarget())
		jpog::GetGameRandom().GetFloat();
}

void ADinoBehaviourLOD::UpdateDirective(AActiveUnit*)
{
}

void ADinoBehaviourLOD::UpdateMate(AActiveUnit*)
{
}

void ADinoBehaviourLOD::UpdateTerritory(AActiveUnit* unit)
{
	if (static_cast<int>(m_eDrive) == DRIVE_TERRITORY)
		return;
	unit->SeekRandomPointInsideTerritory(0.3f);
	m_eDrive = static_cast<ADrivesEnumeration::DRIVES_ENUMERATION>(DRIVE_TERRITORY);
}

void ADinoBehaviourLOD::UpdateCommunicate(AActiveUnit*)
{
}

void ADinoBehaviourLOD::UpdatePlay(AActiveUnit*)
{
}

void ADinoBehaviourLOD::UpdateDefend(AActiveUnit* unit)
{
	SimFight(unit);
}
