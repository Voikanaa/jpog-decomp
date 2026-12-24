#pragma once

#include "common/layout.h"
#include "game/ADinoInfo.h"
#include "toshi/kernel/containers/TArray.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

class ADNAItem;
class AUnit;

// All species of dinosaurs, and how many of them live in the park (SimJP.exe).
class ADinoList : public Toshi::TObject
{
public:
	typedef int(TSTDCALL* CompareFunction)(const ADinoInfo* a, const ADinoInfo* b);

	ADinoList();
	ADinoList(const ADinoList&) = delete;
	ADinoList& operator=(const ADinoList&) = delete;
	~ADinoList() override;

	Toshi::TClass& GetClass() const override;

	void Create(); // reads Data/DinoList.ini

	int GetNumDinoTypes() const;
	const ADinoInfo* GetDinoInfo(int index) const;
	// -1 if there is none with the name of the type.
	int FindDinosaur(const Toshi::TPCString& type);
	int FindDinosaur(const char* type);

	int GetDinoPop() const;
	int GetMaxDinoPop() const;
	bool AtMaximumDinoCapacity() const;
	int GetDinoPopForClass(ADinoConstants::DinoClass dinoClass) const;
	int GetDinoPopForGroup(ADinoConstants::DinoClassEatGroup group) const;
	int GetDinoPopForGroup(ADinoConstants::DinoClassSizeGroup group) const;
	int GetNumIncompleteDinoTypes() const;
	int GetNumExistingPopulationDinoTypes() const;
	int GetNumCanCreateDinoTypes() const;
	int GetTotalDNALevelOfAllDinos() const;
	int GetTotalDinoStarRatingInPark();
	void RefreshDinoSpeciesCounts(); // for the park's statistics

	// Which species a new fossil or piece of amber is from; -1 if there is none.
	int GetDinoTypeForAcquisition(ADinoConstants::ItemType itemType) const;
	int GetRandomDinoType(); // one that the park can create

	AUnit* SpawnNewDinosaur(int index, const Toshi::TVector3& position, const Toshi::TVector3& facing);
	AUnit* SpawnNewDinosaur(int index);
	void HaveCreatedDinosaur(int index);
	void HaveDestroyedDinosaur(AUnit* unit);

	void ProcessDNAItem(ADNAItem& item);
	void SetDNA(const Toshi::TPCString& type, int percent);
	void AddInitialDNA();
	void CheatGiveAllDNA(int percent);
	void CheatGiveAllInitialDNA();
	void CheatGiveAllFullDNA();
	void CheatGiveValidDNA(int percent); // only for the selected species
	void CheatGiveValidInitialDNA();
	void CheatGiveValidFullDNA();

	// The species whose bit is set; gives whether there are any.
	bool ExpandDinoMask(unsigned int mask, Toshi::TArray<int>& indices);
	// The second function, if any, decides between equal ones.
	void SortDinoArray(Toshi::TArray<int>& indices, CompareFunction compare, CompareFunction compareEqual);
	static int TSTDCALL DinoCompareName(const ADinoInfo* a, const ADinoInfo* b);
	static int TSTDCALL DinoCompareNameReverse(const ADinoInfo* a, const ADinoInfo* b);
	static int TSTDCALL DinoCompareWorth(const ADinoInfo* a, const ADinoInfo* b);
	static int TSTDCALL DinoCompareWorthReverse(const ADinoInfo* a, const ADinoInfo* b);

	void UnloadAllModels();
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

private:
	void LoadDinoList();
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	ADinoInfo m_aDinos[40];
	int m_iNumDinoTypes;
	int m_iPopulation;
	int m_aClassPopulation[ADinoConstants::DINO_CLASS_COUNT];
};

JPOG_ASSERT_SIZE(ADinoList, 0xA1C);
