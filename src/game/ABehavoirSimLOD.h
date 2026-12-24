#pragma once

#include "common/layout.h"
#include "game/ADrivesEnumeration.h"
#include "toshi/kernel/TObject.h"

class AActiveUnit;

// What a unit does with its drive while it is far away; the base class does nothing (SimJP.exe).
class ABehavoirSimLOD : public Toshi::TObject
{
public:
	ABehavoirSimLOD();
	~ABehavoirSimLOD() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void UpdateBehaviour(AActiveUnit* unit, ADrivesEnumeration::DRIVES_ENUMERATION drive, float time);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(ABehavoirSimLOD, 4);
