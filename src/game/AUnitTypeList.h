#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

class AUnit;

// Classes of units, each once (SimJP.exe).
class AUnitTypeList : public Toshi::TObject
{
public:
	using List = Toshi::TNodeList<Toshi::TConstNodeWrapper<Toshi::TClass>>; // our name

	AUnitTypeList();
	~AUnitTypeList() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void AddUnitType(const Toshi::TClass& unitClass);
	void AddUnitType(const AUnit& unit);
	// The list's end if it isn't there. The original always gives null, so its lists stay empty; nothing reads them.
	List::Iterator Find(const Toshi::TClass& unitClass);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	List m_oClasses;
};

// Which dinosaurs a visitor has seen. Nothing in the game asks for it.
class AVisitorMemory : public Toshi::TObject
{
public:
	AVisitorMemory();
	~AVisitorMemory() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void SeenDinosaur(const AUnit& dinosaur);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AUnitTypeList m_oSeenDinosaurs;
};

JPOG_ASSERT_SIZE(AUnitTypeList, 0x14);
JPOG_ASSERT_SIZE(AVisitorMemory, 0x18);
