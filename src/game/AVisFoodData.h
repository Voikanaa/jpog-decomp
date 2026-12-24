#pragma once

#include "common/layout.h"
#include "game/AVisData.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace jpog
{

struct FoodType
{
	Toshi::TLString m_sScreenName;
	Toshi::TPCString m_sCodeName;
	float m_fDelay;
	int m_iCost;
	float m_fQuality;
};

} // namespace jpog

// What a type of food stall sells (SimJP.exe).
class AVisFoodData : public AVisData
{
public:
	AVisFoodData();
	~AVisFoodData() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(const PProperties* properties) override;

	// How often, and how many visitors leave the stall.
	int GetNumReleased();
	int GetMaxReleasedForTrigger();
	int GetMaxReleasedHardLimit();
	float GetMinActualFrequency();
	float GetMaxActualFrequency();

	bool IsIndexValid(int index) const;
	int GetNumFoodTypes() const;
	const Toshi::TLString& GetFoodTypeScreenName(int index) const;
	const Toshi::TPCString& GetFoodTypeCodeName(int index) const;
	float GetFoodTypeDelay(int index) const;
	int GetFoodTypeCost(int index) const;
	float GetFoodTypeQuality(int index) const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iNumFoodTypes;
	int m_iNumReleased;
	int m_iMaxReleasedForTrigger;
	int m_iMaxReleasedHardLimit;
	float m_fMinActualFrequency;
	float m_fMaxActualFrequency;
	float m_fUnused; // Initialise sets it to 1
	jpog::FoodType m_aFoodTypes[5];
};

JPOG_ASSERT_SIZE(AVisFoodData, 0xDC);
