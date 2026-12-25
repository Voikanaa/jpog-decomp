#include "game/AUnitManager.h"

#include "game/AAnimationSystem.h"
#include "game/ADiseaseManager.h"
#include "game/AFlockManager.h"
#include "game/ARoadSegment.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/ATerritoryDecalUpdate.h"
#include "game/AUnitBehaviourMgr.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitIcons.h"
#include "game/AUnitNNManager.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TManagedPtr;
using Toshi::TNodeList;
using Toshi::TNodeWrapper;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TTask;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(AUnitManager, TTask, 0x40000)

AUnitManager* AUnitManager::ms_pSingleton = nullptr;

namespace
{

// After this many units, loading shows progress: half of what is left.
constexpr int UNITS_PER_PROGRESS = 21;

void AddProxy(TNodeList<AUnitProxyNode>& list, const TManagedPtr<AUnitProxy>& unit)
{
	auto* node = new AUnitProxyNode;
	node->m_pUnit = unit;
	list.InsertTail(node);
}

bool RemoveProxy(TNodeList<AUnitProxyNode>& list, const AUnit& unit)
{
	for (AUnitProxyNode* node = list.Begin(); node != list.End(); node = node->Next())
	{
		if (AUnit::GetUnitFromProxy(node->m_pUnit) == &unit)
		{
			list.Remove(node);
			delete node;
			return true;
		}
	}
	return false;
}

} // namespace

unsigned int jpog::UnitTypeNameHash::Hash(const TPCString& name)
{
	return TSystem::HashString(name.GetCString().GetString(0));
}

AUnitManager::AUnitCreationEvent::AUnitCreationEvent(AUnit* unit) : m_pUnit(unit)
{
}

AUnitManager::AUnitCreationEvent::AUnitCreationEvent(const AUnitCreationEvent& other) = default;

AUnitManager::AUnitCreationEvent& AUnitManager::AUnitCreationEvent::operator=(const AUnitCreationEvent& other) =
    default;

AUnitManager::AUnitActionEvent::AUnitActionEvent(AActionValues::AActionTypes action, const AUnit* unit,
                                                 const AUnit* target)
    : m_eAction(action), m_pUnit(unit), m_pTarget(target)
{
}

AUnitManager::AUnitActionEvent& AUnitManager::AUnitActionEvent::operator=(const AUnitActionEvent& other) = default;

AUnitManager::AUnitManager()
    : m_uiFlags(0), m_pNNetManager(nullptr), m_pBehaviourManager(nullptr), m_pFlockManager(nullptr),
      m_pDiseaseManager(nullptr), m_pUnitIcons(nullptr), m_uiNextUID(1), m_bControlUpdate(true),
      m_bAestheticUpdate(true), m_bMovementUpdate(true), m_oActionEmitter(this), m_oCreationEmitter(this)
{
	ms_pSingleton = this;
}

AUnitManager::~AUnitManager()
{
	ms_pSingleton = nullptr;
	m_oTerritoryDecals.DeleteAll();
	delete m_pNNetManager;
	delete m_pBehaviourManager;
	delete m_pFlockManager;
	delete m_pDiseaseManager;
	delete m_pUnitIcons;
	AVisitorInterface::LeaveInGameState();
}

bool AUnitManager::OnCreate()
{
	if (!m_pNNetManager)
	{
		m_pNNetManager = new AUnitNNManager;
		m_pNNetManager->Create();
	}
	if (!m_pBehaviourManager)
	{
		m_pBehaviourManager = new AUnitBehaviourMgr;
		m_pBehaviourManager->Create();
	}
	if (!m_pFlockManager)
	{
		m_pFlockManager = new AFlockManager;
		m_pFlockManager->Create();
	}
	if (!m_pDiseaseManager)
	{
		m_pDiseaseManager = new ADiseaseManager;
		m_pDiseaseManager->Create();
	}
	if (!m_pUnitIcons)
	{
		m_pUnitIcons = new AUnitIcons;
		m_pUnitIcons->Create();
	}
	m_oFactory.Create("Data/Units");
	m_oUIDMap.Create(*this);
	m_oHash.Create(*this, 1500.0f, 1500.0f, 12, 12);
	PreloadUnits();
	return TTask::OnCreate();
}

void AUnitManager::OnDestroy()
{
	DestroyAllUnits();
}

void AUnitManager::OnActivate()
{
	TTask::OnActivate();
}

void AUnitManager::OnDeactivate()
{
	TTask::OnDeactivate();
}

bool AUnitManager::OnUpdate(float time)
{
	AVisitorInterface::StaticUpdate(time);
	if (m_bControlUpdate)
	{
		m_pDiseaseManager->Update(time);
		for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
		{
			if (unit->IsControl())
				unit->Imp_UpdateControl(time);
		}
	}
	if (m_bMovementUpdate)
	{
		for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
		{
			if (unit->IsMovement() && unit->Imp_UpdateMovement(time) && unit->IsHashing() && !unit->IsDying())
				m_oHash.UnitHash(*unit, unit->IsHashException());
		}
	}
	if (m_bAestheticUpdate)
	{
		// The original also asks the renderer for the view's planes, but doesn't use them.
		for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
		{
			if (unit->IsAesthetics())
				unit->Imp_UpdateAesthetics(time);
		}
	}
	UpdateTerritoryDecals(time);
	if (m_bMovementUpdate)
	{
		m_pFlockManager->Update(time);
		ASteerManager::GetSteerManager()->OnUpdate(time);
	}
	ForceRemoveDyingUnits();
	m_pFlockManager->RenderDebugData();
	return TTask::OnUpdate(time);
}

AUnitManager* AUnitManager::GetUnitManager()
{
	return ms_pSingleton;
}

TNodeList<AUnit>& AUnitManager::GetUnitList()
{
	return m_oUnits;
}

TNodeList<AUnitProxyNode>& AUnitManager::GetTypeLookupList(UnitSortingListType type)
{
	return m_aTypeLookup[type];
}

TNodeList<AUnitProxyNode>& AUnitManager::GetFastLookupList(unsigned char drive)
{
	return m_aFastLookup[drive];
}

AUnitFactory* AUnitManager::GetUnitFactory()
{
	return &m_oFactory;
}

ADiseaseManager* AUnitManager::GetDiseaseManager()
{
	return m_pDiseaseManager;
}

AFlockManager* AUnitManager::GetFlockManager()
{
	return m_pFlockManager;
}

AUnitIcons* AUnitManager::GetUnitIcons()
{
	return m_pUnitIcons;
}

AUnitBehaviourMgr* AUnitManager::GetBehaviourManager()
{
	return m_pBehaviourManager;
}

AUnitNNManager* AUnitManager::GetNNetManager()
{
	return m_pNNetManager;
}

AUnitFactoryUnitType* AUnitManager::GetUnitType(const TPCString& name)
{
	return m_oFactory.GetUnitType(name);
}

AUnitFactoryUnitType* AUnitManager::GetUnitType(const char* name)
{
	return m_oFactory.GetUnitType(TSystem::GetCStringPool()->Get(name));
}

AUnit* AUnitManager::CreateUnit(const char* type, const TVector3& position, const TVector3& facing)
{
	return CreateUnit(TSystem::GetCStringPool()->Get(type), position, facing);
}

AUnit* AUnitManager::CreateUnit(AUnitFactoryUnitType* type, const TVector3& position, const TVector3& facing)
{
	return CreateUnit(type->GetTypeName(), position, facing);
}

AUnit* AUnitManager::CreateUnit(const TPCString& type, const TVector3& position, const TVector3& facing)
{
	AUnit* unit = CreateNonInitUnit(type); // the original doesn't expect null
	unit->InitialiseUnit(position, facing);
	unit->OnPostCreate();
	AUnitCreationEvent event(unit);
	m_oCreationEmitter.Throw(&event);
	InsertTypeLookup(*unit);
	return unit;
}

AUnit* AUnitManager::CreateNonInitUnit(const TPCString& type)
{
	// "vpsm..." and "vpsf..." are visitors of an old type.
	TPCString name = type;
	const Toshi::TCString& text = name.GetCString();
	if (text.Length() > 4 && text[0] == 'v' && text[1] == 'p' && text[2] == 's' && (text[3] == 'm' || text[3] == 'f'))
	{
		Toshi::TCString newName(text);
		newName[1] = 'i';
		name = TSystem::GetCStringPool()->Get(newName);
	}

	AUnitFactoryUnitType* unitType = m_oFactory.GetUnitType(name);
	AUnit* unit = unitType ? m_oFactory.CreateUnit(*unitType) : nullptr;
	if (!unit)
		return nullptr;
	unit->SetUnitManagerPtr(this);
	unit->SetUID(GetUnitUID());
	m_oUIDMap.Store(*unit, unit->m_pProxy);
	m_oUnits.InsertTail(unit);
	if (!unit->OnCreate())
	{
		m_oUnits.Remove(unit);
		delete unit;
		return nullptr;
	}
	if (unit->IsHashing() && unit->GetSteerPointer())
		m_oHash.UnitHash(*unit, unit->IsHashException());
	m_oCreatedTypes.Insert(name, true);
	AttemptFastLookupInsert(*unit);
	return unit;
}

AUnit* AUnitManager::CreateStandAloneUnit(const char* type)
{
	AUnitFactoryUnitType* unitType = GetUnitType(type);
	AUnit* unit = unitType ? m_oFactory.CreateUnit(*unitType) : nullptr;
	if (!unit)
		return nullptr;
	unit->SetUnitManagerPtr(this);
	unit->SetUID(GetUnitUID());
	m_oUIDMap.Store(*unit, unit->m_pProxy);
	if (!unit->OnCreate())
	{
		delete unit;
		return nullptr;
	}
	return unit;
}

void AUnitManager::DestroyUnit(AUnit* unit)
{
	if (!unit || unit->IsDying())
		return;
	jpog::StopOwnedParticles(*unit);
	RemoveTypeLookup(*unit);
	AttemptFastLookupRemove(*unit);
	m_oHash.UnitRelease(*unit);
	DestroyStandAloneUnit(unit);
}

void AUnitManager::DestroyStandAloneUnit(AUnit* unit)
{
	if (!unit || unit->IsDying())
		return;
	unit->OnDestroy();
	unit->m_pProxy->SetUnit(nullptr);
	m_oFactory.DestroyUnit(unit);
}

void AUnitManager::DestroyAllUnits()
{
	m_pLastBuilding.Release();
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
		DestroyUnit(unit);
	m_oUnits.DeleteAll();
}

void AUnitManager::ForceRemoveDyingUnits()
{
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End();)
	{
		AUnit* next = unit->Next();
		if (unit->IsDying())
		{
			m_oUnits.Remove(unit);
			delete unit;
		}
		unit = next;
	}
}

bool AUnitManager::BeenCreated(const TPCString& type) const
{
	return m_oCreatedTypes.Contains(type);
}

unsigned int AUnitManager::GetUnitUID()
{
	return m_uiNextUID++;
}

unsigned int AUnitManager::GetNextFreeUnitUID()
{
	return m_uiNextUID;
}

AUnit* AUnitManager::UnitRetrieveByUID_TempPtr(unsigned int id)
{
	return m_oUIDMap.RetrieveTempPtr(id);
}

void AUnitManager::UnitRetrieveByUID(unsigned int id, TManagedPtr<AUnitProxy>& unit)
{
	m_oUIDMap.Retrieve(id, unit);
}

JPOG_CONST_RESULT bool AUnitManager::UnitExistsByUID(unsigned int id)
{
	return m_oUIDMap.Exists(id);
}

void AUnitManager::UnitStoreByUID(AUnit& unit, TManagedPtr<AUnitProxy>& proxy)
{
	m_oUIDMap.Store(unit, proxy);
}

void AUnitManager::GetPersistantUnitRef(const AUnit& unit, TManagedPtr<AUnitProxy>& proxy)
{
	proxy = unit.m_pProxy;
}

void AUnitManager::GetPersistantUnitRef(AUnit& unit, TManagedPtr<AUnitProxy>& proxy)
{
	proxy = unit.m_pProxy;
}

void AUnitManager::ForceHashUnit(AUnit& unit)
{
	m_oHash.UnitHash(unit, unit.IsHashException());
}

void AUnitManager::ForceHashUnitRelease(AUnit& unit)
{
	m_oHash.UnitRelease(unit);
}

void AUnitManager::SetAllUnitTimeStamps(unsigned int time)
{
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (!unit->IsDying())
			unit->SetHashTimeStamp(time);
	}
}

AProxUnit* AUnitManager::VicinityHashCompare(const TVector3& position, float radius, unsigned int& count, bool is3D,
                                             unsigned int max, bool isExplicit, AUnitHash::Filter filter)
{
	return m_oHash.VicinityHashCompare(position, radius, count, is3D, max, isExplicit, filter);
}

AProxUnit* AUnitManager::UnitHashCompare(AUnit& unit, unsigned int& count, bool is3D, unsigned int max,
                                         AUnitHash::Filter filter)
{
	return m_oHash.UnitHashCompare(unit, count, is3D, max, filter);
}

AUnitBuilding* AUnitManager::GetBuildingAtPosition(unsigned int x, unsigned int z)
{
	const auto isAt = [&](AUnit& building)
	{
		const TVector2& halfSize = static_cast<AUnitBuilding&>(building).GetHalfFootPrint();
		const TVector3 centre = building.GetSteer().GetPosition();
		const auto positionX = static_cast<float>(x);
		const auto positionZ = static_cast<float>(z);
		return positionX >= centre.x - halfSize.x && positionX <= centre.x + halfSize.x &&
		       positionZ >= centre.z - halfSize.y && positionZ <= centre.z + halfSize.y;
	};
	// Often the same one again.
	AUnit* last = AUnit::GetUnitFromProxy(m_pLastBuilding);
	if (last && !last->IsDying() && isAt(*last))
		return static_cast<AUnitBuilding*>(last);
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && unit->IsBuilding() && isAt(*unit))
		{
			m_pLastBuilding = unit->m_pProxy;
			return static_cast<AUnitBuilding*>(unit);
		}
	}
	return nullptr;
}

bool AUnitManager::UnitTypeProximityCheck(const TVector3& position, float radius, const TClass& unitClass,
                                          ProximityFunction function, void* user)
{
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsA(unitClass))
			continue;
		const float reach = 3.0f * unit->GetSteer().GetCollisionRadius() + radius;
		TVector3 offset(position);
		offset.Subtract(unit->GetSteer().GetPosition());
		const float distance = offset.MagnitudeSq();
		// The function gets the offset, not the position.
		if (distance <= reach * reach && function(*unit, distance, offset, user))
			break;
	}
	return false;
}

unsigned int AUnitManager::GetNumUnits(const char* type)
{
	const AUnitFactoryUnitType* unitType = GetUnitType(type);
	return unitType ? unitType->GetNumUnits() : 0;
}

void AUnitManager::FindUnitsInBuilding(const AUnit& building, TNodeList<TNodeWrapper<AUnit>>& units)
{
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && unit->GetSteer().IsInBuilding(building))
			units.InsertTail(new TNodeWrapper<AUnit>(unit));
	}
}

void AUnitManager::FindUnitsOnRoadSegment(const ARoadSegment& segment, TNodeList<TNodeWrapper<AUnit>>& units)
{
	const int count = segment.GetUserCount();
	int found = 0;
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && unit->GetSteer().IsOnRoadSegment(segment))
		{
			units.InsertTail(new TNodeWrapper<AUnit>(unit));
			if (++found == count)
				return;
		}
	}
}

AUnit* AUnitManager::FindUnitOfType(const AUnitFactoryUnitType* type, TNodeList<AUnit>::Iterator& iterator)
{
	while (iterator != m_oUnits.End())
	{
		AUnit* unit = iterator;
		iterator = unit->Next();
		if (!unit->IsDying() && unit->GetTypeInfo() == type)
			return unit;
	}
	return nullptr;
}

AUnit* AUnitManager::FindClosestUnitOfType(const AUnitFactoryUnitType* type, const TVector3& position) const
{
	AUnit* closest = nullptr;
	float closestDistance = Toshi::TMath::MAXFLOAT;
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (unit->IsDying() || unit->GetTypeInfo() != type)
			continue;
		TVector3 offset = unit->GetSteer().GetPosition();
		offset.Subtract(position);
		const float distance = offset.MagnitudeSq();
		if (distance < closestDistance)
		{
			closest = unit;
			closestDistance = distance;
		}
	}
	return closest;
}

void AUnitManager::SetTerritoryDecalUpdate(AUnitTerritory& territory, float amount)
{
	ATerritoryDecalUpdate* update = m_oTerritoryDecals.Begin();
	while (update != m_oTerritoryDecals.End() && !update->IsTerritory(territory))
		update = update->Next();
	const bool isNew = update == m_oTerritoryDecals.End();
	if (isNew)
		update = new ATerritoryDecalUpdate;
	update->SetUpdateOn(territory, amount);
	if (isNew)
		m_oTerritoryDecals.InsertTail(update);
}

void AUnitManager::RemoveTerritoryDecalUpdate(AUnitTerritory& territory)
{
	for (ATerritoryDecalUpdate* update = m_oTerritoryDecals.Begin(); update != m_oTerritoryDecals.End();
	     update = update->Next())
	{
		if (update->IsTerritory(territory))
		{
			m_oTerritoryDecals.Remove(update);
			delete update;
			return;
		}
	}
}

void AUnitManager::UpdateTerritoryDecals(float time)
{
	for (ATerritoryDecalUpdate* update = m_oTerritoryDecals.Begin(); update != m_oTerritoryDecals.End();)
	{
		ATerritoryDecalUpdate* next = update->Next();
		if (update->Update(time))
		{
			m_oTerritoryDecals.Remove(update);
			delete update;
		}
		update = next;
	}
}

void AUnitManager::SetAllUnitLOD(AUnit::AUnitLOD lod)
{
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (!unit->IsDying())
			unit->SetSimLOD(lod);
	}
}

void AUnitManager::SetFullSimLOD(bool isFull)
{
	m_uiFlags = isFull ? m_uiFlags | 1 : m_uiFlags & ~1u;
}

bool AUnitManager::IsFullSimLOD()
{
	return (m_uiFlags & 1) != 0;
}

void AUnitManager::SetUnitMovementUpdate(bool isOn)
{
	m_bMovementUpdate = isOn;
}

void AUnitManager::SetUnitAestheticUpdate(bool isOn)
{
	m_bAestheticUpdate = isOn;
}

void AUnitManager::SetUnitControlUpdate(bool isOn)
{
	m_bControlUpdate = isOn;
}

void AUnitManager::ThrowActionEvent(AActionValues::AActionTypes action, const AUnit* unit, const AUnit* target)
{
	AUnitActionEvent event(action, unit, target);
	m_oActionEmitter.Throw(&event);
}

void AUnitManager::FastLookupInsert(AUnit&, unsigned char)
{
}

void AUnitManager::FastLookupRemove(AUnit& unit, unsigned char drive)
{
	RemoveProxy(m_aFastLookup[drive], unit);
}

void AUnitManager::AttemptFastLookupInsert(AUnit& unit)
{
	for (int drive = 0; drive < NUM_DRIVES; ++drive)
		unit.DoesSatisfyDrive(static_cast<unsigned char>(drive));
}

void AUnitManager::AttemptFastLookupRemove(AUnit& unit)
{
	for (int drive = 0; drive < NUM_DRIVES; ++drive)
	{
		if (unit.DoesSatisfyDrive(static_cast<unsigned char>(drive)))
			FastLookupRemove(unit, static_cast<unsigned char>(drive));
	}
}

void AUnitManager::InsertTypeLookup(AUnit& unit)
{
	TManagedPtr<AUnitProxy> proxy;
	m_oUIDMap.Retrieve(unit.GetUID(), proxy);
	if (unit.IsDinosaur())
		AddProxy(m_aTypeLookup[LIST_DINOSAURS], proxy);
	else if (unit.IsVisitor())
		AddProxy(m_aTypeLookup[LIST_VISITORS], proxy);
}

void AUnitManager::RemoveTypeLookup(AUnit& unit)
{
	for (TNodeList<AUnitProxyNode>& list : m_aTypeLookup)
	{
		if (RemoveProxy(list, unit))
			return;
	}
}

void AUnitManager::PreloadUnit(const char* type)
{
	AUnitFactoryUnitType* unitType = ms_pSingleton->GetUnitType(type);
	TPCString model;
	unitType->GetUnitAttribute(model, TSystem::GetCStringPool()->Get("Model"),
	                           TSystem::GetCStringPool()->Get("Animations"));
	if (model.IsEmpty())
		return;
	Toshi::TCString path;
	path.Format("%s%s", "Data/Models/", model.GetCString().GetString(0));
	jpog::GetAnimationSystem()->LoadModel(path);
	AUnit* unit = ms_pSingleton->m_oFactory.CreateUnit(*unitType);
	ms_pSingleton->m_oFactory.DestroyUnit(unit);
	delete unit;
}

void AUnitManager::PreloadUnits()
{
	PreloadUnit("bpaleo");
	PreloadUnit("balebig");
	PreloadUnit("cow");
}

bool AUnitManager::Serialise(ASaveData& data)
{
	data.StartSubSection("BeenCreatedList");
	data.PutValue("Count", m_oCreatedTypes.Count());
	m_oCreatedTypes.ForEach([&data](const TPCString& type, bool) { data.PutValue("UnitType", type); });
	data.EndSubSection("BeenCreatedList");

	const char* icons = m_pUnitIcons->GetClass().GetName();
	data.StartSubSection(icons);
	m_pUnitIcons->Serialise(data);
	data.EndSubSection(icons);

	int count = 0;
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (unit->IsSerialiseable())
			++count;
	}
	data.StartSubSection("Units");
	data.PutValue("NumUnits", count);
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (!unit->IsSerialiseable())
			continue;
		data.StartSubSection("Unit");
		data.PutValue("Name", unit->GetTypeInfo()->GetTypeName());
		data.PutValue("UnitUID", unit->GetUID());
		unit->Serialise(data);
		data.EndSubSection("Unit");
	}
	data.EndSubSection("Units");

	m_pFlockManager->Serialise(data);
	m_pDiseaseManager->Serialise(data);
	return true;
}

bool AUnitManager::Deserialise(ASaveData& data)
{
	float progress = GetProgressWeight();

	m_oCreatedTypes.Clear();
	if (data.GetClassVersionMajor(m_sClass) > 3)
	{
		int count = 0;
		data.StartSubSection("BeenCreatedList");
		data.GetValue("Count", count);
		for (int i = 0; i < count; ++i)
		{
			TPCString type;
			data.GetValue("UnitType", type);
			m_oCreatedTypes.Insert(type, true);
		}
		data.EndSubSection("BeenCreatedList");
	}

	const char* icons = m_pUnitIcons->GetClass().GetName();
	data.StartSubSection(icons);
	m_pUnitIcons->Deserialise(data);
	data.EndSubSection(icons);

	int numSinceProgress = 0;
	const auto loadUnit = [&]
	{
		data.StartSubSection("Unit");
		TPCString type;
		data.GetValue("Name", type);
		AUnit* unit = CreateNonInitUnit(type); // the original doesn't expect null
		unsigned int id = 0;
		data.GetValue("UnitUID", id);
		unit->SetUID(id);
		m_oUIDMap.Store(*unit, unit->m_pProxy);
		const bool isLoaded = unit->Deserialise(data);
		AUnitCreationEvent event(unit);
		m_oCreationEmitter.Throw(&event);
		data.EndSubSection("Unit");
		if (++numSinceProgress == UNITS_PER_PROGRESS)
		{
			numSinceProgress = 0;
			const float half = progress * 0.5f;
			jpog::IncrementLoadingProgress(half);
			progress = progress + -half;
		}
		if (!isLoaded)
			DestroyUnit(unit);
	};
	data.StartSubSection("Units");
	if (data.GetClassVersionMajor(m_sClass) < 3)
	{
		while (!data.IsEndOfSubSection())
			loadUnit();
	}
	else
	{
		int count = 0;
		data.GetValue("NumUnits", count);
		for (int i = 0; i < count; ++i)
			loadUnit();
	}
	data.EndSubSection("Units");

	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (!unit->IsDying())
			unit->PostDeserialiseLink();
	}
	m_pFlockManager->Deserialise(data);
	m_pDiseaseManager->Deserialise(data);

	for (TNodeList<AUnitProxyNode>& list : m_aFastLookup)
		list.DeleteAll();
	for (TNodeList<AUnitProxyNode>& list : m_aTypeLookup)
		list.DeleteAll();
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		InsertTypeLookup(*unit);
		if (unit->IsDinosaur() && unit->m_pProxy)
			AddProxy(m_aFastLookup[unit->GetCurrentDrive()], unit->m_pProxy);
	}

	if (progress > 0.0f)
		jpog::IncrementLoadingProgress(progress);
	return true;
}

void AUnitManager::SerialiseUID(ASaveData& data)
{
	data.PutValue("CurrentUID", m_uiNextUID);
}

void AUnitManager::DeserialiseUID(ASaveData& data)
{
	data.GetValue("CurrentUID", m_uiNextUID);
}

void AUnitManager::SerialiseUnitProxy(ASaveData& data, TManagedPtr<AUnitProxy>& unit)
{
	const AUnit* object = AUnit::GetUnitFromProxy(unit);
	data.PutValue("UnitPtr", object ? object->GetUID() : 0u);
}

void AUnitManager::DeserialiseUnitProxy(ASaveData& data, TManagedPtr<AUnitProxy>& unit)
{
	unsigned int id = 0;
	data.GetValue("UnitPtr", id);
	if (id == 0)
		unit.Release();
	else
		m_oUIDMap.Retrieve(id, unit);
}

void AUnitManager::SerialiseUnitProxyArray(ASaveData& data, TManagedPtr<AUnitProxy>* units, int count)
{
	data.PutValue("ArrayCount", count);
	for (int i = 0; i < count; ++i)
		SerialiseUnitProxy(data, units[i]);
}

void AUnitManager::DeserialiseUnitProxyArray(ASaveData& data, TManagedPtr<AUnitProxy>* units, int count)
{
	if (data.GetClassVersionMajor(m_sClass) > 1)
	{
		int savedCount; // not used
		data.GetValue("ArrayCount", savedCount);
	}
	for (int i = 0; i < count; ++i)
		DeserialiseUnitProxy(data, units[i]);
}

void AUnitManager::SerialiseUnitProxyArray(ASaveData& data, Toshi::TArray<TManagedPtr<AUnitProxy>>& units)
{
	data.PutValue("ArrayCount", units.GetNumElements());
	for (int i = 0; i < units.GetNumElements(); ++i)
		SerialiseUnitProxy(data, units[i]);
}

void AUnitManager::DeserialiseUnitProxyArray(ASaveData& data, Toshi::TArray<TManagedPtr<AUnitProxy>>& units)
{
	int count = 0;
	data.GetValue("ArrayCount", count);
	if (units.GetSize() < count)
		units.Resize(count);
	units.Clear();
	for (int i = 0; i < count; ++i)
		DeserialiseUnitProxy(data, units.Push(TManagedPtr<AUnitProxy>()));
}

void AUnitManager::SerialiseUnitProxyList(ASaveData& data, TNodeList<AUnitProxyNode>& units)
{
	data.StartSubSection("ProxyList");
	data.PutValue("ListLength", units.Count());
	for (AUnitProxyNode* node = units.Begin(); node != units.End(); node = node->Next())
		SerialiseUnitProxy(data, node->m_pUnit);
	data.EndSubSection("ProxyList");
}

void AUnitManager::DeserialiseUnitProxyList(ASaveData& data, TNodeList<AUnitProxyNode>& units)
{
	units.DeleteAll();
	data.StartSubSection("ProxyList");
	int count = 0;
	data.GetValue("ListLength", count);
	for (int i = 0; i < count; ++i)
	{
		TManagedPtr<AUnitProxy> unit;
		DeserialiseUnitProxy(data, unit);
		AddProxy(units, unit);
	}
	data.EndSubSection("ProxyList");
}

void AUnitManager::SerialiseUnitPtr(ASaveData& data, AUnit* unit)
{
	data.PutValue("UnitPtr", unit ? unit->GetUID() : 0u);
}

void AUnitManager::DeserialiseUnitPtr(ASaveData& data, AUnit*& unit)
{
	unsigned int id = 0;
	data.GetValue("UnitPtr", id);
	unit = reinterpret_cast<AUnit*>(static_cast<uintptr_t>(id)); // NOLINT
}

void AUnitManager::PostDeserialiseLinkUnitPtr(AUnit*& unit)
{
	const auto id = static_cast<unsigned int>(reinterpret_cast<uintptr_t>(unit)); // NOLINT
	unit = id == 0 ? nullptr : m_oUIDMap.RetrieveTempPtr(id);
}

void AUnitManager::SerialiseTest()
{
	for (AUnit* unit = m_oUnits.Begin(); unit != m_oUnits.End(); unit = unit->Next())
	{
		if (unit->IsSerialiseable())
			unit->SerialiseTest();
	}
}

float AUnitManager::GetProgressWeight()
{
	return jpog::IsLoadingGame() ? 5.0f : 0.0f;
}
