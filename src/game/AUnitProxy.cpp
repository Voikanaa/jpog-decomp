#include "game/AUnitProxy.h"

#include "game/UnitLink.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TManagedPtr;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitProxy, TObject)
JPOG_DEFINE_CLASS(AUIDMap, TObject)

// The original leaves these unset.
AUnitProxy::AUnitProxy() : m_pUnit(nullptr), m_uiId(0), m_pMap(nullptr)
{
}

AUnitProxy::~AUnitProxy() = default;

void AUnitProxy::Delete()
{
	m_pMap->DeleteProxy(*this);
}

AUnit* AUnitProxy::GetUnit()
{
	return m_pUnit;
}

void AUnitProxy::SetUnit(AUnit* unit)
{
	m_pUnit = unit;
}

void AUnitProxy::SetUIDMap(AUIDMap& map)
{
	m_pMap = &map;
}

AUIDMap::AUIDMap() : m_pUnits(nullptr)
{
}

AUIDMap::~AUIDMap() = default;

void AUIDMap::Create(AUnitManager& units)
{
	m_pUnits = &units;
}

JPOG_CONST_RESULT unsigned int AUIDMap::HashMap(unsigned int id)
{
	return id % 2048;
}

void AUIDMap::Store(AUnit& unit, TManagedPtr<AUnitProxy>& proxy)
{
	Store(&unit, jpog::GetUnitId(unit), proxy);
}

void AUIDMap::Store(AUnit* unit, unsigned int id, TManagedPtr<AUnitProxy>& proxy)
{
	Proxies& list = m_aProxies[HashMap(id)];
	AUnitProxy* found = list.Begin();
	while (found != list.End() && found->m_uiId != id)
		found = found->Next();
	if (found == list.End())
	{
		found = NewProxy(list);
		found->SetUIDMap(*this);
		found->m_uiId = id;
	}
	proxy = found;
	found->SetUnit(unit);
}

void AUIDMap::Retrieve(unsigned int id, TManagedPtr<AUnitProxy>& proxy)
{
	Proxies& list = m_aProxies[HashMap(id)];
	for (AUnitProxy* found = list.Begin(); found != list.End(); found = found->Next())
	{
		if (found->m_uiId == id)
		{
			proxy = found;
			return;
		}
	}
	Store(nullptr, id, proxy);
}

AUnit* AUIDMap::RetrieveTempPtr(unsigned int id)
{
	Proxies& list = m_aProxies[HashMap(id)];
	for (AUnitProxy* found = list.Begin(); found != list.End(); found = found->Next())
	{
		if (found->m_uiId == id)
			return found->GetUnit();
	}
	return nullptr;
}

JPOG_CONST_RESULT bool AUIDMap::Exists(unsigned int id)
{
	return RetrieveTempPtr(id) != nullptr;
}

AUnitProxy* AUIDMap::NewProxy(Proxies& list)
{
	AUnitProxy* proxy = m_oUnused.Begin();
	if (proxy != m_oUnused.End())
		m_oUnused.Remove(proxy);
	else
		proxy = new AUnitProxy();
	list.InsertTail(proxy);
	return proxy;
}

void AUIDMap::DeleteProxy(AUnitProxy& proxy)
{
	proxy.List()->Remove(&proxy);
	m_oUnused.InsertHead(&proxy);
}
