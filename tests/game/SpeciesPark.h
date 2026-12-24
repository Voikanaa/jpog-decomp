#pragma once

// A park with four species of dinosaurs: "steg" and "brach" are herbivores, "raptor" and "trex" carnivores.

#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/AUnitManager.h"
#include "game/TestGameKernel.h"
#include "game/TestParkManagers.h"
#include "game/TestParkState.h"
#include "game/TestSoundManager.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"

#include <memory>
#include <string>

namespace jpog::test
{

class SpeciesPark
{
public:
	SpeciesPark() : folder("jpog_species"), sounds(new ASoundManager)
	{
		SetGameFolder(folder.Get());
		// The game's own values.
		SetConstants(
		    "FloatConstants { CRP2DNAConstant = .4; DinoLifespanMin = 1800; DinoLifespanNonLinearScale = 2; "
		    "DinoLifespanFullJumpProp = .5; DinoCostBaseSH = 500; DinoCostBaseSC = 600; DinoCostBaseLH = 1000; "
		    "DinoCostBaseLC = 1200; DinoCostStarRating = 750; DinoCostExtraBatchRate = .5; "
		    "DinoIncubationPeriodSH = 10; DinoIncubationPeriodLC = 40; DinoIncubationPeriodSuperRate = .5; "
		    "FossilItemAmberChance = .2; FossilItemSpeciesCommonModifier = 1; FossilItemFullDNAModifier = .1; "
		    "FossilItemExposedModifier = 1.5; DNASequenceTime = 60; DNASuperSequencerRate = .5; "
		    "DNAItemPurchasePremium = 2; SellPriceModifierMin = .5; SellPriceModifierMax = 1.5; "
		    "SellPriceModifierStartMin = 1; SellPriceModifierStartMax = 1; SellPriceModifierLowMarketLevel = .8; "
		    "SellPriceModifierHighMarketLevel = 1.2; SellPriceModifierSellChangeMin = -.25; "
		    "SellPriceModifierSellChangeMax = -.25; DiseasePeriodCheck = 6; }\n"
		    "IntConstants { DinoCompleteGenomeCRP = 20; DinoMinimumHatchableDNA = 50; DinoGiveInitialDNA = 70; "
		    "DinoGive2ndInitialDNA = 50; DinoGiveRestInitialDNA = 10; DinoCostRoundTo = 15; "
		    "FossilStorageMaxItems = 2; FossilMarketMaxItems = 3; FossilHuntMinFossilCRP = 1; "
		    "FossilHuntMaxFossilCRP = 3; FossilHuntMinAmberCRP = 4; FossilHuntMaxAmberCRP = 6; "
		    "DNAItemGoldCRPValue = 6000; DNAItemFossilBaseValue = 750; DNAItemAmberBaseValue = 1000; "
		    "DNAItemAmberCRPValue = 1750; DNAItemDinoRatingValue = 450; MaxDinoPopulation = 2; }\n");
		const std::string list = "DinoList = { steg, brach, raptor, trex };\n";
		folder.Write("Data/DinoList.ini", Bytes(list.begin(), list.end()));
		WriteSpecies("steg", 0, 2);
		WriteSpecies("brach", 1, 4);
		WriteSpecies("raptor", 2, 3);
		WriteSpecies("trex", 3, 5);
		g_bMissionRunning = false;
		g_bCheatMode = false;
		g_iActiveCheat = -1;
		g_iMusic = -1;
		g_aSections.clear();
		units = std::make_unique<AUnitManager>();
		dna = std::make_unique<ADNAManager>();
		ParkManagerAccess::SetDNAManager(dna.get());
	}

	~SpeciesPark()
	{
		units->DestroyAllUnits();
		dna.reset();
		units.reset();
		// Other tests expect that nothing is set.
		std::string text = constants;
		for (std::size_t i = 0; (i = text.find("= ", i)) != std::string::npos; ++i)
			text.replace(i, text.find(';', i) - i, "= 0");
		SetConstants(text);
		sounds->Delete();
	}

	ADinoList& Dinos() { return *dna->GetDinoList(); }
	ADinoInfo& Dino(int index) { return const_cast<ADinoInfo&>(*Dinos().GetDinoInfo(index)); }

	TestGameKernel kernel;
	TemporaryFolder folder;
	ASoundManager* sounds;
	ParkManagerAccess park;
	std::unique_ptr<AUnitManager> units;
	std::unique_ptr<ADNAManager> dna;

private:
	void SetConstants(const std::string& text)
	{
		std::filesystem::create_directories(folder.Get() / "Data");
		folder.Write("Data/Constant.ini", Bytes(text.begin(), text.end()));
		AConstants::Initialise();
		constants = text;
	}

	void WriteSpecies(const char* name, int dinoClass, int worth)
	{
		WriteUnit(folder, (std::string(name) + ".ini").c_str(),
		          "Unit { TClass = TestUnit; VOCreation = SFX_ONCE; }\n"
		          "DinoInfo { Rarity = 1; Flags = 1; Period = 1; Worth = " +
		              std::to_string(worth) +
		              "; Loc1 = 0; Loc2 = 30; Loc3 = 0; Loc4 = 70; Batch = 3; Class = " + std::to_string(dinoClass) +
		              "; }\nTraits { LifeSpan = 2; }\n"
		              "DNATraits { Aggression = 0.8; Playfulness = -1; Speed = 0.25; }\n");
	}

	std::string constants;
};

} // namespace jpog::test
