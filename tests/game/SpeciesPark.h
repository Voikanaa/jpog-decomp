#pragma once

// A park with four species of dinosaurs: "steg" and "brach" are herbivores, "raptor" and "trex" carnivores.

#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/AFossilHuntManager.h"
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
	// The units have this class, and more traits and sections in their files.
	explicit SpeciesPark(const std::string& unitClass = "TestUnit", const std::string& traits = "",
	                     const std::string& sections = "")
	    : folder("jpog_species"), sounds(new ASoundManager), unitClass(unitClass), traits(traits), sections(sections)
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
		    "SellPriceModifierSellChangeMax = -.25; DiseasePeriodCheck = 6; "
		    "FossilHuntChanceAmber = 0; FossilHuntMinFailProb = 0; FossilHuntMaxFailProb = 0; "
		    "FossilHuntFailCRPScale = .025; ResearchWorkPerScientist = 1; "
		    "FossilMarketAfterParkOpenDelay = 15; ParkAcquisitionMinPeriod = 900; ParkAcquisitionMaxPeriod = 960; "
		    "ParkStartEsat = 0; ParkEsatDelta = .3; ParkRatingNoVisitorLeech = 3.33333333333333E-04; "
		    "ParkKSatMin = -.1; ParkKSatMax = .1; ParkKFee = 700; ParkKValue = 87500; "
		    "ParkThroughputModifierNoDinos = 1; ParkMaxHelicopterFrequency = 10; ParkMaxHelicopterLoading = 25; "
		    "ParkSBonusEhalf = 200; ParkSBonusMax = .4; ParkTScoreWeight = .1; "
		    "DSATBonusBoostWithTime = 2.77777777777778E-06; MaxDSATBonusBoost = .1; "
		    "DSATDinoBoostWithStarTotal = .01; MaxDSATDinoBoost = .28; ScaleBackDSATOverBestWorth = .5; "
		    "ScaleUpDSATUnderBestWorth = .1; VisEsatModifyVisitorFatality = -.1; ParkSecVisFatalityDrop = .5; "
		    "ParkSecBuildingHealthWeight = .1; ParkSecChangeRate = .01; ParkSecNoVisitorBuildingWeight = .5; "
		    "ParkSecNoVisitorDefaultScore = 0; ParkSecNoVisitorMaxScore = .5; ParkVDistUpdatePeriod = 120; "
		    "ParkVDistNoiseLevel = 0; ParkVDistChangeRate = .001; ParkVDistStartViolent = 1; "
		    "ParkVDistStartNonViolent = 1; ParkVDistStartEnvironmental = 1; ParkVDistStartNeutral = 3; "
		    "ParkVDistBaseViolent = 1; ParkVDistBaseNonViolent = 1; ParkVDistBaseEnvironmental = 1; "
		    "ParkVDistBaseNeutral = 1; BinCleanerWeight = .2; RoadDirtVisitorToCleanerRatio = 8; VisMinDurationInPark "
		    "= 10; }\n"
		    "IntConstants { DinoCompleteGenomeCRP = 20; DinoMinimumHatchableDNA = 50; DinoGiveInitialDNA = 70; "
		    "DinoGive2ndInitialDNA = 50; DinoGiveRestInitialDNA = 10; DinoCostRoundTo = 15; "
		    "FossilStorageMaxItems = 2; FossilMarketMaxItems = 3; FossilHuntMinFossilCRP = 1; "
		    "FossilHuntMaxFossilCRP = 3; FossilHuntMinAmberCRP = 4; FossilHuntMaxAmberCRP = 6; "
		    "DNAItemGoldCRPValue = 6000; DNAItemFossilBaseValue = 750; DNAItemAmberBaseValue = 1000; "
		    "DNAItemAmberCRPValue = 1750; DNAItemDinoRatingValue = 450; MaxDinoPopulation = 2; "
		    "FossilHuntStartNumTeams = 3; FossilHuntMaxNumTeams = 5; FossilHuntBuyTeamBaseCost = 100; "
		    "FossilHuntBuyTeamStepCost = 10; FossilHuntBuyTeamDoublingCost = 1000; FossilHuntDepositThresholdGood = "
		    "10; FossilHuntEquiprobableCRP = 2; "
		    "FossilHuntMinSpeciesDepositCRP = 1; FossilHuntMinGoldDepositCRP = 0; DinoAllocateCRPChunk = 2; "
		    "DinoFossilHunt1StarCRP = 10; DinoFossilHunt2StarCRP = 8; DinoFossilHunt3StarCRP = 6; "
		    "DinoFossilHunt4StarCRP = 4; DinoFossilHunt5StarCRP = 3; "
		    "ParkAcquisitionMinItems = 7; ParkAcquisitionMaxItems = 10; ParkMaxEntryFee = 5000; "
		    "ParkMaxPopulationCap = 100; ParkDensityLowPopulationScaleOff = 12; VisitorFatalityPayout = 5000; "
		    "ParkInstantMoneyFailureLevel = -100000; }\n");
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
		UnitManagerAccess::CreateDiseaseManager(*units);
		dna = std::make_unique<ADNAManager>();
		ParkManagerAccess::SetDNAManager(dna.get());
		fossilHunt = std::make_unique<AFossilHuntManager>();
		ParkManagerAccess::SetFossilHuntManager(fossilHunt.get());
	}

	~SpeciesPark()
	{
		units->DestroyAllUnits();
		fossilHunt.reset();
		dna.reset();
		units.reset();
		// Other tests expect that nothing is set.
		std::string text = constants;
		for (std::size_t i = 0; (i = text.find("= ", i)) != std::string::npos; ++i)
			text.replace(i, text.find(';', i) - i, "= 0");
		SetConstants(text);
		sounds->Delete();
	}

	// Changes one of the constants below.
	void SetConstant(const std::string& name, const std::string& value)
	{
		std::string text = constants;
		const std::size_t start = text.find(" " + name + " = ") + name.size() + 4;
		REQUIRE(start > name.size() + 4);
		SetConstants(text.replace(start, text.find(';', start) - start, value));
	}

	// Adds others: "Name = value; ".
	void AddConstants(const std::string& floats, const std::string& integers)
	{
		std::string text = constants;
		text.insert(text.find("IntConstants { ") + 15, integers);
		text.insert(text.find("FloatConstants { ") + 17, floats);
		SetConstants(text);
	}

	void AddVectors(const std::string& vectors) // the block with those of the game
	{
		SetConstants(constants + vectors);
	}

	ADinoList& Dinos() { return *dna->GetDinoList(); }
	ADinoInfo& Dino(int index) { return const_cast<ADinoInfo&>(*Dinos().GetDinoInfo(index)); }

	TestGameKernel kernel;
	TemporaryFolder folder;
	ASoundManager* sounds;
	ParkManagerAccess park;
	std::unique_ptr<AUnitManager> units;
	std::unique_ptr<ADNAManager> dna;
	std::unique_ptr<AFossilHuntManager> fossilHunt;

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
		const bool isCarnivore = dinoClass >= 2;
		WriteUnit(
		    folder, (std::string(name) + ".ini").c_str(),
		    "Unit { TClass = " + unitClass + "; VOCreation = SFX_ONCE; ScreenName = Unit_" + std::string(name) +
		        "; }\nDinoInfo { Rarity = 1; Flags = 1; Period = 1; Worth = " + std::to_string(worth) +
		        "; Loc1 = 0; Loc2 = 30; Loc3 = 0; Loc4 = 70; Batch = 3; Class = " + std::to_string(dinoClass) +
		        "; }\nTraits { LifeSpan = 2; " + traits + "}\n" + sections +
		        "PerceptionInputs { PInput_Organic = 1; PInput_Repellent = 0; PInput_Meat = 1; PInput_Carnivore = " +
		        (isCarnivore ? "1" : "0") + "; PInput_Herbivore = " + (isCarnivore ? "0" : "1") +
		        "; PInput_Aquatic = 0; PInput_Plant = 0; PInput_MaxSpeed = 0.5; PInput_Size = " +
		        (dinoClass % 2 == 0 ? "0.25" : "0.75") + "; PInput_Offensive = 0.5; }\n" +
		        "DNATraits { Aggression = 0.8; Playfulness = -1; Speed = 0.25; }\n");
	}

	std::string constants;
	std::string unitClass;
	std::string traits;
	std::string sections;
};

// A park with the species of the game. Use it only if the game is there.
class OriginalPark : public SpeciesPark
{
public:
	OriginalPark()
	{
		SetGameFolder(std::filesystem::path(JPOG_ORIGINAL_DIR));
		fossilHunt.reset();
		dna = std::make_unique<ADNAManager>();
		ParkManagerAccess::SetDNAManager(dna.get());
		fossilHunt = std::make_unique<AFossilHuntManager>();
		ParkManagerAccess::SetFossilHuntManager(fossilHunt.get());
	}
	~OriginalPark() { SetGameFolder(folder.Get()); }

	static bool IsAvailable()
	{
		return std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/DinoList.ini");
	}
};

} // namespace jpog::test
