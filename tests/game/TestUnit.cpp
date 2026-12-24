#include "game/TestUnit.h"

#include "game/UnitLink.h"

#include <algorithm>
#include <vector>

namespace
{

std::vector<AUnit*> s_aUnits;

}

AUnit::AUnit(AUIDMap& map, unsigned int id) : m_uiId(id)
{
	map.Store(*this, m_pProxy);
}

AUnit::AUnit() : m_uiId(0)
{
	s_aUnits.push_back(this);
}

AUnit::~AUnit()
{
	if (m_pProxy.Get() != nullptr)
		m_pProxy->SetUnit(nullptr);
	s_aUnits.erase(std::remove(s_aUnits.begin(), s_aUnits.end(), this), s_aUnits.end());
}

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

const Toshi::TClass& jpog::GetUnitClass(const AUnit& unit)
{
	return *unit.m_pClass;
}

AUnitFactoryUnitType* jpog::GetUnitType(const AUnit& unit)
{
	return unit.m_pType;
}

void jpog::SetUnitType(AUnit& unit, AUnitFactoryUnitType* type)
{
	unit.m_pType = type;
}

bool jpog::IsUnitDying(const AUnit& unit)
{
	return unit.m_bIsDying;
}

bool jpog::DoesHaveUnitCountIdentifier(AUnit& unit)
{
	return unit.m_bHasIdentifier;
}

void jpog::SetUnitCountIdentifier(AUnit& unit, unsigned int identifier)
{
	unit.m_uiIdentifier = identifier;
}

AUnit* jpog::CreateUnit(const Toshi::TClass&)
{
	return new AUnit();
}

void jpog::ForEachUnit(const std::function<void(AUnit&)>& function)
{
	for (AUnit* unit : s_aUnits)
	{
		if (!unit->m_bIsDying)
			function(*unit);
	}
}

AAnimationSystem* jpog::GetAnimationSystem()
{
	return test::g_pAnimationSystem;
}

Toshi::TResource* jpog::GetSceneNode()
{
	return nullptr;
}
