// What a dinosaur needs, how the weather, diseases and wounds change that, and what it dies of.

#include "game/AConstants.h"
#include "game/ACreatureSteer.h"
#include "game/ADrive.h"
#include "game/AFlock.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ASteer.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AUnitNNPerception.h"
#include "game/AUnitTraits.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

#include <algorithm>

using Toshi::TCString;
using Toshi::TMath;
using Toshi::TVector3;
using Types = AConstantTypes;

namespace
{

constexpr int CHEAT_NO_STRESS = 14;
constexpr int INPUT_CARNIVORE = 3;         // of the units' nets
constexpr float LOW_NEED = 0.1f;           // it dies of hunger or thirst below this
constexpr float LOW_CARNIVORE_NEED = 0.2f; // of the trait
constexpr float LOW_STRESS = 0.5f;
constexpr float ADULT_AGE = 4.0f; // years
constexpr float LARGE_SIZE = 5.0f;
constexpr int HALF_TREES = 0x80;
constexpr float FULL_SLEEPYNESS = 2.0f;

enum Drive : unsigned char // of ADrivesEnumeration
{
	DRIVE_SEDATED = 4,
	DRIVE_HUNGER = 5,
	DRIVE_THIRST = 6,
	DRIVE_SLEEP = 8,
	DRIVE_FLEE = 0xB,
	DRIVE_STRESS = 0x10
};

// Which dinosaurs can't get a disease.
enum DiseaseLimit : unsigned int
{
	DISEASE_NOT_CARNIVORES = 1,
	DISEASE_NOT_HERBIVORES = 2,
	DISEASE_ONLY_ADULTS = 4,
	DISEASE_UNUSED = 8
};

constexpr unsigned int DISEASE_LIMITS[DISEASE_COUNT] = {
    0, DISEASE_NOT_CARNIVORES | DISEASE_UNUSED, DISEASE_UNUSED, 0, DISEASE_NOT_HERBIVORES, 0, DISEASE_NOT_CARNIVORES};

// How long the vaccines work, in months; -1 is for ever.
constexpr float VACCINE_TIMES[DISEASE_COUNT] = {0.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
constexpr float SECONDS_PER_MONTH = 300.0f;

float Constant(Types::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

} // namespace

AUnitDinosaur::EDINOWEATHERBIAS AUnitDinosaur::sm_eWeatherBias = WEATHER_BIAS_NONE;
float AUnitDinosaur::sm_fDriveModifers[2][3][VAR_COUNT];
float AUnitDinosaur::sm_fTreeNeedRates[2][3];

// The weather

void AUnitDinosaur::SetWeatherBias(AWeatherManager::WEATHERTYPE weather)
{
	enum
	{
		HERBIVORES,
		CARNIVORES
	};
	std::fill_n(&sm_fDriveModifers[0][0][0], 2 * 3 * VAR_COUNT, 1.0f);
	if (weather == AWeatherManager::WEATHER_HEAT)
	{
		for (auto& modifiers : sm_fDriveModifers)
		{
			modifiers[WEATHER_BIAS_NONE][VAR_WATER] = Constant(Types::DinoWeather_Norm_HeatwaveWaterUsageMod);
			modifiers[WEATHER_BIAS_NONE][VAR_USABLE_ENERGY] = Constant(Types::DinoWeather_Norm_HeatwaveUsableEnergyMod);
		}
		sm_eWeatherBias = WEATHER_BIAS_DRY;
	}
	else if (weather == AWeatherManager::WEATHER_LIGHT_RAIN || weather == AWeatherManager::WEATHER_HEAVY_RAIN)
	{
		sm_fDriveModifers[HERBIVORES][WEATHER_BIAS_WET][VAR_USABLE_ENERGY] =
		    Constant(Types::DinoWeather_Wet_RainUsableEnergyMod);
		sm_fDriveModifers[HERBIVORES][WEATHER_BIAS_WET][VAR_SOCIALIZE] =
		    Constant(Types::DinoWeather_Wet_RainSocializeMod);
		sm_fDriveModifers[CARNIVORES][WEATHER_BIAS_WET][VAR_STRESS] = Constant(Types::DinoWeather_Wet_RainStressMod);
		sm_eWeatherBias = WEATHER_BIAS_WET;
	}
	else
	{
		sm_eWeatherBias = WEATHER_BIAS_NONE;
	}
}

const float* AUnitDinosaur::GetDriveModifiers() const
{
	const auto& modifiers = sm_fDriveModifers[IsCarnivore() ? 1 : 0];
	if (sm_eWeatherBias == WEATHER_BIAS_NONE)
		return modifiers[WEATHER_BIAS_NONE];
	if (sm_eWeatherBias == WEATHER_BIAS_WET ||
	    (AParkManager::GetWeatherManager()->GetCurrentWeather() == AWeatherManager::WEATHER_TORNADO && IsCarnivore()))
		return modifiers[IsWetWeatherBiased() ? WEATHER_BIAS_WET : WEATHER_BIAS_NONE];
	return modifiers[IsDryWeatherBiased() ? WEATHER_BIAS_DRY : WEATHER_BIAS_NONE];
}

// Updates

void AUnitDinosaur::Imp_UpdateControl(float time)
{
	if (HasDinoFlag(DINO_LETHAL_GENE_USED) && GetVar(VAR_HEALTH) >= 0.0f)
	{
		static const float s_fDelay = Constant(Types::LethalGeneKillDelay);
		const float leech = GetTrait(TRAIT_HEALTH) / s_fDelay;
		const float health = GetVar(VAR_HEALTH) - time * leech;
		SetVar(VAR_HEALTH, health > 0.0f ? health : 0.0f);
	}

	constexpr int LOD_FAR = 2;
	if (GetSimLOD() != LOD_FAR)
	{
		if (!IsUnitDead())
		{
			UpdateUnitVariables(m_fDeltaTime);
			UpdateAge(m_fDeltaTime);
			if (m_fHealthFlashTime > 0.0f)
				m_fHealthFlashTime = m_fHealthFlashTime - m_fDeltaTime;
		}
		if (m_pSteer->IsA(ACreatureSteer::m_sClass))
		{
			m_pDriveManager->CalcPrimaryDrive(*this, m_fDeltaTime);
			m_uiPrimaryDrive = m_pDriveManager->GetPrimaryDrive();
		}
	}
	if (GetVar(VAR_HEALTH) <= 0.0f && HasDinoFlag(DINO_COUNTED))
	{
		RemoveFromStatistics();
		SetNaturalKillCause();
	}
	AActiveUnit::Imp_UpdateControl(time);
}

void AUnitDinosaur::Imp_UpdateAesthetics(float)
{
	AActiveUnit::Imp_UpdateAesthetics(m_fDeltaTime);
}

void AUnitDinosaur::UpdateUnitVariables(float time)
{
	const unsigned char drive = GetCurrentDrive();
	const float* modifiers = GetDriveModifiers();
	const float metabolism = m_afTraits[TRAIT_METABOLISM];
	const float fullEnergy = m_afTraits[TRAIT_ENERGY];
	const auto decrease = [this](VarIndex variable, float amount)
	{ m_afVars[variable] = TMath::DecrMinf(m_afVars[variable], amount, 0.0f); };
	const auto increase = [this](VarIndex variable, float amount, float max)
	{ m_afVars[variable] = TMath::IncrMaxf(m_afVars[variable], amount, max); };

	m_fHealAmount = 0.0f;
	if (HasFlags(STATE_RAMPAGING))
	{
		m_fRampageTime = std::max(-time + m_fRampageTime, 0.0f);
	}
	else
	{
		m_fHealAmount = Constant(Types::DinoNaturalHealRate) * time;
		increase(VAR_HEALTH, m_fHealAmount, GetTrait(TRAIT_HEALTH));
	}
	if (drive == DRIVE_STRESS)
		return;

	if (drive != DRIVE_SEDATED && drive != DRIVE_SLEEP)
	{
		decrease(VAR_FOOD_ENERGY, (m_afDriveRates[VAR_FOOD_ENERGY] * time) * modifiers[VAR_FOOD_ENERGY]);
		decrease(VAR_WATER, (m_afDriveRates[VAR_WATER] * time) * modifiers[VAR_WATER]);
		increase(VAR_WASTE, (m_afDriveRates[VAR_WASTE] * time) * modifiers[VAR_WASTE], 1.0f);
		increase(VAR_SLEEPYNESS, (m_afDriveRates[VAR_SLEEPYNESS] * time) * modifiers[VAR_SLEEPYNESS], FULL_SLEEPYNESS);
		increase(VAR_TERRITORY, (0.02f * time) * modifiers[VAR_TERRITORY], 1.0f);
	}

	float stress = 0.0f; // how much it changes
	if (m_afVars[VAR_FOOD_ENERGY] < LOW_NEED || m_afVars[VAR_WATER] < LOW_NEED)
	{
		if (drive == DRIVE_HUNGER || drive == DRIVE_THIRST)
		{
			const float modifier = HasFlags(STATE_ENRAGED) ? modifiers[VAR_STRESS] : 1.0f;
			stress = (GetTrait(TRAIT_HUNGER_THIRST_STRESS) * time) * modifier;
		}
		// It doesn't heal either.
		m_afVars[VAR_HEALTH] =
		    -((Constant(Types::DinoHungerThirstHealthLeech) * time) + m_fHealAmount) + m_afVars[VAR_HEALTH];
		m_fHealAmount = 0.0f;
	}
	else
	{
		stress = -(0.005f * time);
	}
	if (drive == DRIVE_FLEE && m_afVars[VAR_STRESS] < LOW_STRESS)
		stress = (Constant(Types::DinoPanicStressRate) * time) + std::max(stress, 0.0f);

	if (IsCarnivore())
	{
		const float need = m_afTraits[TRAIT_PREDATOR_NEED];
		decrease(VAR_HUNT, ((m_afDriveRates[VAR_FOOD_ENERGY] * time) * modifiers[VAR_FOOD_ENERGY]) * need);
		if (IsHuntNeedLow())
			stress = (Constant(Types::DinoHuntNeedStressRate) * time) + std::max(stress, 0.0f);
	}
	else
	{
		const float* rates = sm_fTreeNeedRates[GetTrait(TRAIT_SIZE) > LARGE_SIZE ? 1 : 0];
		if (m_uiTreeMagnitude < HALF_TREES)
			decrease(VAR_HUNT, rates[0] * time);
		else
			increase(VAR_HUNT, rates[1] * time, 1.0f);
		if (IsHuntNeedLow())
		{
			const float missing = static_cast<float>(HALF_TREES - m_uiTreeMagnitude) * 0.0078125f;
			stress = ((missing * rates[2]) * time) + std::max(stress, 0.0f);
		}
	}

	if (m_pSteer && m_pSteer->GetSpeed() > 0.0f)
		decrease(VAR_USABLE_ENERGY, ((m_pSteer->GetSpeedRatio() * time) * metabolism) / fullEnergy);
	else
		increase(VAR_USABLE_ENERGY, ((((time + time) * metabolism) / fullEnergy) * 3.0f) * modifiers[VAR_USABLE_ENERGY],
		         1.0f);

	if (jpog::IsCheatActive(CHEAT_NO_STRESS))
	{
		m_afVars[VAR_STRESS] = 0.0f;
	}
	else
	{
		m_afVars[VAR_STRESS] = stress + m_afVars[VAR_STRESS];
		TMath::Clip(m_afVars[VAR_STRESS], 0.0f, 1.0f);
	}
	SetNaturalKillCause();
}

// Herbivores need trees, and carnivores prey.
bool AUnitDinosaur::IsHuntNeedLow() const
{
	return m_afVars[VAR_HUNT] < (IsCarnivore() ? m_afTraits[TRAIT_PREDATOR_NEED] * LOW_CARNIVORE_NEED : LOW_NEED);
}

// Diseases

bool AUnitDinosaur::MakeSick(unsigned int disease, float severity)
{
	if (IsUnitDead() || m_uiDisease != 0)
		return false;
	const float vaccineEndTime = m_afVaccineEndTimes[disease];
	if (vaccineEndTime < 0.0f || AParkManager::GetParkTime()->GetTotalParkTime() < vaccineEndTime)
		return false;
	const unsigned int limits = DISEASE_LIMITS[disease];
	const bool isCarnivore = GetNNPerception()->GetInputs()[INPUT_CARNIVORE] >= 0.5f;
	if ((limits & (isCarnivore ? DISEASE_NOT_CARNIVORES : DISEASE_NOT_HERBIVORES)) != 0)
		return false;
	if ((limits & DISEASE_ONLY_ADULTS) != 0 && !(GetAgeInYears() >= ADULT_AGE))
		return false;
	m_uiDisease = disease;
	m_fSeverity = severity;
	m_afVars[VAR_SICKNESS] = 1.0f;
	return true;
}

bool AUnitDinosaur::IsSick() const
{
	return m_uiDisease != 0 && !IsUnitDead();
}

bool AUnitDinosaur::UpdateSickness(float time)
{
	if (m_uiDisease == DISEASE_DINO_BELLY)
	{
		m_afVars[VAR_FOOD_ENERGY] =
		    TMath::DecrMinf(m_afVars[VAR_FOOD_ENERGY], (m_fSeverity * time) * m_afDriveRates[VAR_FOOD_ENERGY], 0.0f);
		m_afVars[VAR_WASTE] =
		    TMath::IncrMaxf(m_afVars[VAR_WASTE], (m_fSeverity * time) * m_afDriveRates[VAR_WASTE], 1.0f);
	}
	else if (m_uiDisease == DISEASE_TICKS)
	{
		m_afVars[VAR_SLEEPYNESS] =
		    TMath::IncrMaxf(m_afVars[VAR_SLEEPYNESS], m_afDriveRates[VAR_SLEEPYNESS] * time, FULL_SLEEPYNESS);
	}
	else if (m_uiDisease == DISEASE_FLU_2)
	{
		if (m_pSteer && m_pSteer->GetSpeed() > 0.0f)
		{
			const float energy =
			    ((m_pSteer->GetSpeedRatio() * (4.0f * time)) * m_afTraits[TRAIT_METABOLISM]) / m_afTraits[TRAIT_ENERGY];
			m_afVars[VAR_USABLE_ENERGY] = TMath::DecrMinf(m_afVars[VAR_USABLE_ENERGY], energy, 0.0f);
		}
	}
	else if (m_uiDisease == DISEASE_RABIES)
	{
		m_afVars[VAR_WATER] = TMath::DecrMinf(m_afVars[VAR_WATER], m_afDriveRates[VAR_WATER] * time, 0.0f);
		m_afVars[VAR_STRESS] = TMath::IncrMaxf(m_afVars[VAR_STRESS], 0.05f * time, 1.0f);
	}

	if (m_afVars[VAR_FOOD_ENERGY] < LOW_NEED || m_afVars[VAR_WATER] < LOW_NEED)
	{
		m_afVars[VAR_HEALTH] =
		    -((Constant(Types::DinoHungerThirstHealthLeech) * time) + m_fHealAmount) + m_afVars[VAR_HEALTH];
		m_fHealAmount = 0.0f;
	}
	if (m_afVars[VAR_STRESS] < LOW_STRESS)
		m_afVars[VAR_STRESS] =
		    TMath::IncrMaxf(m_afVars[VAR_STRESS], Constant(Types::DinoSickStressRate) * time, LOW_STRESS);
	return true;
}

void AUnitDinosaur::Vaccinate(unsigned int disease)
{
	const float months = VACCINE_TIMES[disease];
	m_afVaccineEndTimes[disease] =
	    months < 0.0f ? -1.0f : (SECONDS_PER_MONTH * months) + AParkManager::GetParkTime()->GetTotalParkTime();
	if (disease == m_uiDisease)
		m_uiDisease = 0;
	m_afVars[VAR_SICKNESS] = 0.0f;
	AUnitManager::GetUnitManager()->GetDiseaseManager()->Update(0.0f);
}

bool AUnitDinosaur::IsVaccinated(DISEASE_TYPES disease) const
{
	if (disease == DISEASE_FLU)
		return false;
	const float endTime = m_afVaccineEndTimes[disease];
	return endTime < 0.0f || AParkManager::GetParkTime()->GetTotalParkTime() < endTime;
}

float AUnitDinosaur::GetVaccinationEndTime(DISEASE_TYPES disease) const
{
	return m_afVaccineEndTimes[disease];
}

unsigned int AUnitDinosaur::GetDisease() const
{
	return m_uiDisease;
}

unsigned int AUnitDinosaur::GetCurrentSerum() const
{
	return m_uiSerum;
}

void AUnitDinosaur::UseSerum(unsigned int serum)
{
	m_uiSerum = serum;
}

AParam AUnitDinosaur::HasTickInfestation(const AParams&)
{
	return m_uiDisease == DISEASE_TICKS;
}

AParam AUnitDinosaur::HasBumbleFoot(const AParams&)
{
	return m_uiDisease == DISEASE_BUMBLEFOOT;
}

int AUnitDinosaur::GetNumSickDinosaurs()
{
	int count = 0;
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (const AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (!unit->IsDying() && unit->IsDinosaur() && !unit->IsUnitDead() && unit->IsSick())
			++count;
	return count;
}

// Wounds and death

void AUnitDinosaur::HurtUnit(float amount, UnitHurtType type, AUnit* attacker)
{
	enum Hurt : int // our names, after the kill causes
	{
		HURT_DINO = 1,
		HURT_SHOT = 3,
		HURT_SHOT_2 = 4,
		HURT_SHOT_3 = 5,
		HURT_RETIRED = 7,
		HURT_DISASTER = 8,
		HURT_DISASTER_2 = 9,
		HURT_SHOT_4 = 10
	};
	float& health = m_afVars[VAR_HEALTH];
	health = amount < 0.0f || health <= amount ? 0.0f : std::max(-amount + health, 0.0f);
	m_pDriveManager->ForceRefresh();
	const int hurt = type;
	const bool isShot = hurt == HURT_SHOT || hurt == HURT_SHOT_2 || hurt == HURT_SHOT_3 || hurt == HURT_SHOT_4;
	if (!IsUnitDead())
	{
		if (isShot && attacker)
		{
			AParams params;
			params.SetNumParams(2);
			params.SetParam(0, true);
			params.SetParam(1, static_cast<int>(attacker->GetUID()));
			SetHurt(params);
		}
		SetHealthFlash();
	}
	else if (isShot)
	{
		AVisitorInterface::DinoSlaughtered(this);
		SetDinoFlag(DINO_KILLED_BY_UNIT, true);
		if (attacker)
		{
			TVector3 position;
			attacker->GetSteerPointer()->GetPosition(position);
			SetFenceShot(position);
		}
		SetKillCause(KILL_CAUSE_RETIRED);
	}
	else if (hurt == HURT_DINO)
	{
		SetKillCause(KILL_CAUSE_DINO);
	}
	else if (hurt == HURT_RETIRED)
	{
		SetKillCause(KILL_CAUSE_RETIRED);
	}
	else if (hurt == HURT_DISASTER || hurt == HURT_DISASTER_2)
	{
		SetKillCause(KILL_CAUSE_DISASTER);
	}
}

void AUnitDinosaur::HealUnit(float amount, UnitHealType, AUnit*)
{
	if (IsUnitDead())
		return;
	const float full = m_afTraits[TRAIT_HEALTH];
	m_afVars[VAR_HEALTH] = std::min((amount >= 0.0f ? amount : full) + m_afVars[VAR_HEALTH], full);
}

void AUnitDinosaur::HealDino(float share)
{
	const float trait = GetTrait(TRAIT_HEALTH);
	const float full = trait <= 0.0f ? 1.0f : trait;
	m_afVars[VAR_HEALTH] = std::min((share * full) + m_afVars[VAR_HEALTH], full);
}

void AUnitDinosaur::SubdueDino(float amount)
{
	m_afVars[VAR_SEDATE] = amount;
	m_afVars[VAR_HEALTH] = m_afVars[VAR_HEALTH] * 0.9f;
	m_afVars[VAR_STRESS] = m_afVars[VAR_STRESS] * 0.3f;
	ForceDriveRefresh();
}

bool AUnitDinosaur::SetHealthFlash()
{
	m_fHealthFlashTime = Constant(Types::DinoHurtHealthFlashTime);
	return true;
}

bool AUnitDinosaur::WantKilledEvent() const
{
	return !HasDinoFlag(DINO_KILLED_BY_UNIT);
}

bool AUnitDinosaur::SetKillCause(unsigned int cause)
{
	if (m_uiKillCause != KILL_CAUSE_NONE)
		return false;
	m_uiKillCause = cause;
	return true;
}

bool AUnitDinosaur::SetKillCause(const TCString& cause)
{
	for (unsigned int i = 0; i < KILL_CAUSE_COUNT; ++i)
	{
		if (cause.CompareNoCase(m_szKillCause[i], -1) == 0)
		{
			SetKillCause(i);
			return true;
		}
	}
	return false;
}

unsigned int AUnitDinosaur::GetKillCause() const
{
	return m_uiKillCause;
}

const char* AUnitDinosaur::GetKillCauseString(unsigned int cause)
{
	return m_szKillCause[cause];
}

void AUnitDinosaur::SetNaturalKillCause()
{
	if (!IsUnitDead())
		return;
	KillCause cause = KILL_CAUSE_NATURAL;
	if (m_uiDisease != 0)
		cause = KILL_CAUSE_DISEASE;
	else if (m_afVars[VAR_AGE] >= GetLifespan())
		cause = KILL_CAUSE_NATURAL;
	else if (HasDinoFlag(DINO_LETHAL_GENE_USED))
		cause = KILL_CAUSE_RETIRED;
	else if (m_afVars[VAR_FOOD_ENERGY] < LOW_NEED || m_afVars[VAR_WATER] < LOW_NEED)
		cause = KILL_CAUSE_MALNUTRITION;
	else if (IsHuntNeedLow())
		cause = KILL_CAUSE_STRESS;
	SetKillCause(cause);
}

void AUnitDinosaur::BloodCallback(const AAnimBreakpoint* breakpoint)
{
	const AUnit* target = GetTargetedUnit();
	if (!target || target->IsWaste() || target->IsTree() || target->IsBuilding() || target->IsWall() ||
	    target->IsVehicle() || target->IsLure())
		return;
	AVisibleUnit::BloodCallback(breakpoint);
}

// Prey

AParam AUnitDinosaur::AddKillExperience(const AParams& params)
{
	return AddKillExpScore(params.GetParam(0).GetInt32(), params.GetParam(1).GetFloat(), true);
}

bool AUnitDinosaur::AddKillExpScore(int kills, float score, bool isShown)
{
	m_iKills += kills;
	m_fExpScore = m_fExpScore + score;
	const AUnit* target = isShown ? GetTargetedUnit() : nullptr;
	if (!target)
		return true;
	const float prey = target->GetTrait(TRAIT_PREY_VALUE);
	const float limit = 2.0f * m_afTraits[TRAIT_PREDATOR_NEED];
	m_afVars[VAR_HUNT] = std::min(m_afVars[VAR_HUNT] + prey, limit);
	if (!HasFlags(STATE_GROUP_HUNT) || !GetFlock())
		return true;
	Toshi::TNodeList<AFlockUnit>& members = GetFlock()->GetFlockUnits();
	for (AFlockUnit* member = members.Begin(); member != members.End(); member = member->Next())
	{
		AUnit* unit = member->GetUnit();
		if (!unit || !unit->IsDinosaur() || unit->GetUID() == GetUID())
			continue;
		float& hunt = static_cast<AUnitDinosaur*>(unit)->m_afVars[VAR_HUNT];
		hunt = hunt + prey; // Quirk `dinosaur-hunt-limit`: the original limits this dinosaur's own value again instead
		                    // of the other one's
	}
	return true;
}

float AUnitDinosaur::GetKillExpScore() const
{
	return m_fExpScore;
}

int AUnitDinosaur::GetKillCount() const
{
	return m_iKills;
}

// Stress

void AUnitDinosaur::MakeStressed()
{
	m_afVars[VAR_STRESS] = 1.0f;
}

bool AUnitDinosaur::IsEnraged() const
{
	return GetCurrentDrive() == DRIVE_STRESS;
}

// Exhausted after a rampage; the calm ones already during it.
bool AUnitDinosaur::IsComatose() const
{
	if (HasFlags(STATE_ENRAGED))
		return m_fRampageTime > 0.0f && !HasFlags(STATE_RAMPAGING);
	return HasFlags(STATE_RAMPAGING);
}

void AUnitDinosaur::ClearComatose()
{
	AParams params;
	params.SetNumParams(2);
	params.SetParam(0, 0.0f);
	params.SetParam(1, false);
	AActiveUnit::SetRampageTime(params);
	if (HasFlags(STATE_ENRAGED))
		SetMachineLocked(false);
	m_fRampageTime = 0.0f;
	m_afVars[VAR_STRESS] = 0.0f;
}

bool AUnitDinosaur::DecreaseRampageTime(float time)
{
	const float rest = -time + m_fRampageTime;
	m_fRampageTime = rest >= 0.0f ? rest : 0.0f;
	return rest >= 0.0f;
}

float AUnitDinosaur::GetRampageTime()
{
	return m_fRampageTime;
}

bool AUnitDinosaur::SetMaxRampageTime(float time)
{
	if (time == 0.0f)
	{
		m_fInvMaxRampageTime = 1.0f;
		return false;
	}
	m_fInvMaxRampageTime = 1.0f / time;
	return true;
}

bool AUnitDinosaur::SetRampageTime(float time)
{
	m_fRampageTime = time;
	return true;
}
