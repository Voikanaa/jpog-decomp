#include "game/ADNAManager.h"
#include "game/AFossilHuntDigSite.h"
#include "game/AFossilHuntGround.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/SpeciesPark.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <set>

using jpog::test::g_aEvents;
using jpog::test::Pooled;
using jpog::test::SpeciesPark;
using Item = ADinoConstants;

namespace
{

enum : int
{
	STEG,
	BRACH,
	RAPTOR,
	TREX
};

constexpr float SEQUENCE_TIME = 60.0f;

} // namespace

TEST_SUITE("ADNAManager")
{
	TEST_CASE("the species come from the game's data")
	{
		SpeciesPark park;
		ADinoList& dinos = park.Dinos();
		REQUIRE(dinos.GetNumDinoTypes() == 4);
		CHECK(dinos.FindDinosaur("Trex") == TREX);
		CHECK(dinos.FindDinosaur("rex") == -1);
		const ADinoInfo& trex = park.Dino(TREX);
		CHECK(trex.GetTypeName() == Pooled("trex"));
		CHECK(trex.GetWorth() == 5);
		CHECK(trex.GetRarity() == Item::RARITY_UNCOMMON);
		CHECK(trex.GetPeriod() == Item::PERIOD_JURASSIC);
		CHECK(trex.IsRequired());
		CHECK_FALSE(trex.IsSpecial());
		CHECK(trex.GetFoodGroup() == 1);
		CHECK(trex.GetSizeGroup() == 1);
		CHECK(park.Dino(BRACH).GetFoodGroup() == 0);
		CHECK(park.Dino(BRACH).GetSizeGroup() == 1);
		CHECK(park.Dino(RAPTOR).GetFoodGroup() == 1);
		CHECK(park.Dino(RAPTOR).GetSizeGroup() == 0);
		CHECK(trex.GetBatchPopulation() == 3);
		CHECK(trex.GetCreationVO() == 1);
		CHECK(trex.GetDNAMod().m_aGenes[AGeneticMod::GENE_AGGRESSION] == 3);
		CHECK(trex.GetDNAMod().m_aGenes[AGeneticMod::GENE_PLAYFULNESS] == -4);
		CHECK(trex.GetDefaultDNAMod().m_aGenes[AGeneticMod::GENE_SPEED] == 1);
		CHECK(trex.GetCommonRatingFromWorth() == 0.0f);

		for (int i = 0; i < 50; ++i)
		{
			const int location = trex.GetRandAcqLocation();
			CHECK((location == 1 || location == 3));
		}
	}

	TEST_CASE("DNA, and what depends on it")
	{
		SpeciesPark park;
		ADinoInfo& trex = park.Dino(TREX);
		trex.SetCRP(30);
		CHECK(trex.GetCRP() == 20);
		CHECK(trex.GetDNALevel() == 100);
		CHECK(trex.GetLifeSpan() == 7200.0f);
		trex.SetCRP(-1);
		CHECK(trex.GetDNALevel() == 0);
		CHECK_FALSE(trex.CanCreateDino());
		CHECK(trex.GetLifeSpan() == 0.0f);
		for (const int percent : {10, 50, 70, 99})
		{
			trex.SetDNA(percent);
			CHECK(trex.GetDNALevel() >= percent);
			CHECK(trex.GetDNALevel() <= percent + 7); // the next whole number of base pairs
		}
		trex.SetCRP(18);
		trex.AddCRP(5);
		CHECK(trex.GetCRP() == 20);
		CHECK(trex.GetLifeSpan(50) == 1800.0f);
		CHECK(trex.GetLifeSpan(75) == 1800.0f + 0.25f * 5400.0f * 0.5f);

		CHECK(trex.GetProductionCost(false) == 4950);
		CHECK(trex.GetProductionCost(true) == 9900);
		CHECK(trex.GetIncubationPeriod(false) == 40.0f);
		CHECK(park.Dino(STEG).GetIncubationPeriod(true) == 5.0f);
	}

	TEST_CASE("the player starts with two species")
	{
		SpeciesPark park;
		ADinoList& dinos = park.Dinos();
		jpog::test::g_bMissionRunning = true;
		dinos.AddInitialDNA();
		CHECK(dinos.GetTotalDNALevelOfAllDinos() == 0);
		jpog::test::g_bMissionRunning = false;
		dinos.AddInitialDNA(); // there are no fossils yet
		CHECK(dinos.GetTotalDNALevelOfAllDinos() == 0);
		CHECK(dinos.GetDinoTypeForAcquisition(Item::ITEM_TYPE_FOSSIL) == -1);

		for (const int i : {STEG, BRACH, RAPTOR})
			park.Dino(i).PutInSelectedSet();
		CHECK(jpog::test::g_aSections == std::vector<std::string>{"steg", "brach", "raptor"});
		dinos.AddInitialDNA();
		std::multiset<bool> canCreate;
		for (const int i : {STEG, BRACH, RAPTOR})
			canCreate.insert(park.Dino(i).CanCreateDino());
		CHECK(canCreate.count(true) == 2);
		CHECK(dinos.GetNumCanCreateDinoTypes() == 2);
		CHECK(dinos.GetNumIncompleteDinoTypes() == 3);
		CHECK(park.Dino(TREX).GetDNALevel() == 0);
		for (int i = 0; i < 20; ++i)
		{
			CHECK(park.Dino(dinos.GetRandomDinoType()).CanCreateDino());
			CHECK(park.Dino(dinos.GetDinoTypeForAcquisition(Item::ITEM_TYPE_AMBER)).IsSelectedSet());
		}
		dinos.CheatGiveValidFullDNA();
		CHECK(dinos.GetNumIncompleteDinoTypes() == 0);
		CHECK(park.Dino(TREX).GetDNALevel() == 0);
		dinos.CheatGiveAllFullDNA();
		CHECK(park.Dino(TREX).IsSelectedSet());
		park.Dino(TREX).RemoveFromSelectedSet();
		CHECK(park.Dino(TREX).GetCRP() == 0);
	}

	TEST_CASE("the population")
	{
		SpeciesPark park;
		ADinoList& dinos = park.Dinos();
		dinos.HaveCreatedDinosaur(BRACH);
		CHECK(jpog::test::g_iMusic == 1);
		CHECK_FALSE(dinos.AtMaximumDinoCapacity());
		dinos.HaveCreatedDinosaur(STEG); // does not interrupt the music
		CHECK(jpog::test::g_iMusic == 1);
		dinos.HaveCreatedDinosaur(TREX);
		CHECK(jpog::test::g_iMusic == 0x16);
		dinos.HaveCreatedDinosaur(RAPTOR);
		CHECK(jpog::test::g_iMusic == 0x10);
		dinos.HaveCreatedDinosaur(TREX); // not the first
		CHECK(jpog::test::g_iMusic == 0x10);
		CHECK(dinos.AtMaximumDinoCapacity());
		CHECK(dinos.GetDinoPop() == 5);
		CHECK(dinos.GetDinoPopForClass(static_cast<Item::DinoClass>(3)) == 2);
		CHECK(dinos.GetDinoPopForGroup(static_cast<Item::DinoClassEatGroup>(1)) == 3);
		CHECK(dinos.GetDinoPopForGroup(static_cast<Item::DinoClassSizeGroup>(0)) == 2);
		CHECK(dinos.GetTotalDinoStarRatingInPark() == 14);
		dinos.RefreshDinoSpeciesCounts();
		CHECK(park.park.statistics.GetStatistic(AParkStatistics::STATISTIC_DINO_SPECIES).GetTotal() == 4.0f);
		CHECK(park.Dino(TREX).BeenInPark());
	}

	TEST_CASE("sorting species")
	{
		SpeciesPark park;
		Toshi::TArray<int> indices(4, 0);
		CHECK_FALSE(park.Dinos().ExpandDinoMask(0x30, indices));
		REQUIRE(park.Dinos().ExpandDinoMask(0xD, indices));
		REQUIRE(indices.GetNumElements() == 3);
		park.Dinos().SortDinoArray(indices, ADinoList::DinoCompareWorthReverse, nullptr);
		CHECK(indices[0] == TREX);
		CHECK(indices[1] == RAPTOR);
		CHECK(indices[2] == STEG);
		park.Dinos().SortDinoArray(indices, ADinoList::DinoCompareWorth, ADinoList::DinoCompareWorth);
		CHECK(indices[0] == STEG);
	}

	TEST_CASE("fossils are stored, sequenced and sold")
	{
		SpeciesPark park;
		ADNAManager& dna = *park.dna;
		park.Dino(TREX).PutInSelectedSet();
		auto* ground = new AFossilHuntGround;
		park.fossilHunt->GetHuntGroundList().InsertTail(ground);
		auto* digSite = new AFossilHuntDigSite(ground);
		ground->GetDigSites().InsertTail(digSite);
		auto* first = new ADNAItem(Item::ITEM_TYPE_FOSSIL, TREX, 3, 0);
		CHECK(first->GetSellValue() == 750 + 5 * 450 * 3);
		CHECK(first->GetBuyValue() == 2 * first->GetSellValue());
		CHECK(first->GetQuality() == 3);
		auto* amber = new ADNAItem(Item::ITEM_TYPE_AMBER, TREX, 5, 0);
		CHECK(amber->GetSellValue() == 1000 + 1750 * 5);
		CHECK(amber->GetQuality() == 3);
		REQUIRE(dna.AddStoredItem(first));
		CHECK(digSite->IsDiggingEnabled());
		REQUIRE(dna.AddStoredItem(amber));
		CHECK(dna.IsStorageFull());
		CHECK_FALSE(digSite->IsDiggingEnabled());
		CHECK(g_aEvents == std::vector<int>{0x65});
		CHECK(dna.GetSequencingProgress() == -1.0f);

		dna.Sequence(first);
		CHECK(digSite->IsDiggingEnabled());
		CHECK(dna.GetSequenceItem() == first);
		CHECK(dna.GetItemsQueued().IsEmpty());
		CHECK(dna.GetSequencingProgress() == 0.0f);
		dna.Sequence(amber);
		CHECK(dna.GetItemsQueued().Begin() == amber);
		dna.MoveUp(amber); // changes places with the one that is sequenced
		CHECK(dna.GetSequenceItem() == amber);
		CHECK(dna.GetItemsQueued().Begin() == first);

		g_aEvents.clear();
		dna.TimeUpdate(SEQUENCE_TIME);
		CHECK(dna.GetSequenceItem() == amber);
		dna.TimeUpdate(SEQUENCE_TIME + 1.0f);
		CHECK(park.Dino(TREX).GetCRP() == 5);
		CHECK(g_aEvents == std::vector<int>{0x9A, 0x98});
		CHECK(dna.GetSequenceItem() == first);

		// Fossils of a species whose DNA is complete are sold.
		REQUIRE(dna.AddStoredItem(new ADNAItem(Item::ITEM_TYPE_FOSSIL, TREX, 1, 0)));
		park.Dino(TREX).SetCRP(18);
		g_aEvents.clear();
		dna.TimeUpdate(SEQUENCE_TIME + 1.0f);
		CHECK(g_aEvents == std::vector<int>{0x9A, 0x6D});
		CHECK(park.park.player.GetPlayerMoney() == 750 + 5 * 450);
		CHECK(dna.GetItemsStored().IsEmpty());
		CHECK(dna.GetSequenceItem() == nullptr);
	}

	TEST_CASE("the market")
	{
		SpeciesPark park;
		ADNAManager& dna = *park.dna;
		dna.UpdateFossilMarket(5); // there is nothing to find
		CHECK(dna.GetMarketItems().IsEmpty());
		park.Dino(STEG).PutInSelectedSet();
		dna.UpdateFossilMarket(5);
		REQUIRE(dna.GetMarketItems().Count() == 3);
		CHECK(g_aEvents == std::vector<int>{0x61});
		ADNAItem* item = dna.GetMarketItems().Begin();
		CHECK(item->GetDinoIndex() == STEG);
		park.park.player.SetInitialMoney(item->GetBuyValue() - 1);
		CHECK_FALSE(dna.Purchase(item));
		park.park.player.CheatGiveMoney(1);
		CHECK(dna.Purchase(item));
		CHECK(park.park.player.GetPlayerMoney() == 0);
		CHECK(dna.GetItemsStored().Begin() == item);
		CHECK(dna.GetMarketItems().Count() == 2);

		// Gold gets cheaper with each sale.
		auto* gold = new ADNAItem(Item::ITEM_TYPE_GOLD, 0, 2, 0);
		REQUIRE(dna.AddStoredItem(gold));
		dna.Sell(gold);
		CHECK(park.park.player.GetPlayerMoney() == 12000);
		gold = new ADNAItem(Item::ITEM_TYPE_GOLD, 0, 2, 0);
		CHECK(dna.GetSellValue(gold) == 9000);
		delete gold;
	}

	TEST_CASE("saving")
	{
		SpeciesPark park;
		park.Dino(TREX).PutInSelectedSet();
		park.Dino(TREX).SetExposed();
		park.Dino(TREX).SetCRP(7);
		park.Dino(TREX).GetDNAMod().m_aGenes[2] = 4;
		for (const int crp : {1, 2})
			REQUIRE(park.dna->AddStoredItem(new ADNAItem(Item::ITEM_TYPE_FOSSIL, TREX, crp, 1)));
		park.dna->Sequence(park.dna->GetItemsStored().Begin());
		ADNAManager other;
		const jpog::test::TemporaryFolder folder("jpog_save_dna");
		SaveText(folder, [&](ASaveData& data) { CHECK(park.dna->Serialise(data)); });
		LoadText(folder, [&](ASaveData& data) { CHECK(other.Deserialise(data)); });
		REQUIRE(other.GetSequenceItem() != nullptr);
		CHECK(other.GetSequenceItem()->GetCRP() == 1);
		REQUIRE(other.GetItemsStored().Count() == 1);
		CHECK(other.GetItemsStored().Begin()->GetCRP() == 2);
		const ADinoInfo& trex = *other.GetDinoList()->GetDinoInfo(TREX);
		CHECK(trex.GetCRP() == 7);
		CHECK(trex.GetDNALevel() == park.Dino(TREX).GetDNALevel());
		CHECK(trex.IsExposed());
		CHECK_FALSE(trex.IsSelectedSet()); // as in the original
		CHECK(trex.GetDNAMod().m_aGenes[2] == 4);
	}

	TEST_CASE("the original's saves")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		jpog::test::OriginalPark park;
		CHECK(jpog::test::CheckOriginalSaves(
		          "ADNAManager", [&](ASaveData& data) { park.dna->Deserialise(data); },
		          [&](ASaveData& data) { park.dna->Serialise(data); }) > 0);
	}
}
