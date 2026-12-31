// What a dinosaur needs, how it ages, falls ill and dies. The missions that come with the game have dinosaurs that the
// original saved.

#include "game/ADNAManager.h"
#include "game/ADinoList.h"
#include "game/ADiseaseManager.h"
#include "game/AWeatherManager.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/TestDinosaur.h"
#include "ppropertyparser/PPropertyValue.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <string>
#include <tuple>
#include <vector>

using namespace jpog::test;
using Toshi::TCString;

namespace
{

constexpr int STEG = 0;
constexpr unsigned char DRIVE_IDLE = 1;
constexpr unsigned char DRIVE_HUNGER = 5;
constexpr unsigned char DRIVE_SLEEP = 8;
constexpr unsigned char DRIVE_FLEE = 0xB;
constexpr unsigned char DRIVE_STRESS = 0x10;

constexpr AUnit::UnitHurtType HURT_DINO = static_cast<AUnit::UnitHurtType>(1);
constexpr AUnit::UnitHurtType HURT_SHOT = static_cast<AUnit::UnitHurtType>(3);
constexpr AUnit::UnitHurtType HURT_DISASTER = static_cast<AUnit::UnitHurtType>(8);
constexpr AUnit::UnitHealType HEAL = static_cast<AUnit::UnitHealType>(0);

struct Fixture : DinosaurPark
{
	Fixture() : DinosaurPark("Health = 8; Energy = 4; Metabolism = 2; PredNeed = 0.5; HungerThirstStress = 0.25; ")
	{
		AddConstants("DinoNaturalHealRate = .125; DinoHungerThirstHealthLeech = .5; DinoPanicStressRate = .0625; "
		             "DinoHuntNeedStressRate = .03125; DinoOldAgeHealthLeech = .25; DinoSickStressRate = .5; "
		             "DinoHurtHealthFlashTime = 3; DinoWeather_Norm_HeatwaveWaterUsageMod = 2; "
		             "DinoWeather_Norm_HeatwaveUsableEnergyMod = .5; DinoInitialHuntLevel = 1; ",
		             "");
		for (int i = 0; i < 4; ++i)
			Dino(i).SetDNA(100);
	}
	~Fixture() { AUnitDinosaur::SetWeatherBias(AWeatherManager::WEATHER_NORMAL); }

	// One without random needs, for which every time is easy to calculate.
	TestDinosaur& CreateCalm(const char* species)
	{
		TestDinosaur& unit = Create(species);
		for (int i = 0; i < AActiveUnit::VAR_COUNT; ++i)
			unit.m_afVars[i] = 0.0f;
		for (const int full : {AActiveUnit::VAR_FOOD_ENERGY, AActiveUnit::VAR_WATER, AActiveUnit::VAR_USABLE_ENERGY,
		                       AActiveUnit::VAR_HUNT, AActiveUnit::VAR_HEALTH})
			unit.m_afVars[full] = 1.0f;
		unit.m_afDriveRates[0] = 0.125f;
		unit.m_afDriveRates[1] = 0.0625f;
		unit.m_afDriveRates[2] = 0.25f;
		unit.m_afDriveRates[3] = 0.5f;
		unit.m_uiPrimaryDrive = DRIVE_IDLE;
		return unit;
	}
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: a new one")
{
	TestDinosaur& steg = Create("steg");
	CHECK(steg.GetDinoIndex() == STEG);
	CHECK(steg.GetDinoInfo() == &Dino(STEG));
	CHECK_FALSE(steg.IsCarnivore());
	CHECK(steg.IsProperDinosaur());
	CHECK(steg.GetVar(AActiveUnit::VAR_AGE) == 10.0f); // the incubation period
	CHECK(steg.GetVar(AActiveUnit::VAR_HUNT) == 1.0f);
	CHECK(steg.GetLifespan() == 7200.0f);
	CHECK(steg.GetMusterRange() > 0.0f);
	CHECK(Dinos().GetDinoPop() == 1);

	TestDinosaur& raptor = Create("raptor");
	CHECK(raptor.IsCarnivore());
	CHECK(raptor.GetVar(AActiveUnit::VAR_HUNT) == 1.0f); // twice its need for prey
	CHECK(Dinos().GetDinoPop() == 2);
	CHECK(raptor.DoesHaveUnitCountIdentifier());
	raptor.SetUnitCountIdentifier(7);
	CHECK(raptor.GetUnitCountIdentifier() == 7);
	CHECK(raptor.GetTraitIndex(TCString("territory")) == 0); // without those before
	units->DestroyAllUnits();
	CHECK(Dinos().GetDinoPop() == 0);
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: its needs grow")
{
	TestDinosaur& steg = CreateCalm("steg");
	steg.m_afVars[AActiveUnit::VAR_STRESS] = 0.5f;
	steg.m_afVars[AActiveUnit::VAR_USABLE_ENERGY] = 0.25f;
	steg.UpdateUnitVariables(0.125f);
	CHECK(steg.GetVar(AActiveUnit::VAR_FOOD_ENERGY) == 1.0f - 1.0f / 64.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_WATER) == 1.0f - 1.0f / 128.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_WASTE) == 1.0f / 32.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_SLEEPYNESS) == 1.0f / 16.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_TERRITORY) == 0.02f * 0.125f);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) == 1.0f + 1.0f / 64.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_STRESS) == 0.5f - 0.005f * 0.125f);
	CHECK(steg.GetVar(AActiveUnit::VAR_USABLE_ENERGY) == 0.625f); // it rests: 2 * 0.125 * 2 / 4 * 3 more

	// While it sleeps only its health and energy change.
	steg.m_uiPrimaryDrive = DRIVE_SLEEP;
	steg.UpdateUnitVariables(0.125f);
	CHECK(steg.GetVar(AActiveUnit::VAR_FOOD_ENERGY) == 1.0f - 1.0f / 64.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) == 1.0f + 1.0f / 32.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_USABLE_ENERGY) == 1.0f);
	// And while it rages only its health.
	steg.m_uiPrimaryDrive = DRIVE_STRESS;
	const float stress = steg.GetVar(AActiveUnit::VAR_STRESS);
	steg.UpdateUnitVariables(0.125f);
	CHECK(steg.GetVar(AActiveUnit::VAR_STRESS) == stress);
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: hunger and fear")
{
	TestDinosaur& steg = CreateCalm("steg");
	steg.m_afVars[AActiveUnit::VAR_FOOD_ENERGY] = 0.0625f;
	steg.m_uiPrimaryDrive = DRIVE_HUNGER;
	steg.UpdateUnitVariables(0.5f);
	CHECK(steg.GetVar(AActiveUnit::VAR_FOOD_ENERGY) == 0.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) == 0.75f); // it doesn't heal
	CHECK(steg.GetVar(AActiveUnit::VAR_STRESS) == 0.125f);

	TestDinosaur& scared = CreateCalm("steg");
	scared.m_uiPrimaryDrive = DRIVE_FLEE;
	scared.UpdateUnitVariables(0.5f);
	CHECK(scared.GetVar(AActiveUnit::VAR_STRESS) == 0.03125f);
	scared.m_afVars[AActiveUnit::VAR_STRESS] = 0.75f;
	scared.UpdateUnitVariables(0.5f);
	CHECK(scared.GetVar(AActiveUnit::VAR_STRESS) == 0.75f - 0.005f * 0.5f);

	// A carnivore wants to hunt after some time.
	TestDinosaur& raptor = CreateCalm("raptor");
	raptor.UpdateUnitVariables(0.5f);
	CHECK(raptor.GetVar(AActiveUnit::VAR_HUNT) == 1.0f - 1.0f / 32.0f);
	raptor.m_afVars[AActiveUnit::VAR_HUNT] = 0.0625f; // less than a fifth of its need
	raptor.UpdateUnitVariables(0.5f);
	CHECK(raptor.GetVar(AActiveUnit::VAR_STRESS) == 0.015625f);
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: the weather")
{
	AUnitDinosaur::SetWeatherBias(AWeatherManager::WEATHER_HEAT);
	TestDinosaur& steg = CreateCalm("steg");
	steg.m_uiFlags &= ~AUnit::FLAG_DRY_WEATHER_BIASED;
	steg.m_afVars[AActiveUnit::VAR_USABLE_ENERGY] = 0.25f;
	steg.UpdateUnitVariables(0.125f);
	CHECK(steg.GetVar(AActiveUnit::VAR_WATER) == 1.0f - 1.0f / 64.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_USABLE_ENERGY) == 0.4375f);
	steg.m_uiFlags |= AUnit::FLAG_DRY_WEATHER_BIASED; // likes it
	steg.UpdateUnitVariables(0.125f);
	CHECK(steg.GetVar(AActiveUnit::VAR_WATER) == 1.0f - 3.0f / 128.0f);
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: it ages")
{
	TestDinosaur& steg = CreateCalm("steg");
	const auto getCategory = [&]
	{
		const std::string text = SaveText(folder, [&](ASaveData& data) { steg.Serialise(data); });
		return text.substr(text.find("AgeCat = ") + 9, 1);
	};
	steg.UpdateAge(1000.0f);
	CHECK(steg.GetAgeInYears() == 1000.0f * (1.0f / 3600.0f));
	CHECK(getCategory() == "2");
	steg.UpdateAge(200.0f); // all categories end after 0.3 years
	CHECK(getCategory() == "5");
	CHECK(steg.GetKillCause() == AUnitDinosaur::KILL_CAUSE_NONE);

	steg.UpdateAge(6000.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) < 0.0f); // 0.25 a second
	CHECK(steg.IsUnitDead());
	CHECK(steg.GetKillCause() == AUnitDinosaur::KILL_CAUSE_NATURAL);
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: diseases")
{
	TestDinosaur& steg = CreateCalm("steg");
	TestDinosaur& raptor = CreateCalm("raptor");
	const auto canGet = [this](const char* species, unsigned int disease)
	{ return CreateCalm(species).MakeSick(disease, 1.0f); };
	for (const auto& [disease, herbivore, carnivore] :
	     {std::tuple{1u, true, false}, std::tuple{2u, true, true}, std::tuple{3u, true, true},
	      std::tuple{4u, false, true}, std::tuple{5u, true, true}, std::tuple{6u, true, false}})
	{
		CAPTURE(disease);
		CHECK(canGet("steg", disease) == herbivore);
		CHECK(canGet("raptor", disease) == carnivore);
	}

	CHECK_FALSE(steg.IsSick());
	CHECK(steg.MakeSick(DISEASE_TICKS, 0.5f));
	CHECK(steg.IsSick());
	CHECK(steg.GetDisease() == DISEASE_TICKS);
	CHECK(steg.HasTickInfestation(AParams()).GetBool());
	CHECK_FALSE(steg.HasBumbleFoot(AParams()).GetBool());
	CHECK(steg.GetVar(AActiveUnit::VAR_SICKNESS) == 1.0f);
	CHECK_FALSE(steg.MakeSick(DISEASE_FLU_2, 0.5f)); // one at a time
	CHECK(AUnitDinosaur::MatchIsLiveSickHerbivoreDinosaur(&steg));
	CHECK_FALSE(AUnitDinosaur::MatchIsLiveSickCarnivoreDinosaur(&steg));
	CHECK_FALSE(AUnitDinosaur::MatchIsLiveSickDinosaur(&raptor));

	CHECK(steg.UpdateSickness(0.25f));
	CHECK(steg.GetVar(AActiveUnit::VAR_SLEEPYNESS) == 0.125f);
	CHECK(steg.GetVar(AActiveUnit::VAR_STRESS) == 0.125f);
	steg.UpdateSickness(2.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_STRESS) == 0.5f); // not more

	CHECK_FALSE(steg.IsVaccinated(DISEASE_TICKS));
	steg.Vaccinate(DISEASE_TICKS);
	CHECK_FALSE(steg.IsSick());
	CHECK(steg.IsVaccinated(DISEASE_TICKS));
	CHECK(steg.GetVaccinationEndTime(DISEASE_TICKS) == -1.0f);
	CHECK_FALSE(steg.MakeSick(DISEASE_TICKS, 0.5f));

	CHECK(raptor.MakeSick(DISEASE_RABIES, 1.0f));
	raptor.UpdateSickness(0.5f);
	CHECK(raptor.GetVar(AActiveUnit::VAR_WATER) == 1.0f - 1.0f / 32.0f);
	raptor.UseSerum(3);
	CHECK(raptor.GetCurrentSerum() == 3);
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: wounds and death")
{
	TestDinosaur& steg = CreateCalm("steg");
	steg.HurtUnit(0.25f, HURT_DINO, nullptr);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) == 0.75f);
	steg.HealUnit(0.125f, HEAL, nullptr);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) == 0.875f);
	steg.HealDino(0.5f);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) == 4.875f);
	steg.HealUnit(-1.0f, HEAL, nullptr);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) == 8.0f);
	steg.m_afVars[AActiveUnit::VAR_STRESS] = 1.0f;
	steg.SubdueDino(0.5f);
	CHECK(steg.GetVar(AActiveUnit::VAR_SEDATE) == 0.5f);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) == 8.0f * 0.9f);
	CHECK(steg.GetVar(AActiveUnit::VAR_STRESS) == 0.3f);

	CHECK(AUnitDinosaur::MatchIsLiveHerbivoreDinosaur(&steg));
	CHECK(steg.WantKilledEvent());
	steg.HurtUnit(-1.0f, HURT_DINO, nullptr);
	CHECK(steg.IsUnitDead());
	CHECK(steg.GetKillCause() == AUnitDinosaur::KILL_CAUSE_DINO);
	CHECK_FALSE(steg.SetKillCause(AUnitDinosaur::KILL_CAUSE_STRESS)); // the first one stays
	CHECK_FALSE(AUnitDinosaur::MatchIsLiveDinosaur(&steg));
	CHECK(AUnitDinosaur::MatchIsDinosaur(&steg));
	steg.HealUnit(-1.0f, HEAL, nullptr);
	CHECK(steg.IsUnitDead());

	TestDinosaur& shot = CreateCalm("steg");
	shot.HurtUnit(10.0f, HURT_SHOT, nullptr);
	CHECK(shot.GetKillCause() == AUnitDinosaur::KILL_CAUSE_RETIRED);
	CHECK_FALSE(shot.WantKilledEvent());
	TestDinosaur& hit = CreateCalm("steg");
	hit.HurtUnit(10.0f, HURT_DISASTER, nullptr);
	CHECK(hit.GetKillCause() == AUnitDinosaur::KILL_CAUSE_DISASTER);

	TestDinosaur& named = CreateCalm("steg");
	CHECK_FALSE(named.SetKillCause(TCString("boredom")));
	CHECK(named.SetKillCause(TCString(named.GetKillCauseString(AUnitDinosaur::KILL_CAUSE_ELECTRIC))));
	CHECK(named.GetKillCause() == AUnitDinosaur::KILL_CAUSE_ELECTRIC);
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: what it dies of")
{
	const auto kill = [this](const char* species, auto prepare)
	{
		TestDinosaur& unit = CreateCalm(species);
		prepare(unit);
		unit.m_afVars[AActiveUnit::VAR_HEALTH] = -1.0f;
		unit.UpdateUnitVariables(0.0f);
		return unit.GetKillCause();
	};
	CHECK(kill("steg", [](TestDinosaur&) {}) == AUnitDinosaur::KILL_CAUSE_NATURAL);
	CHECK(kill("steg", [](TestDinosaur& unit) { unit.MakeSick(DISEASE_TICKS, 1.0f); }) ==
	      AUnitDinosaur::KILL_CAUSE_DISEASE);
	CHECK(kill("steg", [](TestDinosaur& unit) { unit.m_afVars[AActiveUnit::VAR_WATER] = 0.0f; }) ==
	      AUnitDinosaur::KILL_CAUSE_MALNUTRITION);
	CHECK(kill("raptor", [](TestDinosaur& unit) { unit.m_afVars[AActiveUnit::VAR_HUNT] = 0.0f; }) ==
	      AUnitDinosaur::KILL_CAUSE_STRESS);
	CHECK(kill("steg", [](TestDinosaur& unit) { unit.ExecuteOrder_LethalGene(); }) ==
	      AUnitDinosaur::KILL_CAUSE_RETIRED);
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: prey")
{
	TestDinosaur& raptor = CreateCalm("raptor");
	TestDinosaur& steg = CreateCalm("steg");
	CHECK(raptor.AddKillExpScore(1, 0.5f, false));
	CHECK(raptor.GetKillCount() == 1);
	CHECK(raptor.GetKillExpScore() == 0.5f);
	raptor.m_afVars[AActiveUnit::VAR_HUNT] = 0.25f;
	steg.m_afTraits[TRAIT_PREY_VALUE] = 0.5f;
	raptor.m_pTarget = jpog::GetUnitProxy(steg);
	raptor.AddKillExpScore(1, 0.5f, true);
	CHECK(raptor.GetVar(AActiveUnit::VAR_HUNT) == 0.75f);
	raptor.AddKillExpScore(1, 0.5f, true);
	CHECK(raptor.GetVar(AActiveUnit::VAR_HUNT) == 1.0f); // twice its need
	CHECK(raptor.GetKillCount() == 3);
	raptor.m_pTarget = nullptr;
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: rage")
{
	TestDinosaur& raptor = CreateCalm("raptor");
	raptor.MakeStressed();
	CHECK(raptor.GetVar(AActiveUnit::VAR_STRESS) == 1.0f);
	CHECK_FALSE(AUnitDinosaur::MatchIsLiveEnragedDinosaur(&raptor));
	raptor.m_uiPrimaryDrive = DRIVE_STRESS;
	raptor.SetFlags(TestDinosaur::STATE_ENRAGED | TestDinosaur::STATE_RAMPAGING, true);
	CHECK(AUnitDinosaur::MatchIsLiveEnragedCarnivoreDinosaur(&raptor));
	CHECK_FALSE(AUnitDinosaur::MatchIsLiveEnragedHerbivoreDinosaur(&raptor));

	raptor.SetRampageTime(2.0f);
	CHECK(raptor.DecreaseRampageTime(0.5f));
	CHECK(raptor.GetRampageTime() == 1.5f);
	CHECK_FALSE(raptor.IsComatose());
	raptor.SetFlags(TestDinosaur::STATE_RAMPAGING, false);
	CHECK(raptor.IsComatose());
	CHECK_FALSE(AUnitDinosaur::MatchIsLiveEnragedDinosaur(&raptor));
	CHECK_FALSE(raptor.DecreaseRampageTime(2.0f));
	CHECK(raptor.GetRampageTime() == 0.0f);
	CHECK_FALSE(raptor.IsComatose());

	// The calm ones are exhausted during it.
	raptor.SetFlags(TestDinosaur::STATE_ENRAGED, false);
	raptor.SetFlags(TestDinosaur::STATE_RAMPAGING, true);
	CHECK(raptor.IsComatose());
	CHECK(raptor.SetMaxRampageTime(4.0f));
	CHECK_FALSE(raptor.SetMaxRampageTime(0.0f));
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: genes change its speed and its needs")
{
	const float speed = Create("steg").GetUnitSteerTraits()->m_fMaxSpeed;
	const float hunger = Create("steg").m_afDriveRates[0];
	const float tiredness = Create("steg").m_afDriveRates[3];
	AGeneticMod& genes = const_cast<AGeneticMod&>(Dino(STEG).GetDNAMod());
	const AGeneticMod normal = Dino(STEG).GetDefaultDNAMod();
	genes = normal;
	genes.m_aGenes[AGeneticMod::GENE_SPEED] = static_cast<signed char>(normal.m_aGenes[AGeneticMod::GENE_SPEED] - 2);
	genes.m_aGenes[AGeneticMod::GENE_APPETITE] =
	    static_cast<signed char>(normal.m_aGenes[AGeneticMod::GENE_APPETITE] + 4);
	genes.m_aGenes[AGeneticMod::GENE_ENERGY] = static_cast<signed char>(normal.m_aGenes[AGeneticMod::GENE_ENERGY] + 2);
	genes.m_aGenes[AGeneticMod::GENE_LETHAL] = 1;
	TestDinosaur& unit = Create("steg");
	CHECK(unit.GetUnitSteerTraits()->m_fMaxSpeed == 0.75f * speed);
	CHECK(unit.m_afDriveRates[0] == 2.0f * hunger);
	CHECK(unit.m_afDriveRates[3] == tiredness / 2.0f);
	CHECK(unit.HasLethalGene());
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: what the dialogs show")
{
	TestDinosaur& raptor = CreateCalm("raptor");
	AUnit::Statistic statistics[8] = {};
	float values[8] = {};
	unsigned int flags[8] = {};
	raptor.m_afVars[AActiveUnit::VAR_STRESS] = 0.25f;
	raptor.m_afVars[AActiveUnit::VAR_WATER] = 0.0f;
	raptor.GetStats(statistics, values, flags, 8);
	CHECK(values[0] == 0.125f);
	CHECK(values[1] == 0.75f);
	CHECK(values[2] == 0.0f);
	CHECK(values[3] == 1.0f);
	CHECK(values[4] == 0.0f);
	CHECK(values[5] == 0.0f);
	CHECK(values[7] == 0.25f);
	const int expected[] = {1, 6, 7, 3, 2, 0xA, 0, 0xD};
	for (int i = 0; i < 8; ++i)
		CHECK(static_cast<int>(statistics[i]) == expected[i]);
	CHECK(flags[3] == 1); // thirsty
	CHECK(flags[4] == 0);
	CHECK(flags[0] == 0);
	raptor.SetHealthFlash();
	raptor.GetStats(statistics, values, flags, 8);
	CHECK(flags[0] == 1);

	PPropertyValue value;
	raptor.GetDNA(value);
	CHECK(value.GetInteger() == 100);
	raptor.GetLifespan(value);
	CHECK(value.GetFloat() == 7200.0f);
	raptor.GetSpeciesRating(value);
	CHECK(value.GetInteger() == 3);
	raptor.AddKillExpScore(2, 0.0f, false);
	raptor.GetExperience(value);
	CHECK(value.GetInteger() == 2);
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: orders")
{
	TestDinosaur& steg = CreateCalm("steg");
	CHECK(AUnitDinosaur::StaticGetOrders() == steg.GetOrders());
	CHECK_FALSE(steg.IsOrderAllowed_Move());
	g_oRangers.Set(1, 1);
	CHECK(steg.IsOrderAllowed_Move());
	CHECK(steg.IsOrderAllowed_Serum());
	CHECK_FALSE(steg.IsOrderAllowed_Subdue());
	g_oRangers.SetUpgrade(ARangerControllerList::UPGRADE_AUTO_PILOT, true);
	CHECK(steg.IsOrderAllowed_Subdue());
	CHECK(steg.IsOrderAllowed_Vaccinate());
	CHECK(steg.IsOrderAllowed_Heal()); // they can do that from the start
	g_oRangers.SetUpgrade(ARangerControllerList::UPGRADE_HEAL, false);
	CHECK_FALSE(steg.IsOrderAllowed_Heal());
	g_oRangers.SetUpgrade(ARangerControllerList::UPGRADE_HEAL, true);
	CHECK_FALSE(steg.IsOrderAllowed_Retire());
	g_oRangers.SetUpgrade(ARangerControllerList::UPGRADE_RETIRE, true);
	CHECK(steg.IsOrderAllowed_Retire());
	CHECK_FALSE(steg.IsOrderAllowed_LethalGene()); // not researched
	CHECK_FALSE(steg.IsOrderAllowed_Monitor());

	steg.m_afVars[AActiveUnit::VAR_HEALTH] = 0.0f;
	CHECK_FALSE(steg.IsOrderAllowed_Subdue());
	CHECK_FALSE(steg.IsOrderAllowed_Heal());
	CHECK_FALSE(steg.IsOrderAllowed_Retire());
	CHECK(steg.IsOrderAllowed_Move());
	g_oRangers.SetUpgrade(ARangerControllerList::UPGRADE_AUTO_PILOT, false);
	g_oRangers.SetUpgrade(ARangerControllerList::UPGRADE_RETIRE, false);
	g_oRangers.Clear();
}

TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: saves")
{
	TestDinosaur& steg = CreateCalm("steg");
	steg.MakeSick(DISEASE_TICKS, 0.5f);
	steg.AddKillExpScore(3, 0.25f, false);
	steg.SetStuckFlag(true); // not saved
	CHECK(steg.GetStuckFlag());
	TestDinosaur& other = CreateCalm("steg");
	const std::string text = SaveText(folder, [&](ASaveData& data) { steg.Serialise(data); });
	CHECK_FALSE(steg.GetStuckFlag());
	LoadText(folder, [&](ASaveData& data) { other.Deserialise(data); });
	CHECK(other.GetDisease() == DISEASE_TICKS);
	CHECK(other.GetKillCount() == 3);
	CHECK(other.GetKillExpScore() == 0.25f);
	CHECK(text.find("DinoFlags = 2u") != std::string::npos);
	CHECK(Dinos().GetDinoPop() == 2);
}

// Every dinosaur of the saves in the current format. What isn't in this park is left out: the way that it steers, and
// the units that it has seen.
TEST_CASE_FIXTURE(Fixture, "AUnitDinosaur: the original's saves")
{
	const std::filesystem::path saves = std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands";
	if (!std::filesystem::exists(saves))
	{
		MESSAGE("skipped: no original game");
		return;
	}
	const auto getIndent = [](const std::string& line) { return line.find_first_not_of('\t'); };
	const auto erase = [&](std::vector<std::string>& lines, const std::string& name) // a section; gives its place
	{
		const auto first =
		    std::find_if(lines.begin(), lines.end(), [&](const std::string& line)
		                 { return line.size() > name.size() && line.substr(getIndent(line)) == name + " {"; });
		REQUIRE(first != lines.end());
		const std::string end = first->substr(0, getIndent(*first)) + "}";
		return lines.erase(first, std::find(first, lines.end(), end) + 1);
	};

	std::vector<std::string> steer =
	    GetSection(SplitLines(SaveText(folder, [&](ASaveData& data) { Create("steg").Serialise(data); })), "Steer");
	for (std::string& line : steer)
		line.insert(0, "\t");
	steer.insert(steer.begin(), "Steer {");
	steer.emplace_back("}");

	int count = 0;
	for (const auto& entry : std::filesystem::directory_iterator(saves))
	{
		if (entry.path().extension() != ".sav")
			continue;
		std::ifstream file(entry.path(), std::ios::binary);
		const std::vector<std::string> lines =
		    SplitLines(std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()));
		const auto has = [&](const char* line) { return std::find(lines.begin(), lines.end(), line) != lines.end(); };
		if (!has("AUnitDinosaur = 131073u;"))
			continue;
		std::string header;
		for (const std::string& line : lines)
		{
			header += line + "\r\n";
			if (line == "[Data]")
				break;
		}
		for (auto dinos = lines.begin(); dinos != lines.end(); ++dinos)
		{
			if (dinos->size() < 7 || dinos->substr(getIndent(*dinos)) != "Dinos {")
				continue;
			const std::string indent(getIndent(*dinos), '\t');
			auto first = dinos;
			while (getIndent(*first) >= indent.size())
				--first;
			const auto last = std::find(dinos, lines.end(), indent.substr(1) + "}");
			std::vector<std::string> unit;
			for (auto line = first + 1; line != last; ++line)
				unit.push_back(line->substr(indent.size()));
			if (std::find(unit.begin(), unit.end(), "IsDead = 1;") != unit.end())
				continue;
			// Without the name and the number, which the unit manager saves.
			while (unit.front() != "DriveManager {")
				unit.erase(unit.begin());
			const auto place = erase(unit, "Steer");
			for (std::string& line : steer) // it also sets that of the unit
				if (line.rfind("\tSteerLOD = ", 0) == 0)
					line = "\tSteerLOD" + std::find_if(unit.begin(), unit.end(), [](const std::string& other)
					                                   { return other.rfind("SimLOD = ", 0) == 0; })
					                          ->substr(6);
			unit.insert(place, steer.begin(), steer.end());
			std::vector<std::string> expected;
			int skippedUnits = 0;
			for (std::string& line : unit)
			{
				if (line.rfind("\tUnits = ", 0) == 0)
				{
					skippedUnits = 6 * std::stoi(line.substr(9));
					line = "\tUnits = 0;";
				}
				else if (skippedUnits > 0)
				{
					--skippedUnits;
					continue;
				}
				expected.push_back(line);
			}

			std::string text = header + "ARootTask {\r\n";
			for (const std::string& line : expected)
				text += "\t" + line + "\r\n";
			text += "}\r\n";
			folder.Write("test.sav", Bytes(text.begin(), text.end()));
			TestDinosaur& dinosaur = Create("steg");
			LoadText(folder, [&](ASaveData& data) { dinosaur.Deserialise(data); });
			std::vector<std::string> saved = GetSection(
			    SplitLines(SaveText(folder, [&](ASaveData& data) { dinosaur.Serialise(data); })), "ARootTask");
			// The rates depend on the species, and the times on when it was loaded.
			erase(saved, "DriveRates");
			erase(expected, "DriveRates");
			INFO(entry.path().filename().string(), " ", dinos - lines.begin());
			REQUIRE(saved.size() == expected.size());
			for (std::size_t i = 0; i < saved.size(); ++i)
			{
				static const std::regex time("^\t(TimeAdj|Time|TimeStamp) = ");
				static const std::regex longExponent("e([+-])0(\\d\\d)f");
				if (!std::regex_search(saved[i], time))
					CHECK(saved[i] == std::regex_replace(expected[i], longExponent, "e$1$2f"));
			}
			++count;
			units->DestroyAllUnits();
		}
	}
	CHECK(count > 90);
}
