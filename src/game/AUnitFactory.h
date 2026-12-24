#pragma once

#include "common/layout.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/kernel/TObject.h"

class AUnit;

// Knows the types of units, and makes units of them (SimJP.exe). A type's file is read when it is first asked for.
class AUnitFactory : public Toshi::TObject
{
public:
	AUnitFactory();
	~AUnitFactory() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Create(const char* unused);

	// Null if there is no such type. The name ignores case.
	AUnitFactoryUnitType* GetUnitType(const Toshi::TPCString& name);
	Toshi::TNodeList<AUnitFactoryUnitType>& GetUnitList();
	void ReloadIniFiles();

	AUnit* CreateUnit(const Toshi::TPCString& typeName);
	AUnit* CreateUnit(AUnitFactoryUnitType& type);
	void DestroyUnit(AUnit* unit); // only counts it

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AUnitFactoryUnitType* FindUnitType(const Toshi::TPCString& name);
	AUnitFactoryUnitType* LoadUnitType(const Toshi::TPCString& name);
	void LoadUnitSteerTraits(AUnitFactoryUnitType& type);
	void LoadCollisionGeom(AUnitFactoryUnitType& type);

	Toshi::TNodeList<AUnitFactoryUnitType> m_oUnitTypes;
};

JPOG_ASSERT_SIZE(AUnitFactory, 0x14);
