#include "game/TestUnit.h"

#include "game/UnitLink.h"

const Toshi::TManagedPtr<AUnitProxy>& jpog::GetUnitProxy(const AUnit& unit)
{
	return unit.m_pProxy;
}

unsigned int jpog::GetUnitId(const AUnit& unit)
{
	return unit.m_uiId;
}

const ASteerTraits& jpog::GetUnitSteerTraits(AUnit& unit)
{
	return unit.m_oSteerTraits;
}
