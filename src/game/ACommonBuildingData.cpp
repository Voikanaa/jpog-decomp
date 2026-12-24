#include "game/ACommonBuildingData.h"

#include "game/AUnitFactoryUnitType.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ACommonBuildingData, AUnitStaticData)

ACommonBuildingData::ACommonBuildingData()
    : m_iCapacity(0), m_iMaxHealth(100), m_fCrowdingEffect(0.0f), m_iCowerCapacity(0), m_iStaffAnimNum(-1),
      m_iStaffAnimPlayNormal(-1), m_iStaffAnimPlayCower(-1), m_bIsDelayedThroughput(false)
{
}

ACommonBuildingData::~ACommonBuildingData() = default;

void ACommonBuildingData::Initialise(const PProperties* properties)
{
	AUnitStaticData::Initialise(properties);
	using Type = AUnitFactoryUnitType;
	if (const PProperties* building = Type::GetSubSection("Building", properties))
	{
		Type::GetUnitAttribute(m_iCapacity, "Capacity", building);
		Type::GetUnitAttribute(m_iCapacity, "MaxCapacity", building);
		Type::GetUnitAttribute(m_fCrowdingEffect, "CrowdingEffect", building);
		Type::GetUnitAttribute(m_iCowerCapacity, "CowerCapacity", building);
		int isDelayedThroughput = 0;
		Type::GetUnitAttribute(isDelayedThroughput, "DelayedThroughput", building);
		if (isDelayedThroughput > 0)
			m_bIsDelayedThroughput = true;
		Type::GetUnitAttribute(m_iStaffAnimNum, "StaffAnimNum", building);
		Type::GetUnitAttribute(m_iStaffAnimPlayNormal, "StaffAnimPlayNormal", building);
		Type::GetUnitAttribute(m_iStaffAnimPlayCower, "StaffAnimPlayCower", building);
	}
	if (const PProperties* traits = Type::GetSubSection("Traits", properties))
		Type::GetUnitAttribute(m_iMaxHealth, "Health", traits);
}

int ACommonBuildingData::GetCapacity() const
{
	return m_iCapacity;
}

int ACommonBuildingData::GetMaxHealth() const
{
	return m_iMaxHealth;
}

float ACommonBuildingData::GetCrowdingEffect() const
{
	return m_fCrowdingEffect;
}

int ACommonBuildingData::GetCowerCapacity() const
{
	return m_iCowerCapacity;
}

int ACommonBuildingData::GetStaffAnimNum() const
{
	return m_iStaffAnimNum;
}

int ACommonBuildingData::GetStaffAnimPlayNormal() const
{
	return m_iStaffAnimPlayNormal;
}

int ACommonBuildingData::GetStaffAnimPlayCower() const
{
	return m_iStaffAnimPlayCower;
}

bool ACommonBuildingData::IsDelayedThroughput() const
{
	return m_bIsDelayedThroughput;
}
