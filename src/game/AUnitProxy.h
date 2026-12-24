#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TRefCounted.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"

class AUIDMap;
class AUnit;
class AUnitManager;

// Stands for the unit with an id (SimJP.exe): whoever keeps one notices when the unit is gone, and a loaded game can
// refer to units that are not loaded yet. Held with TManagedPtr; the last one gives it back to its map.
class AUnitProxy : public Toshi::TObject, public Toshi::TRefCounted, public Toshi::TNodeList<AUnitProxy>::TNode
{
	friend class AUIDMap;

public:
	AUnitProxy();
	~AUnitProxy() override;

	Toshi::TClass& GetClass() const override;
	void Delete() override;

	AUnit* GetUnit(); // null if it doesn't exist
	void SetUnit(AUnit* unit);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetUIDMap(AUIDMap& map);

	AUnit* m_pUnit;
	unsigned int m_uiId;
	AUIDMap* m_pMap;
};

JPOG_ASSERT_SIZE(AUnitProxy, 0x20);

// Finds units by their ids. Must outlive all pointers to its proxies.
class AUIDMap : public Toshi::TObject
{
	friend class AUnitProxy;

public:
	AUIDMap();
	~AUIDMap() override;

	Toshi::TClass& GetClass() const override;

	void Create(AUnitManager& units);
	void Store(AUnit& unit, Toshi::TManagedPtr<AUnitProxy>& proxy);        // under its id
	void Retrieve(unsigned int id, Toshi::TManagedPtr<AUnitProxy>& proxy); // makes one if there is none
	AUnit* RetrieveTempPtr(unsigned int id);
	JPOG_CONST_RESULT bool Exists(unsigned int id);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	using Proxies = Toshi::TNodeList<AUnitProxy>;

	JPOG_CONST_RESULT unsigned int HashMap(unsigned int id);
	void Store(AUnit* unit, unsigned int id, Toshi::TManagedPtr<AUnitProxy>& proxy);
	AUnitProxy* NewProxy(Proxies& list);
	void DeleteProxy(AUnitProxy& proxy);

	AUnitManager* m_pUnits;
	Proxies m_aProxies[2048];
	Proxies m_oUnused;
};

JPOG_ASSERT_SIZE(AUIDMap, 0x8018);
