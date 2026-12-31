// What visitors see of the dinosaurs around a building. Expected values are worked out by hand.

#include "game/AActionValues.h"
#include "game/AEnclosureAnalyser.h"
#include "game/AUnitProxy.h"
#include "game/AVisViewingComponent.h"
#include "game/AVisitorTemptation.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/TestDinosaur.h"
#include "game/TestTerrain.h"
#include "game/TestVisitors.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

using jpog::test::Pooled;
using Toshi::TVector3;
using Visitor = AVisitorInterface;
using enum AQualities::QualityTypes;
using doctest::Approx;

namespace
{

constexpr char PLATFORM[] = R"(Unit { TClass = TestUnit; }
Building { MaxCapacity = 8; }
Traits { Health = 1000; }
Capacity = 10; MinVisitorFee = 1; MaxVisitorFee = 50; InitialVisitorFee = 10; VisitorFeeStep = 2;
ExpectedVisitorFee = 20; BaseQuality = 0.25; RangeQuality = 0.5; BaseDuration = 4; RangeDuration = 2;
PerceptionRange = 40;
)";

enum Species
{
	STEG,
	BRACH,
	RAPTOR,
	TREX
};

constexpr int TEXT_SICK = 0x1067;
constexpr int TEXT_ATTACK_PREY = 4206;
constexpr unsigned char DRIVE_SLEEP = 8;

// Can be found by its number.
struct KnownGuest : private TestBuildingMap, public Guest
{
	KnownGuest() { m_oMap.Store(*this, m_pProxy); }
};

struct Fixture : jpog::test::DinosaurPark, VisitorTypes
{
	Fixture() : VisitorTypes(folder)
	{
		// The game's own values, but the qualities reach their final level after 4 seconds and there is no chance.
		AddConstants(
		    "EAViolentFinalSCMax = .05; EAViolentFinalSCPop = 5; EAViolentFinalLCMax = .1; EAViolentFinalLCPop = 2; "
		    "EANonViolentFinalSHMax = .05; EANonViolentFinalSHPop = 5; EANonViolentFinalLHMax = .1; "
		    "EANonViolentFinalLHPop = 2; EAEnvironmentalFinalRandom = 0; EAEventBaseWeight = .9; "
		    "EAMaxInternalQuality = 3; EAEventSecondDinoStarWeight = .2; EASpecialisedQualityWeight = 1.5; "
		    "EAMarginalisedQualityWeight = .5; EAQualityFallRate = .25; EAQualityRiseRate = .25; "
		    "EAQualityOverBoostRate = .09; EAQualityHighOverBoostRate = .008; EAEventMessageMinTime = 2; "
		    "EAEventMessageMaxTime = 15; EASickDinoModifier = .1; EAAuthBaseLevel = .08; EAAuthDinoEraAffect = .3; "
		    "EAAuthPenaltyWrongEra = 2; EAAuthBuildingAffect = -.2; EAAuthFenceAffect = -.1; EAAuthRoadAffect = -.1; "
		    "EAAuthWaterAffect = .08; EAAuthPaleoTreeAffect = .2; EAAuthModernTreeAffect = .04; "
		    "EAAuthHillAffect = .15; EAAuthHillHeightForAffect = 3; EAOtherMinimizedTrait = .1; "
		    "EAAuthModifierPreferredDino = 3; EAAuthModifierNotPreferredDinoSameEra = .85; "
		    "EAAuthModifierNotPreferredDinoDiffEra = .15; EASurroundingSickNumber = 5; EASurroundingSickWeight = .5; "
		    "EASurroundingCrowdWeight = 1; EACrowdMaximumWeight = .5; DinoCrowdTriggerMessageLevel = .65; "
		    "BinocularRangeUpgrade = 1.5; VisDDinoExpDSat = 1; VisGoodBuildingIncSat = .1; EQMaxDinoStarBase = 22; "
		    "EQMaxDinoStarEnd = 22; EQDinoStarRampStartTime = 1800; EQDinoStarRampEndTime = 3600; EQTimeRate = .035; "
		    "EQNoDinoModifier = .5; ",
		    "EAAuthMaxDinoEraCount = 5; EAAuthMaxBuildingCount = 50; EAAuthMaxFenceCount = 60; "
		    "EAAuthMaxRoadCount = 40; EAAuthMaxWaterCount = 20; EAAuthMaxPaleoTreeCount = 90; "
		    "EAAuthMaxModernTreeCount = 90; EAAuthMaxHillCount = 40; VisWanderCountIncreaseStep = 0; ");
		park.info.Create();
		jpog::test::WriteUnit(folder, "platform.ini", PLATFORM);
		type = units->GetUnitType("platform");
		building = std::make_unique<TestBuilding>(type, 0, 0, 1.0f);
		building->PlaceAt(TVector3(64.0f, 0.0f, 64.0f));
	}

	// Three of them are near.
	void CreateDinosaurs()
	{
		steg = &Create("steg", TVector3(74.0f, 0.0f, 64.0f));
		brach = &Create("brach", TVector3(64.0f, 0.0f, 84.0f));
		raptor = &Create("raptor", TVector3(44.0f, 0.0f, 64.0f));
		trex = &Create("trex", TVector3(100.0f, 0.0f, 100.0f));
	}
	std::unique_ptr<AEnclosureAnalyser> CreateAnalyser()
	{
		auto analyser = std::make_unique<AEnclosureAnalyser>();
		CHECK(analyser->Create(*building, 40.0f, 0.0f));
		return analyser;
	}
	std::unique_ptr<AVisViewingComponent> CreateComponent()
	{
		auto component = std::make_unique<AVisViewingComponent>();
		component->Initialise(*building, type->GetProperties());
		return component;
	}
	static ABaseAccessor& Find(AUnitComponent& component, const char* name)
	{
		// The tables of the components are made with their classes.
		if (!component.GetAccessorTable()->FindAccessor(Pooled(name)))
			AUnitComponent::InitialiseAllToshiStatics();
		ABaseAccessor* accessor = component.GetAccessorTable()->FindAccessor(Pooled(name));
		REQUIRE(accessor != nullptr);
		return *accessor;
	}
	static PPropertyValue Get(AUnitComponent& component, const char* name)
	{
		PPropertyValue value;
		CHECK(Find(component, name).CallAccessGet(&component, value));
		return value;
	}

	AUnitFactoryUnitType* type = nullptr;
	std::unique_ptr<TestBuilding> building;
	TestDinosaur* steg = nullptr;
	TestDinosaur* brach = nullptr;
	TestDinosaur* raptor = nullptr;
	TestDinosaur* trex = nullptr;
};

// The same on flat ground, which dinosaurs need.
struct TerrainFixture : Fixture
{
	TerrainFixture() : terrain(8) { jpog::test::ParkManagerAccess::SetTerrain(&terrain.Get()); }
	~TerrainFixture()
	{
		units->DestroyAllUnits();
		jpog::test::ParkManagerAccess::SetTerrain(nullptr);
	}

	jpog::test::TestTerrain terrain;
};

float GetQuality(const AEnclosureAnalyser& analyser, AQualities::QualityTypes type)
{
	return analyser.GetCurrentQualities().GetValueCapped(type);
}

AHQualities& Qualities(const AEnclosureAnalyser& analyser)
{
	return const_cast<AHQualities&>(analyser.GetCurrentQualities());
}

void SetText(int id, const char* text)
{
	Toshi::TSystem::GetLocale()->Insert(id, Toshi::TSystem::GetWStringPool()->Get(Toshi::TWString(text)));
}

std::string GetText(const Toshi::TLString& text)
{
	return Toshi::TCString(text.GetLocalisedString()).GetString(0);
}

} // namespace

TEST_SUITE("AEnclosureAnalyser")
{
	TEST_CASE_FIXTURE(TerrainFixture, "counts the dinosaurs around it" * doctest::skip(JPOG_TEST_TERRAIN == 0))
	{
		CreateDinosaurs();
		const auto analyser = CreateAnalyser();
		CHECK_FALSE(analyser->DetectedAnyDinosaurs());
		CHECK(analyser->OnUpdate(1.0f));
		CHECK(analyser->GetPerceivedDinosaurs() == (1u << STEG | 1u << BRACH | 1u << RAPTOR));
		CHECK(analyser->GetTotalNumDinosaursDetected() == 3);
		CHECK(analyser->GetTotalWorthDinosaursDetected() == 2 + 4 + 3);
		int counts[4];
		analyser->GetClassIndividualCount(counts);
		for (int i = 0; i < 4; ++i)
		{
			CHECK(counts[i] == (i < 3 ? 1 : 0));
			CHECK(analyser->GetClassIndividualCountSingle(i) == counts[i]);
		}

		Create("steg", TVector3(64.0f, 0.0f, 54.0f));
		CHECK(analyser->OnUpdate(8.0f)); // it looks again only after more than 8 seconds
		CHECK(analyser->GetTotalNumDinosaursDetected() == 3);
		CHECK(analyser->OnUpdate(0.5f));
		CHECK(analyser->GetTotalNumDinosaursDetected() == 4);
		analyser->GetClassSpeciesCount(counts);
		CHECK(counts[0] == 1);
		CHECK(analyser->GetClassIndividualCountSingle(0) == 2);

		analyser->SetPerceptionRadius(60.0f);
		CHECK(analyser->GetPerceptionRadius() == 60.0f);
		analyser->OnUpdate(9.0f);
		CHECK(analyser->GetClassIndividualCountSingle(3) == 1);
	}

	TEST_CASE_FIXTURE(TerrainFixture, "sees only some of them" * doctest::skip(JPOG_TEST_TERRAIN == 0))
	{
		CreateDinosaurs();
		const auto analyser = CreateAnalyser();
		unsigned int expected = 0;
		SUBCASE("in one direction")
		{
			analyser->SetPerceptionDirection(TVector3(1.0f, 0.0f, 0.0f));
			expected = 1u << STEG;
		}
		SUBCASE("awake")
		{
			raptor->m_uiPrimaryDrive = DRIVE_SLEEP;
			analyser->SetOnlyDetectActiveDinos(true);
			expected = 1u << STEG | 1u << BRACH;
		}
		analyser->OnUpdate(1.0f);
		CHECK(analyser->GetPerceivedDinosaurs() == expected);
		analyser->FixQualities(true);
		CHECK(analyser->GetPerceivedDinosaurs() == 0);
		analyser->OnUpdate(9.0f);
		CHECK_FALSE(analyser->DetectedAnyDinosaurs());
		analyser->FixQualities(false);
		analyser->OnUpdate(9.0f);
		CHECK(analyser->DetectedAnyDinosaurs());
	}

	TEST_CASE_FIXTURE(TerrainFixture, "the qualities of the area" * doctest::skip(JPOG_TEST_TERRAIN == 0))
	{
		CreateDinosaurs();
		// It looks at the blocks from (40, 40) to (79, 79): one in every 8x8.
		const auto set = [this](unsigned int x, unsigned int z, unsigned int content)
		{ terrain.Get().SetUIFlags(x, z, content); };
		set(68, 68, ASimJPTerrain::s_uiBuilding);
		set(44, 44, ASimJPTerrain::s_uiFence);
		set(52, 44, ASimJPTerrain::s_uiFence);
		set(60, 44, ASimJPTerrain::s_uiRoad);
		set(68, 44, ASimJPTerrain::s_uiPaleoTree);
		set(76, 44, ASimJPTerrain::s_uiPaleoTree);
		set(44, 52, ASimJPTerrain::s_uiPaleoTree);
		set(52, 52, ASimJPTerrain::s_uiModernTree);
		set(100, 100, ASimJPTerrain::s_uiBuilding);       // too far away
		float environmental = 0.08f + 3.0f * 0.3f / 5.0f; // three species of the same age
		environmental += -0.2f / 50.0f - 2.0f * 0.1f / 60.0f - 0.1f / 40.0f + 3.0f * 0.2f / 90.0f + 0.04f / 90.0f;
		bool isSick = false;
		SUBCASE("healthy dinosaurs")
		{
		}
		SUBCASE("a sick dinosaur")
		{
			REQUIRE(steg->MakeSick(1, 0.5f));
			environmental *= 0.9f; // 1 - 1 / 5 * 0.5
			isSick = true;
		}
		SetText(TEXT_SICK, "Sick");
		const auto analyser = CreateAnalyser();
		analyser->OnUpdate(1.0f);
		analyser->OnUpdate(4.0f);
		CHECK(GetQuality(*analyser, QUALITY_VIOLENT) == Approx(0.05f / 5.0f));
		CHECK(GetQuality(*analyser, QUALITY_NON_VIOLENT) == Approx(0.05f / 5.0f + 0.1f / 2.0f));
		CHECK(GetQuality(*analyser, QUALITY_ENVIRONMENTAL) == Approx(environmental).epsilon(1e-5));
		CHECK(analyser->GetExperienceScore() == Approx((0.07f + environmental) / 3.0f).epsilon(1e-5));
		CHECK(GetText(analyser->GetLastDinosaurEvent()) == (isSick ? "Sick" : ""));

		// What the player chose counts more.
		Qualities(*analyser).SetSpecialisedQuality(QUALITY_NON_VIOLENT);
		CHECK(analyser->GetExperienceScore() == Approx(0.06f * 1.5f));
	}

	TEST_CASE_FIXTURE(TerrainFixture, "hills look natural" * doctest::skip(JPOG_TEST_TERRAIN == 0))
	{
		terrain.SetCliff(64, 4.0f); // two of five columns
		const auto analyser = CreateAnalyser();
		analyser->OnUpdate(1.0f);
		analyser->OnUpdate(4.0f);
		CHECK(GetQuality(*analyser, QUALITY_ENVIRONMENTAL) == Approx(0.08f + 10.0f * 0.15f / 40.0f).epsilon(1e-5));
	}

	TEST_CASE_FIXTURE(TerrainFixture, "something happens" * doctest::skip(JPOG_TEST_TERRAIN == 0))
	{
		CreateDinosaurs();
		SetText(TEXT_ATTACK_PREY, "%1 attacks %2");
		const auto analyser = CreateAnalyser();
		units->ThrowActionEvent(AActionValues::ACTION_ATTACK_PREY, trex, steg); // too far away
		CHECK(GetQuality(*analyser, QUALITY_VIOLENT) == 0.0f);
		CHECK(GetText(analyser->GetLastDinosaurEvent()).empty());

		units->ThrowActionEvent(AActionValues::ACTION_ATTACK_PREY, raptor, steg);
		// The action, how near and how large the raptor is, the stars of both, and the weight of events.
		const float violent = 1.5f * 0.75f * (0.25f * 0.25f + 0.75f) * (3.0f / 5.0f + 0.2f * 2.0f / 5.0f) * 0.9f;
		CHECK(GetQuality(*analyser, QUALITY_VIOLENT) == Approx(violent).epsilon(1e-5));
		CHECK(GetQuality(*analyser, QUALITY_NON_VIOLENT) == 0.0f);
		CHECK(GetQuality(*analyser, QUALITY_ENVIRONMENTAL) == 0.0f);
		const std::string message = GetText(raptor->GetScreenName()) + " attacks " + GetText(steg->GetScreenName());
		CHECK(GetText(analyser->GetLastDinosaurEvent()) == message);

		// The message stays for a while.
		units->ThrowActionEvent(AActionValues::ACTION_ATTACK_PREY, raptor, brach);
		CHECK(GetText(analyser->GetLastDinosaurEvent()) == message);
		analyser->FixQualities(true);
		CHECK(GetText(analyser->GetLastDinosaurEvent()).empty());
		units->ThrowActionEvent(AActionValues::ACTION_ATTACK_PREY, raptor, brach);
		CHECK(GetText(analyser->GetLastDinosaurEvent()).empty());
	}

	TEST_CASE_FIXTURE(TerrainFixture, "finds a dinosaur in a direction" * doctest::skip(JPOG_TEST_TERRAIN == 0))
	{
		CreateDinosaurs();
		const auto analyser = CreateAnalyser();
		const float angle = Toshi::TMath::PI / 4.0f;
		CHECK(analyser->FindDinosaur(TVector3(0.0f, 0.0f, 1.0f), angle, 1.0f) == brach);
		CHECK(analyser->FindDinosaur(TVector3(-1.0f, 0.0f, 0.0f), angle, 1.0f) == raptor);
		CHECK(analyser->FindDinosaur(TVector3(0.0f, 0.0f, -1.0f), angle, 1.0f) == nullptr);
	}

	TEST_CASE_FIXTURE(Fixture, "saving")
	{
		const auto analyser = CreateAnalyser();
		analyser->SetPerceptionDirection(TVector3(0.0f, 0.0f, 1.0f));
		Qualities(*analyser).ApplyHabitatEffect(QUALITY_VIOLENT, 0.5f, 1.0f);
		AEnclosureAnalyser other;
		jpog::test::CheckSaved(*analyser, other);
		CHECK(other.GetPerceptionRadius() == 40.0f);
		CHECK(GetQuality(other, QUALITY_VIOLENT) == 0.5f);
	}
}

TEST_SUITE("AVisViewingComponent")
{
	TEST_CASE_FIXTURE(Fixture, "what it offers")
	{
		const auto platform = CreateComponent();
		CHECK(platform->GetPrimaryVisitorDrive() == Visitor::DRIVE_DINO_EXPERIENCE);
		CHECK(platform->GetEnclosureAnalyser()->GetPerceptionRadius() == 40.0f);
		platform->SetUpgradeBinoculars(PPropertyValue(true));
		CHECK(platform->GetEnclosureAnalyser()->GetPerceptionRadius() == 60.0f);
		platform->SetUpgradeBinoculars(PPropertyValue(false));
		CHECK(platform->GetEnclosureAnalyser()->GetPerceptionRadius() == 40.0f);

		CHECK(platform->GetServiceQuality() == Approx(0.25f + 0.5f * 0.8f * 0.5f));
		AVisitorTemptation temptation;
		platform->AffectTemptation(temptation);
		// It costs 10, and is worth 20 * 0.45: (1 - 10 / 9 / 2) / 2 + 0.5, of which half is for the dinosaurs.
		CHECK(temptation.GetValue(AVisitorTemptation::TYPE_DINO_VIOLENT) == 92);
		Qualities(*platform->GetEnclosureAnalyser()).ApplyHabitatEffect(QUALITY_VIOLENT, 0.75f, 1.0f);
		CHECK(platform->GetServiceQuality() == Approx(0.25f + 0.5f * (0.4f + 0.75f / 3.0f * 0.2f)));
		CHECK(Get(*platform, "ViolentExperience").GetFloat() == 0.75f);
		CHECK(Get(*platform, "NonviolentExperience").GetFloat() == 0.0f);
		CHECK(Get(*platform, "EnvironmentExperience").GetFloat() == 0.0f);
		CHECK(Get(*platform, "ExperienceScore").GetInteger() == 25);
		CHECK(platform->GetDinoHabitatQualities()->GetValueCapped(QUALITY_VIOLENT) == 0.75f);
	}

	TEST_CASE_FIXTURE(Fixture, "how long visitors stay")
	{
		const auto platform = CreateComponent();
		Guest guest;
		CHECK(platform->GetPathCodeForName(Pooled("startviewing")) == 0);
		CHECK(platform->GetPathCodeForName(Pooled("StartWaitViewing")) == 3);
		CHECK(platform->GetPathCodeForName(Pooled("Exit")) == -1);
		CHECK(platform->GetPathExitDelay(guest, 0) == 0.0f);
		CHECK(platform->GetPathExitDelay(guest, 2) == 5.0f); // 4 + 0.5 * 2

		ABaseAccessor& duration = Find(*platform, "Duration");
		CHECK(duration.CallAccessModify(platform.get(), PPropertyValue(1)));
		CHECK(Get(*platform, "Duration").GetFloat() == Approx(0.6f));
		CHECK(duration.CallAccessModify(platform.get(), PPropertyValue(-1)));
		CHECK(Get(*platform, "Duration").GetFloat() == Approx(0.5f));
		platform->SetDuration(PPropertyValue(1.0f));
		CHECK(platform->GetPathExitDelay(guest, 3) == 6.0f);
		bool canDecrease = false;
		bool canIncrease = true;
		CHECK(duration.CallAccessCanModify(platform.get(), canDecrease, canIncrease));
		CHECK(canDecrease);
		CHECK_FALSE(canIncrease);
	}

	TEST_CASE_FIXTURE(TerrainFixture, "visitors watch" * doctest::skip(JPOG_TEST_TERRAIN == 0))
	{
		CreateDinosaurs();
		KnownGuest guest;
		guest.SetExpectedPayment(10);
		const auto platform = CreateComponent();
		CHECK(platform->GetUserAestheticState(guest, 0) == AUnitComponent::AESTHETIC_DISAPPOINTED);
		platform->UnitExitedPath(guest, 0);
		CHECK(guest.m_uiCash == 990);

		const auto getExperience = [&guest]
		{ return guest.GetDinoExperienceQualities()->GetDinosaurExperience(*guest.GetDinoExperienceModifiers()); };
		const float before = getExperience();
		platform->UpdateControl(1.0f);
		CHECK(guest.GetDinoExperienceQualities()->HaveSeenDinoType(BRACH));
		CHECK_FALSE(guest.GetDinoExperienceQualities()->HaveSeenDinoType(TREX));
		const float after = getExperience();
		CHECK(after > before);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_DINO_EXPERIENCE) == after);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_SATISFACTION) == Approx(0.5f + after - before));
		CHECK(platform->GetUserAestheticState(guest, 0) == AUnitComponent::AESTHETIC_NORMAL);
		Qualities(*platform->GetEnclosureAnalyser()).ApplyHabitatEffect(QUALITY_VIOLENT, 0.75f, 1.0f);
		CHECK(platform->GetUserAestheticState(guest, 0) == AUnitComponent::AESTHETIC_IMPRESSED);

		platform->UnitExitedPath(guest, 1);
		platform->UnitExitedPath(guest, 1); // it isn't there any more
		platform->UpdateControl(1.0f);
		CHECK(getExperience() == after);
	}

	TEST_CASE_FIXTURE(Fixture, "more visitors than there is place for")
	{
		const auto platform = CreateComponent();
		std::vector<std::unique_ptr<Guest>> guests;
		for (int i = 0; i < 40; ++i)
			platform->UnitExitedPath(*guests.emplace_back(std::make_unique<Guest>()), 0);
		AVisViewingComponent other;
		other.Initialise(*building, type->GetProperties());
		CHECK(jpog::test::CheckSaved(*platform, other).find("UnitsInAnalyser = 32") != std::string::npos);
	}

	TEST_CASE_FIXTURE(Fixture, "the player closes the building")
	{
		SetText(0x103C, "Open");
		SetText(0x1040, "Closed");
		SetText(0x1041, "Damaged");
		const auto platform = CreateComponent();
		const auto getStatus = [&platform] { return GetText(Get(*platform, "Status").GetTLString()); };
		ABaseAccessor& status = Find(*platform, "Status");
		CHECK(getStatus() == "Open");
		CHECK(status.CallAccessModify(platform.get(), PPropertyValue(1)));
		CHECK(getStatus() == "Closed");
		CHECK(status.CallAccessModify(platform.get(), PPropertyValue(1)));
		CHECK(getStatus() == "Open");
		bool canDecrease = false;
		bool canIncrease = false;
		CHECK(status.CallAccessCanModify(platform.get(), canDecrease, canIncrease));
		CHECK(canIncrease);
		building->SetOverrideFlag(AUnitBuilding::OVERRIDE_DAMAGED);
		CHECK(getStatus() == "Damaged");
		CHECK(status.CallAccessCanModify(platform.get(), canDecrease, canIncrease));
		CHECK_FALSE(canDecrease);
		CHECK_FALSE(canIncrease);
	}

	TEST_CASE_FIXTURE(Fixture, "the original's saves")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		const auto platform = CreateComponent();
		CHECK(jpog::test::CheckOriginalSaves(
		          "AVisViewingComponent", [&](ASaveData& data) { platform->Deserialise(data); },
		          [&](ASaveData& data) { platform->Serialise(data); }, "UnitPtr") > 0);
	}
}
