#include "game/AAwardItem.h"
#include "game/AAwardManager.h"
#include "game/AResearchEffect.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/AResearchRequirement.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/SpeciesPark.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using jpog::test::g_aEvents;
using jpog::test::SpeciesPark;
using Toshi::TPCString;

namespace
{

// "Paths" needs nothing, "Gene" and "Vaccine" need units or a disease, "Food" needs one of the first two.
const char* const RESEARCH = R"(
Paths
{
	effect[Feature] = {}; time = 0; price = 0; category = Visitors; icon = x; name = $Paths;
	retractable = true;
}
Gene
{
	requirement[UnitInPark] = { trex, raptor }; effect[BuildUnit] = brach; time = 200; price = 50;
	category = Genetics; icon = x;
}
Food
{
	requirement[Research] = { Paths, Gene }; effect[BuildUnit] = steg; time = 100; price = 40;
	category = Visitors; icon = x; name = $Food; mailavailable = true; mailcomplete = true;
}
Vaccine
{
	requirement[DiseaseFound] = rabies; effect[VaccineFound] = RABIES; effect[SerumFound] = 1; time = 10; price = 5;
	category = Vaccines; icon = x; name = $Vaccine; mailcomplete = true;
}
Never
{
	requirement[ParkRating] = 3; time = 10; price = 5; category = Unknown; icon = x; name = $Never;
}
)";

const char* const AWARDS = R"(
Collector { requirement[DinoInPark] = { steg, trex }; name = $Collector; description = $Collector; multiple = true; }
Shield { requirement[VisitorSafety] = 12; name = $Shield; retractable = true; }
Raptor { requirement[VisitorEntry] { type = 1; count = 500; } name = $Raptor; }
Trophy { requirement[DinoInPark] { unit = raptor; dna = 50; } name = $Trophy; effect[Trophy] = 1; }
)";

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

struct UpdateAccess : AResearchManager
{
	using AResearchManager::OnUpdate;
};

void Update(AResearchManager& research)
{
	(research.*&UpdateAccess::OnUpdate)(0.0f);
}

struct ResearchPark : SpeciesPark
{
	ResearchPark()
	{
		for (const char* title : {"Paths", "Food", "Vaccine", "Never", "Collector", "Shield", "Raptor", "Trophy"})
			Toshi::TSystem::GetLocale()->Insert(title, Toshi::TPWString());
		for (const char* feature : {"Paths", "steg", "brach", "Food"})
			jpog::GetFeatureInfo().SetFeatureAllowed(Name(feature), true);
		SetConstant("ResearchWorkPerScientist", "2");
		std::string text = RESEARCH;
		folder.Write("Data/Research.ini", jpog::test::Bytes(text.begin(), text.end()));
		text = AWARDS;
		folder.Write("Data/Awards.ini", jpog::test::Bytes(text.begin(), text.end()));
		REQUIRE(research.Create());
		research.SetTeamSize(2);
		research.SetTeamSize(1); // with the constant above
		g_aEvents.clear();
	}
	~ResearchPark() { jpog::GetFeatureInfo().ClearAll(); }

	AResearchItem& Item(const char* name)
	{
		AResearchItem* item = research.FindItemByName(Name(name));
		REQUIRE(item != nullptr);
		return *item;
	}
	void AddUnit(const char* type) { units->CreateUnit(type, Toshi::TVector3::VEC_ZERO, Toshi::TVector3::VEC_POSZ); }

	AResearchManager& research = *AParkManager::GetResearchManager();
};

} // namespace

TEST_SUITE("AResearchManager")
{
	TEST_CASE("items become available")
	{
		ResearchPark park;
		CHECK(park.Item("Paths").GetStatus() == AResearchManager::RESEARCH_DONE); // takes no time
		CHECK(park.Item("Paths").IsRetractable());
		CHECK(jpog::GetFeatureInfo().IsFeatureAvailable(Name("Paths")));
		CHECK_FALSE(jpog::GetFeatureInfo().IsFeatureAvailable(Name("steg")));
		const AResearchItem& food = park.Item("Food");
		CHECK(food.GetStatus() == AResearchManager::RESEARCH_AVAILABLE);
		CHECK(food.GetUID() == 3);
		CHECK(food.GetTimeCost() == 100);
		CHECK(food.GetPriceCost() == 40);
		CHECK(food.GetCategory() == AResearchManager::CATEGORY_VISITORS);
		CHECK(food.IsSendMailOnAvail());
		CHECK(food.GetRequirements().Count() == 1);
		CHECK(food.GetEffects().Count() == 1);
		CHECK(park.research.FindItemByUID(3) == &food);
		CHECK(park.research.FindItemByUID(9) == nullptr);
		CHECK(park.research.FindItemByName(Name("steg")) == nullptr);

		CHECK(park.Item("Gene").GetStatus() == AResearchManager::RESEARCH_NOT_AVAILABLE);
		park.AddUnit("raptor");
		CHECK(park.Item("Gene").GetStatus() == AResearchManager::RESEARCH_AVAILABLE);

		CHECK(park.Item("Vaccine").GetStatus() == AResearchManager::RESEARCH_NOT_AVAILABLE);
		park.units->GetDiseaseManager()->FoundDisease(DISEASE_RABIES);
		CHECK(park.Item("Vaccine").GetStatus() == AResearchManager::RESEARCH_AVAILABLE);
		CHECK(park.Item("Never").GetStatus() == AResearchManager::RESEARCH_NOT_AVAILABLE);
		CHECK(park.Item("Never").GetCategory() == AResearchManager::CATEGORY_UNDEFINED);

		// What the mission doesn't allow counts as done.
		jpog::GetFeatureInfo().SetFeatureAllowed(Name("Never"), false);
		CHECK(park.Item("Never").GetStatus() == AResearchManager::RESEARCH_DONE);
	}

	TEST_CASE("categories")
	{
		const ResearchPark park;
		CHECK(park.research.FindItemCategory(Name("Weapons")) == AResearchManager::CATEGORY_WEAPONS);
		CHECK(park.research.FindItemCategory(Name("weapon")) == AResearchManager::CATEGORY_UNDEFINED);
		CHECK(park.research.GetCategoryName(AResearchManager::CATEGORY_SERUMS) == Name("Serums"));
	}

	TEST_CASE("doing research")
	{
		ResearchPark park;
		park.units->GetDiseaseManager()->FoundDisease(DISEASE_RABIES);
		AResearchManager& research = park.research;
		AParkTime& time = park.park.time;
		CHECK(research.GetTeamSize() == 1);
		CHECK(research.GetResearchRate() == 2.0f);
		CHECK(research.GetCurrentProgress() == 0.0f);

		park.park.player.SetInitialMoney(100);
		research.StartResearch(&park.Item("Food"));
		CHECK(research.GetCurrentResearch() == &park.Item("Food"));
		CHECK(park.park.player.GetPlayerMoney() == 60);
		time.IncrementTime(25.0f, true);
		CHECK(research.GetCurrentProgress() == 0.5f);

		// Something else first; it is paid for once.
		research.StartResearch(&park.Item("Vaccine"));
		CHECK(park.park.player.GetPlayerMoney() == 55);
		CHECK(park.Item("Food").GetProgress() == 0.5f);
		Update(research);
		CHECK(park.Item("Vaccine").GetStatus() == AResearchManager::RESEARCH_AVAILABLE);
		time.IncrementTime(5.0f, true);
		g_aEvents.clear();
		Update(research);
		CHECK(park.Item("Vaccine").GetStatus() == AResearchManager::RESEARCH_DONE);
		CHECK(park.units->GetDiseaseManager()->IsVaccineFound(DISEASE_RABIES));
		CHECK(g_aEvents == std::vector<int>{0x74, 0x72});
		CHECK(research.GetCurrentResearch() == nullptr);

		// More scientists keep what is done.
		research.StartResearch(&park.Item("Food"));
		CHECK(park.park.player.GetPlayerMoney() == 55);
		CHECK(research.GetCurrentProgress() == 0.5f);
		research.SetTeamSize(9);
		CHECK(research.GetTeamSize() == 1);
		research.SetTeamSize(5);
		CHECK(research.GetCurrentProgress() == doctest::Approx(0.5f));
		g_aEvents.clear();
		time.IncrementTime(4.9f, true);
		Update(research);
		CHECK(g_aEvents.empty());
		time.IncrementTime(0.2f, true);
		Update(research);
		CHECK(g_aEvents == std::vector<int>{0x70, 0x73});
		CHECK(jpog::GetFeatureInfo().IsFeatureAvailable(Name("steg")));
	}

	TEST_CASE("cheating")
	{
		ResearchPark park;
		park.research.CheatGiveAllResearch();
		CHECK(park.research.GetCompletedItems().Count() == 5);
		CHECK(park.research.GetAvailableItems().IsEmpty());
		CHECK(park.research.GetNotAvailableItems().IsEmpty());
	}

	TEST_CASE("saving")
	{
		ResearchPark park;
		park.research.SetTeamSize(3);
		park.park.player.SetInitialMoney(100);
		park.research.StartResearch(&park.Item("Food"));
		park.park.time.IncrementTime(1.0f, true);
		AResearchManager other;
		REQUIRE(other.Create());
		const std::string text = jpog::test::CheckSaved(park.research, other);
		CHECK(text.find("CompletedList = {Paths}") != std::string::npos);
		REQUIRE(other.GetCurrentResearch() != nullptr);
		CHECK(other.GetCurrentResearch()->GetName() == Name("Food"));
		CHECK(other.GetCurrentResearch()->IsPaidFor());
		CHECK(other.GetTeamSize() == 3);
		CHECK(other.GetCurrentProgress() == doctest::Approx(park.research.GetCurrentProgress()));
	}

	TEST_CASE("the original's saves")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		const jpog::test::OriginalPark park;
		AResearchManager& research = *AParkManager::GetResearchManager();
		REQUIRE(research.Create());
		CHECK(jpog::test::CheckOriginalSaves(
		          "AResearchManager", [&](ASaveData& data) { research.Deserialise(data); },
		          [&](ASaveData& data) { research.Serialise(data); }, "$^",
		          "Gate|SuperHealingCompound") > 0); // these are not in the finished game
	}
}

TEST_SUITE("AAwardManager")
{
	TEST_CASE("getting awards")
	{
		ResearchPark park;
		AAwardManager awards;
		REQUIRE(awards.Create());
		CHECK(awards.GetAvailableItems().Count() == 4);
		const AAwardItem* collector = awards.FindItemByName(Name("Collector"));
		REQUIRE(collector != nullptr);
		CHECK(collector->GetUID() == 1);
		CHECK(collector->GetRequirements().Count() == 1);
		CHECK(collector->GetCategory() == AAwardManager::CATEGORY_UNDEFINED);
		CHECK(awards.FindItemByUID(2)->IsRetractable());
		CHECK(awards.FindItemByUID(4)->GetEffects().Count() == 1);
		CHECK(awards.GetItemStatus(collector) == AAwardManager::AWARD_AVAILABLE);
		park.AddUnit("trex");
		awards.UpdateItems();
		CHECK(awards.GetItemStatus(collector) == AAwardManager::AWARD_RECEIVED);
		CHECK(awards.GetCompletedItems().Count() == 1);

		AAwardManager other;
		REQUIRE(other.Create());
		park.AddUnit("raptor");
		other.UpdateItems();
		const std::string text = jpog::test::CheckSaved(awards, other);
		CHECK(text.find("ArraySize = 1;") != std::string::npos);
		CHECK(other.GetCompletedItems().Count() == 1);

		awards.CheatGiveAllAward();
		CHECK(awards.GetAvailableItems().IsEmpty());
		CHECK(awards.FindItemCategory(Name("Dinosaurs")) == AAwardManager::CATEGORY_DINOSAURS);
		CHECK(awards.GetCategoryName(AAwardManager::CATEGORY_VISITORS) == Name("Visitors"));
	}

	TEST_CASE("the original's saves")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		const jpog::test::OriginalPark park;
		AAwardManager awards;
		REQUIRE(awards.Create());
		CHECK(awards.GetAvailableItems().Count() > 4);
		CHECK(awards.GetCompletedItems().IsEmpty()); // nothing can be reached
		CHECK(jpog::test::CheckOriginalSaves(
		          "AAwardManager", [&](ASaveData& data) { awards.Deserialise(data); },
		          [&](ASaveData& data) { awards.Serialise(data); }) > 0);
	}
}
