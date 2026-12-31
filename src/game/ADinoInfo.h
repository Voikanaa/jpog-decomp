#pragma once

#include "common/layout.h"
#include "game/ADinoConstants.h"
#include "toshi/kernel/TObject.h"

struct AModel;
class ASaveData;
class AUnitFactoryUnitType;

// How the player changed the genes of a species (SimJP.exe): from -4 to 4 for each.
class AGeneticMod
{
public:
	enum Gene // our names, after the names in the game's data
	{
		GENE_AGGRESSION,
		GENE_PLAYFULNESS,
		GENE_APPETITE,
		GENE_ENERGY,
		GENE_SPEED,
		GENE_LETHAL,
		GENE_COUNT
	};

	signed char m_aGenes[GENE_COUNT] = {};
	unsigned short m_uiVersion = 1;
};

JPOG_ASSERT_SIZE(AGeneticMod, 0x8);

namespace jpog
{

void SerialiseMod(const AGeneticMod& mod, ASaveData& data);
void DeserialiseMod(AGeneticMod& mod, ASaveData& data);

} // namespace jpog

// A species of dinosaurs (SimJP.exe): what the game's data says about it, and how much of its DNA the park has.
class ADinoInfo : public Toshi::TObject
{
public:
	ADinoInfo();
	~ADinoInfo() override;

	Toshi::TClass& GetClass() const override;

	const Toshi::TPCString& GetTypeName() const;
	const AUnitFactoryUnitType* GetUnitTypeInfo() const;
	const Toshi::TLString& GetScreenName() const;
	Toshi::TLString GetPeriodName() const;
	Toshi::TLString GetDietName() const;

	ADinoConstants::DinoWorth GetWorth() const;
	ADinoConstants::Period GetPeriod() const;
	ADinoConstants::Rarity GetRarity() const;
	ADinoConstants::DinoClass GetDinoClass() const;
	ADinoConstants::DinoClassEatGroup GetFoodGroup() const;
	ADinoConstants::DinoClassSizeGroup GetSizeGroup() const;
	float GetCommonRatingFromWorth() const; // 1 for the cheapest, 0 for the most valuable
	bool IsRequired() const;
	bool IsSpecial() const; // not from fossils

	// The species whose fossils can be found.
	void PutInSelectedSet();
	void RemoveFromSelectedSet();
	bool IsSelectedSet() const;
	void SetExposed();
	bool IsExposed() const;

	// The DNA that the park has, in base pairs (CRP) and percent.
	void AddCRP(int amount);
	void SetCRP(int crp);
	int GetCRP() const;
	void SetDNA(int percent);
	int GetAmountDNA() const;
	signed char GetDNALevel() const;
	bool CanCreateDino() const;
	const AGeneticMod& GetDNAMod() const;
	AGeneticMod& GetDNAMod();
	const AGeneticMod& GetDefaultDNAMod() const;
	AGeneticMod& GetDefaultDNAMod();

	float GetIncubationPeriod(bool isSuper) const; // seconds
	int GetProductionCost(bool isBatch) const;
	int GetBatchPopulation() const;
	// In seconds, for an amount of DNA; the other variant is for the amount that the park has.
	float GetLifeSpan(signed char dnaLevel) const;
	float GetLifeSpan() const;
	// Where the next fossil comes from.
	ADinoConstants::Location GetRandAcqLocation() const;

	int GetPopulation() const;
	void IncreasePopulation(int count);
	void DecreasePopulation(int count);
	bool BeenInPark() const;

	// The sound at the first one.
	int GetCreationVO() const;
	void SetCreationVO(int sound);

	void SetIndex(int index);
	bool LoadData(const Toshi::TPCString& type);
	void PreCacheModel();
	void UnloadModel();
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

private:
	ADinoInfo(const ADinoInfo& other);
	ADinoInfo& operator=(const ADinoInfo& other);
	void UpdateDNAPercent();
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const signed char INDEX_NONE;
	static signed char s_iShownIndexCount;

	Toshi::TPCString m_sTypeName;
	AUnitFactoryUnitType* m_pUnitType;
	unsigned int m_uiRarity : 2;
	unsigned int m_uiPeriod : 1;
	unsigned int m_uiWorth : 3;
	unsigned int m_uiIsRequired : 1;
	unsigned int m_uiLocation1 : 7; // how many of 100 fossils come from there; the rest from the fourth
	unsigned int m_uiLocation2 : 7;
	unsigned int m_uiLocation3 : 7;
	unsigned int m_uiClass : 2;
	unsigned int m_uiIsSpecial : 1;
	unsigned int m_uiIsSelected : 1;
	unsigned char m_uiIsExposed : 1;
	int m_iCRP;
	signed char m_iDNALevel;
	float m_fLifespan; // hours
	signed char m_i20; // never used
	signed char m_iIndex;
	signed char m_iShownIndex;
	unsigned char m_uiPopulation;
	signed char m_iBatchPopulation;
	bool m_bBeenInPark;
	AGeneticMod m_oDNAMod;
	AGeneticMod m_oDefaultDNAMod;
	int m_iCreationVO;
	const AModel* m_pModel;
};

JPOG_ASSERT_SIZE(ADinoInfo, 0x40);
