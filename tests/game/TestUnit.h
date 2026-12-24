#pragma once

#include "game/ASteerTraits.h"
#include "game/AUnitProxy.h"

class AAnimationSystem;
class AUnitFactoryUnitType;

// Stands in for the unit class, which isn't reimplemented yet: what jpog::GetUnit... in UnitLink.h return.
class AUnit
{
public:
	AUnit(AUIDMap& map, unsigned int id);
	AUnit(); // what jpog::CreateUnit makes: without a proxy, and jpog::ForEachUnit finds it
	~AUnit();
	AUnit(const AUnit&) = delete;
	AUnit& operator=(const AUnit&) = delete;

	Toshi::TManagedPtr<AUnitProxy> m_pProxy;
	unsigned int m_uiId;
	ASteerTraits m_oSteerTraits;
	const Toshi::TClass* m_pClass = &AUIDMap::m_sClass; // any
	AUnitFactoryUnitType* m_pType = nullptr;
	bool m_bIsDying = false;
	bool m_bHasIdentifier = true;
	unsigned int m_uiIdentifier = 0;
};

namespace jpog::test
{

inline AAnimationSystem* g_pAnimationSystem = nullptr; // what jpog::GetAnimationSystem returns

} // namespace jpog::test
