#include "game/AFossilHuntDigSite.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntManager.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/SpeciesPark.h"
#include "toshi/kernel/TSystem.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <memory>
#include <string>
#include <vector>

using jpog::test::g_aEvents;
using jpog::test::SpeciesPark;
using Toshi::TPCString;

namespace
{

enum Species : int
{
	STEG,
	BRACH,
	RAPTOR,
	TREX
};

const char* const GROUNDS = R"(
Data { all { MaxDinos = -1; BaseCRPLevel = 1; BaseDigTime = 10.0; AlwaysHave5Star = 0; } }
HuntingGround[first]
{
	title = $First; period = Jurassic; location = Asia; matlib = "dinos_morrison_a"; position = {100, 120}; cost = 7; gold = 4;
	reqdinos = { steg }; optdinos = { brach }; auxdinos = { raptor, trex };
	DigSite[river] { type = river; texture = "FslHunt_1"; position = {58, 44}; teams = 3; digtime = 1.0; }
	DigSite[hill] { type = mountain; texture = "FslHunt_2"; position = {1, 2}; gold = 3; digtime = 2.0; }
}
HuntingGround[second]
{
	title = $Second; period = Cretaceous; location = NorthAmerica; position = {1, 1}; reqdinos = { raptor }; linkedtoset = 1;
	matlib = "dinos_morrison_a";
	DigSite[plains] { type = plains; texture = "FslHunt_1"; position = {5, 4}; digtime = 1.0; }
}
HuntingGround[third]
{
	title = $Third; period = Cretaceous; location = Africa; position = {1, 1}; reqdinos = { trex }; matlib = "dinos_flamingcliffs";
	DigSite[plains] { type = plains; texture = "FslHunt_1"; position = {5, 4}; digtime = 1.0; }
}
HuntingGroundSet[set]
{
	grounds = { second, third }; maxchosen = 2; firstchoices[0] = second;
	starrating[0] = RATING; starrating[1] = 3;
}
)";

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

struct FossilPark : SpeciesPark
{
	explicit FossilPark(int firstRating = 2)
	{
		for (const char* title : {"First", "Second", "Third"})
			Toshi::TSystem::GetLocale()->Insert(title, Toshi::TPWString());
		std::string text = GROUNDS;
		text.replace(text.find("RATING"), 6, std::to_string(firstRating));
		folder.Write("Data/FslHunt.ini", jpog::test::Bytes(text.begin(), text.end()));
		REQUIRE(fossilHunt->Create());
		REQUIRE(fossilHunt->GetHuntGroundList().Count() == 3);
	}

	AFossilHuntGround& Ground(const char* name)
	{
		AFossilHuntGround* ground = fossilHunt->FindHuntingGround(Name(name));
		REQUIRE(ground != nullptr);
		return *ground;
	}
	AFossilHuntGroundSet& Set()
	{
		AFossilHuntGroundSet* set = fossilHunt->FindHuntingGroundSet(Name("set"));
		REQUIRE(set != nullptr);
		return *set;
	}
	// Lets one team dig until it finds something.
	void Dig(AFossilHuntGround& ground)
	{
		g_aEvents.clear();
		auto& site = static_cast<AFossilHuntDigSite&>(*ground.GetDigSites().Begin());
		site.SetAllocatedTeams(1);
		ground.OnUpdate(0.0f);
		CHECK(g_aEvents.empty());
		park.time.IncrementTime(10.0f, true);
		ground.OnUpdate(0.0f);
	}
};

std::vector<int> ToVector(const Toshi::TArray<int>& array)
{
	return std::vector<int>(array.Data(), array.Data() + array.GetNumElements());
}

} // namespace

TEST_SUITE("AFossilHunt")
{
	TEST_CASE("reading the hunting grounds")
	{
		FossilPark park;
		AFossilHuntManager& hunt = *park.fossilHunt;
		CHECK(hunt.GetBaseDigTime() == 10.0f);
		CHECK(hunt.GetMaxDinos() == -1);
		CHECK(hunt.GetMaxTeams() == 3);
		CHECK(hunt.IsAtStartTeamSize());

		AFossilHuntGround& first = park.Ground("first");
		CHECK(hunt.GetHuntingGroundForIndex(0) == &first);
		CHECK(hunt.GetIndexForHuntingGround(&park.Ground("third")) == 2);
		CHECK(hunt.GetHuntingGroundForIndex(3) == nullptr);
		CHECK(first.GetPeriod() == ADinoConstants::PERIOD_JURASSIC);
		CHECK(first.GetLocation() == ADinoConstants::LOCATION_ASIA);
		CHECK(first.GetPosition().y == 120.0f);
		CHECK(first.GetUnlockCost() == 7);
		CHECK(first.IsEnabled());
		CHECK_FALSE(first.CanEnter());
		// The optional species, and the auxiliary one that another ground without a set has.
		CHECK(ToVector(first.GetChosenDinos()) == std::vector<int>{STEG, BRACH, TREX});
		CHECK(first.GetOptionalDinos().GetNumElements() == 0);
		CHECK(park.Dino(BRACH).IsSelectedSet());
		CHECK_FALSE(park.Dino(RAPTOR).IsSelectedSet());

		REQUIRE(first.GetDigSites().Count() == 2);
		auto& river = static_cast<AFossilHuntDigSite&>(*first.GetDigSites().Begin());
		auto& hill = static_cast<AFossilHuntDigSite&>(*first.GetDigSites().Last());
		CHECK(river.GetName() == Name("river"));
		CHECK(river.GetLocationType() == AFossilHuntDigSite::LOCATION_RIVER);
		CHECK(hill.GetLocationType() == AFossilHuntDigSite::LOCATION_MOUNTAIN);
		CHECK(river.GetMaxTeams() == 3);
		CHECK(hill.GetMaxTeams() == 2);
		// All of the DNA is somewhere; each site has at least a little.
		const int expected[] = {8, 4, 3};
		for (int i = 0; i < 3; ++i)
		{
			const int a = river.GetContentRatings()[i];
			const int b = hill.GetContentRatings()[i];
			CHECK(std::min(a, b) >= 1);
			CHECK(a + b >= expected[i]);
			CHECK(a + b <= expected[i] + 1);
		}
		CHECK(river.GetContentRatings()[3] + hill.GetContentRatings()[3] == 4 + 3);
		CHECK_FALSE(first.IsExhausted());
	}

	TEST_CASE("the time that teams need")
	{
		FossilPark park;
		AFossilHuntDigSite& site = static_cast<AFossilHuntDigSite&>(*park.Ground("first").GetDigSites().Begin());
		CHECK_FALSE(site.HaveDug());
		CHECK(site.GetCurrentProgress() == 0.0f);
		site.SetAllocatedTeams(1);
		CHECK(site.HaveDug());
		CHECK(site.GetCompletionTime() == 10.0f);
		park.park.time.IncrementTime(4.0f, true);
		CHECK(site.GetCurrentProgress() == doctest::Approx(0.4f));
		site.SetAllocatedTeams(2);
		CHECK(site.GetCurrentProgress() == doctest::Approx(0.4f));
		CHECK(site.GetCompletionTime() == doctest::Approx(4.0f + 3.0f));
		CHECK(park.Ground("first").GetTotalAllocatedTeams() == 2);

		park.fossilHunt->SetDiggingEnabled(false);
		park.park.time.IncrementTime(20.0f, true);
		CHECK(site.GetCurrentProgress() == doctest::Approx(0.4f));
		park.fossilHunt->SetDiggingEnabled(true);
		CHECK(site.GetAllocatedTeams() == 2);
		CHECK(site.GetCompletionTime() == doctest::Approx(24.0f + 3.0f));
		site.SetAllocatedTeams(0);
		CHECK(site.GetCurrentProgress() == doctest::Approx(0.4f));
	}

	TEST_CASE("what is found")
	{
		FossilPark park;
		AFossilHuntGround& ground = park.Ground("third");
		auto& site = static_cast<AFossilHuntDigSite&>(*ground.GetDigSites().Begin());
		CHECK(site.GetContentRatings()[0] == 3);
		CHECK(site.GetQuality() == doctest::Approx(0.3f));

		park.Dig(ground);
		CHECK(g_aEvents == std::vector<int>{0x63});
		REQUIRE(park.dna->GetItemsStored().Count() == 1);
		const ADNAItem* item = park.dna->GetItemsStored().Begin();
		CHECK(item->GetType() == ADinoConstants::ITEM_TYPE_FOSSIL);
		CHECK(item->GetDinoIndex() == TREX);
		CHECK(item->GetCRP() >= 1);
		CHECK(item->GetCRP() <= 3);
		CHECK(site.GetContentRatings()[0] == std::max(3 - item->GetCRP(), 1));

		park.SetConstant("FossilHuntMinFailProb", "1");
		park.SetConstant("FossilHuntMaxFailProb", "1");
		park.Dig(ground);
		CHECK(g_aEvents == std::vector<int>{0x66});
		park.SetConstant("FossilHuntMinFailProb", "0");
		park.SetConstant("FossilHuntMaxFailProb", "0");

		// The DNA is complete: sold at once.
		park.Dino(TREX).SetDNA(100);
		park.Dig(ground);
		CHECK(g_aEvents == std::vector<int>{0x62});
		CHECK(park.park.player.GetPlayerMoney() > 0);
		CHECK(park.dna->GetItemsStored().Count() == 1);

		// The second item fills the storage, so the digging stops.
		park.SetConstant("FossilHuntChanceAmber", "1");
		park.Dig(ground);
		CHECK(g_aEvents == std::vector<int>{0x67, 0x65});
		CHECK(park.dna->GetItemsStored().Last()->GetCRP() >= 4);
		CHECK_FALSE(site.IsDiggingEnabled());
	}

	TEST_CASE("things to sell")
	{
		FossilPark park;
		AFossilHuntGround& ground = park.Ground("first");
		auto& site = static_cast<AFossilHuntDigSite&>(*ground.GetDigSites().Begin());
		int* ratings = site.GetContentRatings();
		std::fill(ratings, ratings + 3, 0);
		ratings[3] = 2;
		for (int left = 1; left >= 0; --left)
		{
			const std::unique_ptr<ADNAItem> item(ground.ExtractMaterial(&site));
			REQUIRE(item != nullptr);
			CHECK_FALSE(item->IsFossilOrAmber());
			CHECK(ratings[3] == left);
		}
		CHECK(site.IsExhausted());
		CHECK(ground.ExtractMaterial(&site) == nullptr);
	}

	TEST_CASE("a better park can unlock more grounds")
	{
		FossilPark park;
		AFossilHuntGroundSet& set = park.Set();
		AFossilHuntGround& second = park.Ground("second");
		CHECK(park.fossilHunt->FindHuntingGroundSetForGround(&second) == &set);
		CHECK(park.fossilHunt->FindHuntingGroundSetForGround(&park.Ground("first")) == nullptr);
		CHECK(set.GetStatus() == AFossilHuntGroundSet::STATUS_LOCKED);
		CHECK_FALSE(park.fossilHunt->AreAllUnlockedSitesExhausted());
		park.park.info.ForceSetEsat(0.3f);
		set.OnUpdate(0.0f);
		CHECK(set.GetStatus() == AFossilHuntGroundSet::STATUS_LOCKED);
		park.park.info.ForceSetEsat(0.4f);
		g_aEvents.clear();
		set.OnUpdate(0.0f);
		CHECK(g_aEvents == std::vector<int>{0x68});
		CHECK(park.fossilHunt->IsAnyHuntingGroundSetsWaitingForUser());

		second.UnlockGround();
		CHECK(jpog::test::g_iMaterialLibrary == 16);
		CHECK(second.CanEnter());
		CHECK(park.Dino(RAPTOR).IsSelectedSet());
		CHECK(park.Dino(RAPTOR).IsExposed());
		set.UserChosen(&second);
		CHECK(set.GetStatus() == AFossilHuntGroundSet::STATUS_LOCKED);
		CHECK(park.fossilHunt->GetHuntingGroundSetNumUnlocked() == 1);
		CHECK(park.fossilHunt->GetHuntingGroundSetMaxUnlocked() == 2);

		// Nothing is left to dig up, so there can be another one before the park is good enough.
		auto& site = static_cast<AFossilHuntDigSite&>(*second.GetDigSites().Begin());
		site.GetContentRatings()[0] = 0;
		g_aEvents.clear();
		set.OnUpdate(0.0f);
		CHECK(g_aEvents == std::vector<int>{0x69});
		set.UserChosen(&second);
		CHECK(set.GetStatus() == AFossilHuntGroundSet::STATUS_COMPLETE);
		CHECK(park.fossilHunt->IsAllHuntingGroundSetsUnlocked());
		CHECK(second.IsEnabled());
		CHECK_FALSE(park.Ground("third").IsEnabled());
	}

	TEST_CASE("a new park has a ground")
	{
		FossilPark park(0);
		CHECK(park.Ground("second").IsUnlocked());
		CHECK(park.Set().GetNumUnlocked() == 1);
	}

	TEST_CASE("saving")
	{
		FossilPark park(0);
		static_cast<AFossilHuntDigSite&>(*park.Ground("second").GetDigSites().Begin()).SetAllocatedTeams(1);
		park.fossilHunt->SetMaxTeams(5);
		AFossilHuntManager other;
		const std::string text = jpog::test::CheckSaved(*park.fossilHunt, other);
		CHECK(text.find("FslHunt_1") != std::string::npos);
		CHECK(other.GetMaxTeams() == 5);
		AFossilHuntGround* second = other.FindHuntingGround(Name("second"));
		REQUIRE(second != nullptr);
		CHECK(second->IsUnlocked());
		CHECK(ToVector(second->GetChosenDinos()) == std::vector<int>{RAPTOR});
		CHECK(second->GetTotalAllocatedTeams() == 1);
		CHECK_FALSE(other.FindHuntingGround(Name("first"))->IsUnlocked());

		// Missions unlock some of them.
		jpog::test::g_sUnlockedGround = "first";
		AFossilHuntManager third;
		const jpog::test::TemporaryFolder folder("jpog_fossils");
		jpog::test::SaveText(folder, [&](ASaveData& data) { park.fossilHunt->Serialise(data); });
		jpog::test::LoadText(folder, [&](ASaveData& data) { third.Deserialise(data); });
		CHECK(third.FindHuntingGround(Name("first"))->IsUnlocked());
	}

	TEST_CASE("the original's saves")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		jpog::test::OriginalPark park;
		CHECK(jpog::test::CheckOriginalSaves(
		          "AFossilHuntManager", [&](ASaveData& data) { park.fossilHunt->Deserialise(data); },
		          [&](ASaveData& data) { park.fossilHunt->Serialise(data); }) > 0);
	}
}
