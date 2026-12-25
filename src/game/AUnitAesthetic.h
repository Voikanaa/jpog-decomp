#pragma once

#include "game/AVisibleUnit.h"

// Something that only decorates the park (SimJP.exe).
class AUnitAesthetic : public AVisibleUnit
{
public:
	AUnitAesthetic();
	AUnitAesthetic(const AUnitAesthetic&) = delete;
	AUnitAesthetic& operator=(const AUnitAesthetic&) = delete;
	~AUnitAesthetic() override;

	Toshi::TClass& GetClass() const override;
	void UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
JPOG_ASSERT_SIZE(AUnitAesthetic, 0x7C);
