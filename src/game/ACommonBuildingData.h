#pragma once

#include "common/layout.h"
#include "game/AUnitStaticData.h"

// What all buildings of a type have in common, from the sections "Building" and "Traits" of their file (SimJP.exe).
class ACommonBuildingData : public AUnitStaticData
{
public:
	ACommonBuildingData();
	~ACommonBuildingData() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(const PProperties* properties) override;

	int GetCapacity() const;
	int GetMaxHealth() const;
	float GetCrowdingEffect() const;
	int GetCowerCapacity() const; // how many can hide in it
	// Animations of the staff, -1 if there is none.
	int GetStaffAnimNum() const;
	int GetStaffAnimPlayNormal() const;
	int GetStaffAnimPlayCower() const;
	bool IsDelayedThroughput() const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iCapacity;
	int m_iMaxHealth;
	float m_fCrowdingEffect;
	int m_iCowerCapacity;
	int m_iStaffAnimNum;
	int m_iStaffAnimPlayNormal;
	int m_iStaffAnimPlayCower;
	bool m_bIsDelayedThroughput;
};

JPOG_ASSERT_SIZE(ACommonBuildingData, 0x24);
