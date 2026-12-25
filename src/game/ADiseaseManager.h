#pragma once

#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TCString;
class TGUITextureSection;
} // namespace Toshi

class ASaveData;
class PPropertyValue;

enum DISEASE_TYPES : int // our names, after the icons of the vaccines
{
	DISEASE_FLU, // never breaks out
	DISEASE_DINO_BELLY,
	DISEASE_TICKS,
	DISEASE_FLU_2,
	DISEASE_RABIES,
	DISEASE_BUMBLEFOOT,
	DISEASE_GASTRIC_POISONING,
	DISEASE_COUNT
};

namespace jpog
{

struct DiseasedUnit : public Toshi::TNodeList<DiseasedUnit>::TNode
{
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
};

// A disease by its name in the game's data; the first one if there is none with it.
DISEASE_TYPES ReadDisease(const PPropertyValue& name);

// The numbers of the texts of their vaccines.
inline constexpr int DISEASE_TEXTS[DISEASE_COUNT] = {0, 0x3401, 0x3403, 0x3405, 0x3406, 0x3407, 0x3409};

} // namespace jpog

// The diseases of the dinosaurs (SimJP.exe): lets them break out, and remembers which ones and which vaccines the
// player knows.
class ADiseaseManager : public Toshi::TObject
{
public:
	ADiseaseManager();
	ADiseaseManager(const ADiseaseManager&) = delete;
	ADiseaseManager& operator=(const ADiseaseManager&) = delete;
	~ADiseaseManager() override;

	Toshi::TClass& GetClass() const override;

	bool Create();
	void Update(float time);
	bool DiseaseCheck();      // lets one disease break out
	int GetNumDinosToCheck(); // of each species; more in later years
	bool AddDiseasedUnit(unsigned int id);

	void FoundDisease(DISEASE_TYPES disease);
	bool IsDiseaseFound(DISEASE_TYPES disease) const;
	int NumDiseasesFound() const;
	void FoundVaccine(DISEASE_TYPES disease);
	bool IsVaccineFound(DISEASE_TYPES disease) const;
	int NumVaccinesFound() const;
	float GetVaccineCost(DISEASE_TYPES disease) const;
	Toshi::TGUITextureSection* GetDiseaseIconTexture(DISEASE_TYPES disease);

	bool InArray(const int* values, int count, int value);

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

private:
	static const Toshi::TCString m_aoIconName[DISEASE_COUNT];
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fLastCheck; // in game months
	Toshi::TNodeList<jpog::DiseasedUnit> m_oUnits;
	bool m_abDiseaseFound[DISEASE_COUNT];
	bool m_abVaccineFound[DISEASE_COUNT];
	int m_iNumDiseasesFound;
	int m_iNumVaccinesFound;
	Toshi::TGUITextureSection* m_apIcons[DISEASE_COUNT];
};

JPOG_ASSERT_SIZE(ADiseaseManager, 0x4C);
