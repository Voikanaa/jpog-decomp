#pragma once

#include "game/ASteerTraits.h"
#include "game/AUnitProxy.h"

// Stands in for the unit class, which isn't reimplemented yet: what jpog::GetUnit... in UnitLink.h return.
class AUnit
{
public:
	AUnit(AUIDMap& map, unsigned int id) : m_uiId(id) { map.Store(*this, m_pProxy); }
	~AUnit() { m_pProxy->SetUnit(nullptr); }
	AUnit(const AUnit&) = delete;
	AUnit& operator=(const AUnit&) = delete;

	Toshi::TManagedPtr<AUnitProxy> m_pProxy;
	unsigned int m_uiId;
	ASteerTraits m_oSteerTraits;
};
