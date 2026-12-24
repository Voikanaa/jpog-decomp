#pragma once

#include "common/layout.h"
#include "game/AUnitStaticData.h"
#include "toshi/kernel/TLocale.h"

class AUnit;

// What all attractions of a type have in common: how many visitors fit in, what they pay, how good it is (SimJP.exe).
class AVisData : public AUnitStaticData
{
public:
	AVisData();
	~AVisData() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(const PProperties* properties) override;
	void InitialiseNames(AUnit& unit); // from the texts "Unit_<type>_uname_0" to 3

	float GetDegTimeRate() const;    // how fast it wears out, by time
	float GetDegVisitorRate() const; // how fast it wears out, by visitors
	int GetMinVisitorCapacity() const;
	int GetMaxVisitorCapacity() const;
	int GetInitialVisitorCapacity() const;
	int GetVisitorCapacityStep() const;
	int GetMinVisitorFee() const;
	int GetMaxVisitorFee() const;
	int GetInitialVisitorFee() const;
	int GetVisitorFeeStep() const;
	int GetExpectedVisitorFee() const;
	float GetBaseQuality() const;
	float GetRangeQuality() const;
	float GetBaseDuration() const;
	float GetRangeDuration() const;

	const Toshi::TLString& GetAttractionName(int index) const; // the names that the player can choose from

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fDegTimeRate;
	float m_fDegVisitorRate;
	int m_iMinVisitorCapacity;
	int m_iMaxVisitorCapacity;
	int m_iInitialVisitorCapacity;
	int m_iVisitorCapacityStep;
	int m_iMinVisitorFee;
	int m_iMaxVisitorFee;
	int m_iInitialVisitorFee;
	int m_iVisitorFeeStep;
	int m_iExpectedVisitorFee;
	float m_fBaseQuality;
	float m_fRangeQuality;
	float m_fBaseDuration;
	float m_fRangeDuration;
	Toshi::TLString m_aNames[4];
	int m_aUnused[3]; // the constructor sets them to -1
};

JPOG_ASSERT_SIZE(AVisData, 0x5C);
