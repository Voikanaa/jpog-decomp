// What the dialogs show about a dinosaur.

#include "game/AAccessor.h"
#include "game/AConstants.h"
#include "game/ADrivesEnumeration.h"
#include "game/AGUISystem.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitDinosaurDebugDialog.h"
#include "game/AUnitTraits.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/kernel/strings/TWStringPool.h"

using Toshi::TLString;
using Toshi::TSystem;
using Types = AConstantTypes;

namespace
{

constexpr unsigned char DRIVE_IDLE = 1;
constexpr unsigned char DRIVE_STRESS = 0x10;
constexpr unsigned char DRIVE_SICK = 0x11;
constexpr int TEXT_COMATOSE = 0x411;
constexpr int ERA_TEXTS[] = {0x2006, 0x2016}; // by ADinoConstants::Period

enum HealthText : int
{
	TEXT_SICK = 0x400,
	TEXT_NEED_LOW,
	TEXT_PERFECT,
	TEXT_GOOD,
	TEXT_FAIR,
	TEXT_POOR,
	TEXT_CRITICAL,
	TEXT_DEAD
};

enum DinoStatistic : int // our names
{
	STATISTIC_HEALTH = 1,
	STATISTIC_HUNGER,
	STATISTIC_THIRST,
	STATISTIC_CALMNESS = 6,
	STATISTIC_TIREDNESS,
	STATISTIC_PREY = 0xA,
	STATISTIC_TREES,
	STATISTIC_HERD_LEADER,
	STATISTIC_STRESS
};

constexpr unsigned int STATISTIC_WARNING = 1; // it flashes
constexpr float HIGH_STATISTIC = 0.9f;

int GetHealthText(float ratio)
{
	return ratio <= 0.0f   ? TEXT_DEAD
	       : ratio <= 0.3f ? TEXT_CRITICAL
	       : ratio <= 0.5f ? TEXT_POOR
	       : ratio <= 0.7f ? TEXT_FAIR
	       : ratio <= 0.9f ? TEXT_GOOD
	                       : TEXT_PERFECT;
}

} // namespace

const unsigned int AUnitDinosaur::m_auKillCauseIDs[KILL_CAUSE_COUNT] = {0x40A, 0x40A, 0x40B, 0x40C, 0,
                                                                        0x40D, 0x408, 0x409, 0x40E};
bool AUnitDinosaur::m_bDinoDebugDialogs = false;
AAccessorTable AUnitDinosaur::sm_oAccessorTable;

void AUnitDinosaur::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	const auto add = [](const char* name, void (AUnitDinosaur::*get)(PPropertyValue&))
	{ sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr, nullptr, nullptr); };
	add("SpeciesName", &AUnitDinosaur::GetSpeciesName);
	add("SpeciesRating", &AUnitDinosaur::GetSpeciesRating);
	add("SpeciesEra", &AUnitDinosaur::GetSpeciesEra);
	add("Age", &AUnitDinosaur::GetAge);
	add("Lifespan", &AUnitDinosaur::GetLifespan);
	add("Health", &AUnitDinosaur::GetHealth);
	add("DNA", &AUnitDinosaur::GetDNA);
	add("Experience", &AUnitDinosaur::GetExperience);
	add("Activity", &AUnitDinosaur::GetActivity);
	add("CurrDiseaseName", &AUnitDinosaur::GetDiseaseName);

	for (auto& diet : sm_fDriveModifers)
		for (auto& weather : diet)
			for (float& modifier : weather)
				modifier = 1.0f;
	sm_fDriveModifers[0][WEATHER_BIAS_DRY][VAR_USABLE_ENERGY] = 2.0f;
	sm_fDriveModifers[0][WEATHER_BIAS_DRY][VAR_SOCIALIZE] = 2.0f;
	sm_fDriveModifers[1][WEATHER_BIAS_DRY][VAR_STRESS] = 2.0f;

	static constexpr Types::eFloatConstants TREE_RATES[2][3] = {
	    {Types::HerbivoreTreeNeedIncrRate, Types::HerbivoreTreeNeedDecrRate, Types::HerbivoreTreeNeedStressRate},
	    {Types::LargeHerbivoreTreeNeedIncrRate, Types::LargeHerbivoreTreeNeedDecrRate,
	     Types::LargeHerbivoreTreeNeedStressRate}};
	for (int size = 0; size < 2; ++size)
		for (int i = 0; i < 3; ++i)
			sm_fTreeNeedRates[size][i] = AConstants::GetFloatConstant(TREE_RATES[size][i]);
	StaticGetOrders();
}

void AUnitDinosaur::DeinitialiseStatic()
{
}

AAccessorTable* AUnitDinosaur::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AUnitDinosaur::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

AGameDialog* AUnitDinosaur::GetDialog() const
{
	if (m_bDinoDebugDialogs)
		return AGUISystem::GetGUISystem()->GetCachedGameDialog(&AUnitDinosaurDebugDialog::m_sClass);
	return AActiveUnit::GetDialog();
}

void AUnitDinosaur::ToggleDinoDebugDialogs()
{
	m_bDinoDebugDialogs = !m_bDinoDebugDialogs;
}

bool AUnitDinosaur::ShowDetailsIfInfoState()
{
	return true;
}

// As bars

void AUnitDinosaur::GetStats(Statistic* statistics, float* values, unsigned int* flags, int) const
{
	const float trait = GetTrait(TRAIT_HEALTH);
	const float fullHealth = trait > 0.0f ? trait : 1.0f;
	const auto set = [statistics, values](int index, DinoStatistic statistic, float value)
	{
		statistics[index] = static_cast<Statistic>(statistic);
		values[index] = value;
	};
	const auto setWithWarning = [&set, flags](int index, DinoStatistic statistic, float value)
	{
		set(index, statistic, value);
		if (value > HIGH_STATISTIC)
			flags[index] |= STATISTIC_WARNING;
	};

	if (IsUnitDead())
	{
		set(0, STATISTIC_HEALTH, 0.0f);
	}
	else
	{
		set(0, STATISTIC_HEALTH, GetVar(VAR_HEALTH) / fullHealth);
		if (HasDinoFlag(DINO_LETHAL_GENE_USED))
			flags[0] |= STATISTIC_WARNING;
		set(1, STATISTIC_CALMNESS, -GetVar(VAR_STRESS) + 1.0f);
		setWithWarning(2, STATISTIC_TIREDNESS, GetVar(VAR_SLEEPYNESS));
		setWithWarning(3, STATISTIC_THIRST, -GetVar(VAR_WATER) + 1.0f);
		setWithWarning(4, STATISTIC_HUNGER, -GetVar(VAR_FOOD_ENERGY) + 1.0f);
		if (IsFlockAlpha())
			set(6, STATISTIC_HERD_LEADER, 0.0f);
		set(7, STATISTIC_STRESS,
		    GetCurrentDrive() == DRIVE_STRESS ? m_fRampageTime * m_fInvMaxRampageTime : GetVar(VAR_STRESS));
		if (IsCarnivore())
			setWithWarning(5, STATISTIC_PREY, -((GetVar(VAR_HUNT) * 0.5f) / m_afTraits[TRAIT_PREDATOR_NEED]) + 1.0f);
		else
			setWithWarning(5, STATISTIC_TREES, -GetVar(VAR_HUNT) + 1.0f);
	}
	if (m_fHealthFlashTime > 0.0f)
		flags[0] |= STATISTIC_WARNING;
}

void AUnitDinosaur::GetStatsEx(Statistic*, float*, unsigned int*, int) const
{
}

// As texts and numbers

TLString AUnitDinosaur::Imp_GetScreenName() const
{
	return GetDinoInfo()->GetScreenName();
}

void AUnitDinosaur::GetUserNameA(PPropertyValue& value)
{
	Toshi::TWString text;
	text.Format(Toshi::TWString("%s #%i").GetString(0),
	            GetDinoInfo()->GetScreenName().GetLocalisedString().GetString(0), GetUnitCountIdentifier());
	value = TSystem::GetWStringPool()->Get(text);
}

void AUnitDinosaur::GetSpeciesName(PPropertyValue& value)
{
	value = GetDinoInfo()->GetScreenName();
}

void AUnitDinosaur::GetSpeciesRating(PPropertyValue& value)
{
	value = static_cast<int>(GetDinoInfo()->GetWorth());
}

void AUnitDinosaur::GetSpeciesEra(PPropertyValue& value)
{
	value = TSystem::GetLocale()->Get(ERA_TEXTS[GetDinoInfo()->GetPeriod()]);
}

void AUnitDinosaur::GetAge(PPropertyValue& value)
{
	value = m_afVars[VAR_AGE];
}

void AUnitDinosaur::GetLifespan(PPropertyValue& value)
{
	value = GetLifespan();
}

void AUnitDinosaur::GetDNA(PPropertyValue& value)
{
	value = static_cast<int>(m_iDNALevel);
}

void AUnitDinosaur::GetExperience(PPropertyValue& value)
{
	value = m_iKills;
}

void AUnitDinosaur::GetActivity(PPropertyValue& value)
{
	unsigned char drive = GetCurrentDrive();
	int text;
	if (drive == DRIVE_STRESS && (IsComatose() || HasFlags(STATE_RAGE_ICON)))
	{
		text = TEXT_COMATOSE;
	}
	else
	{
		if (drive == DRIVE_SICK && IsSick())
			drive = DRIVE_IDLE;
		text = static_cast<int>(ADrivesEnumeration::GetLocaleID(drive));
	}
	value = TSystem::GetLocale()->Get(text);
}

void AUnitDinosaur::GetHealth(PPropertyValue& value)
{
	int text = TEXT_SICK;
	if (!IsSick())
	{
		float ratio = GetVar(VAR_HEALTH) / GetTrait(TRAIT_HEALTH);
		Toshi::TMath::Clip(ratio, 0.0f, 1.0f);
		text = GetHealthText(ratio);
		if (IsComatose())
			text = text == TEXT_DEAD ? TEXT_DEAD : TEXT_CRITICAL;
		else if (IsHuntNeedLow())
			text = TEXT_NEED_LOW; // quirk `dinosaur-dead-need`: also of a dead one
	}
	value = TSystem::GetLocale()->Get(text);
}

void AUnitDinosaur::GetDiseaseName(PPropertyValue& value)
{
	if (IsSick() || m_uiKillCause == KILL_CAUSE_DISEASE)
		value = TSystem::GetLocale()->Get(jpog::DISEASE_TEXTS[m_uiDisease]);
	else if (IsUnitDead())
		value = TSystem::GetLocale()->Get(static_cast<int>(m_auKillCauseIDs[m_uiKillCause]));
	else
		value = TLString();
}
