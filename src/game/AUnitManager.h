#pragma once

#include "common/layout.h"
#include "game/AActionValues.h"
#include "game/AUnit.h"
#include "game/AUnitFactory.h"
#include "game/AUnitHash.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/THashMap.h"

class ADiseaseManager;
class AFlockManager;
class ARoadSegment;
class ATerritoryDecalUpdate;
class AUnitBehaviourMgr;
class AUnitBuilding;
class AUnitIcons;
class AUnitNNManager;
class AUnitTerritory;

// A unit in one of the manager's lists.
class AUnitProxyNode : public Toshi::TNodeList<AUnitProxyNode>::TNode
{
public:
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
};

namespace jpog
{

struct UnitTypeNameHash
{
	static unsigned int Hash(const Toshi::TPCString& name);
};

} // namespace jpog

namespace jpog::test
{
struct UnitManagerAccess; // tests create only the managers that need no GUI
}

// Has everything that is in the park (SimJP.exe): makes the units, updates them, saves them and finds them.
class AUnitManager : public Toshi::TTask
{
public:
	enum UnitSortingListType : int // our names
	{
		LIST_DINOSAURS,
		LIST_VISITORS,
		LIST_COUNT
	};

	class AUnitCreationEvent
	{
	public:
		AUnitCreationEvent(AUnit* unit);
		AUnitCreationEvent(const AUnitCreationEvent& other);
		AUnitCreationEvent& operator=(const AUnitCreationEvent& other);

		AUnit* m_pUnit;
	};

	// Something that visitors like to watch.
	class AUnitActionEvent
	{
	public:
		AUnitActionEvent(AActionValues::AActionTypes action, const AUnit* unit, const AUnit* target);
		AUnitActionEvent& operator=(const AUnitActionEvent& other);

		AActionValues::AActionTypes m_eAction;
		const AUnit* m_pUnit;
		const AUnit* m_pTarget;
	};

	using ProximityFunction = bool(TSTDCALL&)(AUnit& unit, float distanceSq, const Toshi::TVector3& position,
	                                          void* user); // our name

	AUnitManager();
	AUnitManager(const AUnitManager&) = delete;
	AUnitManager& operator=(const AUnitManager&) = delete;
	~AUnitManager() override;

	Toshi::TClass& GetClass() const override;

	bool OnCreate() override;
	void OnActivate() override;
	void OnDeactivate() override;
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);
	virtual void SerialiseUID(ASaveData& data);
	virtual void DeserialiseUID(ASaveData& data);

	static AUnitManager* TSTDCALL GetUnitManager(); // or null
	Toshi::TNodeList<AUnit>& GetUnitList();         // with those that are dying
	Toshi::TNodeList<AUnitProxyNode>& GetTypeLookupList(UnitSortingListType type);
	Toshi::TNodeList<AUnitProxyNode>& GetFastLookupList(unsigned char drive); // only filled when a game is loaded
	AUnitFactory* GetUnitFactory();
	ADiseaseManager* GetDiseaseManager();
	AFlockManager* GetFlockManager();
	AUnitIcons* GetUnitIcons();
	AUnitBehaviourMgr* GetBehaviourManager();
	AUnitNNManager* GetNNetManager();
	Toshi::TEmitter<AUnitManager, AUnitCreationEvent>& GetCreationEmitter() { return m_oCreationEmitter; }
	Toshi::TEmitter<AUnitManager, AUnitActionEvent>& GetActionEmitter() { return m_oActionEmitter; }
	AUnitFactoryUnitType* GetUnitType(const Toshi::TPCString& name); // loads it if needed
	AUnitFactoryUnitType* GetUnitType(const char* name);

	AUnit* CreateUnit(const char* type, const Toshi::TVector3& position, const Toshi::TVector3& facing);
	AUnit* CreateUnit(const Toshi::TPCString& type, const Toshi::TVector3& position, const Toshi::TVector3& facing);
	AUnit* CreateUnit(AUnitFactoryUnitType* type, const Toshi::TVector3& position, const Toshi::TVector3& facing);
	// Isn't in the park and so not in the list; it isn't initialised either.
	AUnit* CreateStandAloneUnit(const char* type);
	void DestroyUnit(AUnit* unit); // the next update deletes it
	void DestroyStandAloneUnit(AUnit* unit);
	void DestroyAllUnits();
	void ForceRemoveDyingUnits();
	bool BeenCreated(const Toshi::TPCString& type) const; // whether there ever was one in this game

	// The ids of the units.
	unsigned int GetNextFreeUnitUID();
	AUnit* UnitRetrieveByUID_TempPtr(unsigned int id);
	void UnitRetrieveByUID(unsigned int id, Toshi::TManagedPtr<AUnitProxy>& unit);
	JPOG_CONST_RESULT bool UnitExistsByUID(unsigned int id);
	void UnitStoreByUID(AUnit& unit, Toshi::TManagedPtr<AUnitProxy>& proxy);
	void GetPersistantUnitRef(const AUnit& unit, Toshi::TManagedPtr<AUnitProxy>& proxy);
	void GetPersistantUnitRef(AUnit& unit, Toshi::TManagedPtr<AUnitProxy>& proxy);

	// The units near a place; see AUnitHash.
	void ForceHashUnit(AUnit& unit);
	void ForceHashUnitRelease(AUnit& unit);
	void SetAllUnitTimeStamps(unsigned int time);
	AProxUnit* VicinityHashCompare(const Toshi::TVector3& position, float radius, unsigned int& count, bool is3D,
	                               unsigned int max, bool isExplicit, AUnitHash::Filter filter);
	AProxUnit* UnitHashCompare(AUnit& unit, unsigned int& count, bool is3D, unsigned int max, AUnitHash::Filter filter);
	AUnitBuilding* GetBuildingAtPosition(unsigned int x, unsigned int z); // or null
	// Calls the function for the units of a class within the radius and three times their own, until it returns true.
	// Always returns false.
	bool UnitTypeProximityCheck(const Toshi::TVector3& position, float radius, const Toshi::TClass& unitClass,
	                            ProximityFunction function, void* user);

	unsigned int GetNumUnits(const char* type);
	void FindUnitsInBuilding(const AUnit& building, Toshi::TNodeList<Toshi::TNodeWrapper<AUnit>>& units);
	void FindUnitsOnRoadSegment(const ARoadSegment& segment, Toshi::TNodeList<Toshi::TNodeWrapper<AUnit>>& units);
	// The first at or after the iterator, which then is at the one after it.
	AUnit* FindUnitOfType(const AUnitFactoryUnitType* type, Toshi::TNodeList<AUnit>::Iterator& iterator);
	AUnit* FindClosestUnitOfType(const AUnitFactoryUnitType* type, const Toshi::TVector3& position) const;

	void SetTerritoryDecalUpdate(AUnitTerritory& territory, float amount);
	void RemoveTerritoryDecalUpdate(AUnitTerritory& territory);
	void UpdateTerritoryDecals(float time);

	void SetAllUnitLOD(AUnit::AUnitLOD lod);
	void SetFullSimLOD(bool isFull);
	bool IsFullSimLOD();
	void SetUnitMovementUpdate(bool isOn);
	void SetUnitAestheticUpdate(bool isOn);
	void SetUnitControlUpdate(bool isOn);
	void ThrowActionEvent(AActionValues::AActionTypes action, const AUnit* unit, const AUnit* target);

	void FastLookupInsert(AUnit& unit, unsigned char drive); // does nothing
	void FastLookupRemove(AUnit& unit, unsigned char drive);

	// References to units in saved games.
	void SerialiseUnitProxy(ASaveData& data, Toshi::TManagedPtr<AUnitProxy>& unit);
	void DeserialiseUnitProxy(ASaveData& data, Toshi::TManagedPtr<AUnitProxy>& unit);
	void SerialiseUnitProxyArray(ASaveData& data, Toshi::TManagedPtr<AUnitProxy>* units, int count);
	void DeserialiseUnitProxyArray(ASaveData& data, Toshi::TManagedPtr<AUnitProxy>* units, int count);
	void SerialiseUnitProxyArray(ASaveData& data, Toshi::TArray<Toshi::TManagedPtr<AUnitProxy>>& units);
	void DeserialiseUnitProxyArray(ASaveData& data, Toshi::TArray<Toshi::TManagedPtr<AUnitProxy>>& units);
	void SerialiseUnitProxyList(ASaveData& data, Toshi::TNodeList<AUnitProxyNode>& units);
	void DeserialiseUnitProxyList(ASaveData& data, Toshi::TNodeList<AUnitProxyNode>& units);
	// A pointer that holds the id until all units are loaded and PostDeserialiseLinkUnitPtr is called.
	void SerialiseUnitPtr(ASaveData& data, AUnit* unit);
	void DeserialiseUnitPtr(ASaveData& data, AUnit*& unit);
	void PostDeserialiseLinkUnitPtr(AUnit*& unit);
	void SerialiseTest();
	static float TSTDCALL GetProgressWeight(); // of loading the units

	static Toshi::TClass m_sClass;

protected:
	bool OnUpdate(float time) override;

private:
	friend struct jpog::test::UnitManagerAccess;

	static constexpr int NUM_DRIVES = 26; // our name

	void OnDestroy() override;

	unsigned int GetUnitUID(); // a new one
	AUnit* CreateNonInitUnit(const Toshi::TPCString& type);
	void AttemptFastLookupInsert(AUnit& unit); // does nothing
	void AttemptFastLookupRemove(AUnit& unit);
	void InsertTypeLookup(AUnit& unit);
	void RemoveTypeLookup(AUnit& unit);
	void PreloadUnit(const char* type);
	void PreloadUnits();

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static AUnitManager* ms_pSingleton;

	unsigned int m_uiFlags; // 1: SetFullSimLOD
	AUnitFactory m_oFactory;
	AUnitHash m_oHash;
	AUnitNNManager* m_pNNetManager;
	AUnitBehaviourMgr* m_pBehaviourManager;
	AFlockManager* m_pFlockManager;
	ADiseaseManager* m_pDiseaseManager;
	AUnitIcons* m_pUnitIcons;
	AUIDMap m_oUIDMap;
	unsigned int m_uiNextUID;
	Toshi::TNodeList<AUnit> m_oUnits;
	Toshi::TNodeList<ATerritoryDecalUpdate> m_oTerritoryDecals;
	Toshi::THashMap<Toshi::TPCString, bool, jpog::UnitTypeNameHash> m_oCreatedTypes;
	Toshi::TNodeList<AUnitProxyNode> m_aFastLookup[NUM_DRIVES];
	Toshi::TNodeList<AUnitProxyNode> m_aTypeLookup[LIST_COUNT];
	Toshi::TManagedPtr<AUnitProxy> m_pLastBuilding; // that GetBuildingAtPosition found
	bool m_bControlUpdate;
	bool m_bAestheticUpdate;
	bool m_bMovementUpdate;
	Toshi::TEmitter<AUnitManager, AUnitActionEvent> m_oActionEmitter;
	Toshi::TEmitter<AUnitManager, AUnitCreationEvent> m_oCreationEmitter;
};

JPOG_ASSERT_SIZE(AUnitManager, 0x19280);
