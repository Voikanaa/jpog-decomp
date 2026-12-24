#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

class PProperties;

// What all units of a type have in common, from the .ini files (SimJP.exe).
class AUnitStaticData : public Toshi::TObject
{
public:
	AUnitStaticData();
	~AUnitStaticData() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void Initialise(const PProperties* properties);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AUnitStaticData, 4);
