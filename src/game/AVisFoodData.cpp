#include "game/AVisFoodData.h"

#include "game/AUnitFactoryUnitType.h"
#include "toshi/render/DefineClass.h"

#include <iterator>

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS_WITH_VERSION(AVisFoodData, AVisData, 0x10000)

// Everything else gets its value in Initialise.
AVisFoodData::AVisFoodData()
    : m_iNumFoodTypes(0), m_iNumReleased(0), m_iMaxReleasedForTrigger(0), m_iMaxReleasedHardLimit(0),
      m_fMinActualFrequency(0.0f), m_fMaxActualFrequency(0.0f), m_fUnused(0.0f), m_aFoodTypes()
{
}

AVisFoodData::~AVisFoodData() = default;

void AVisFoodData::Initialise(const PProperties* properties)
{
	using Type = AUnitFactoryUnitType;

	m_iNumFoodTypes = 0;
	m_iNumReleased = 1;
	m_iMaxReleasedForTrigger = 0;
	m_iMaxReleasedHardLimit = 255;
	m_fMinActualFrequency = 1.0f;
	m_fMaxActualFrequency = 2.0f;
	m_fUnused = 1.0f;
	for (jpog::FoodType& food : m_aFoodTypes)
	{
		food.m_fDelay = 1.0f;
		food.m_iCost = 0;
		food.m_fQuality = 1.0f;
	}

	AVisData::Initialise(properties);
	Type::GetUnitAttribute(m_iNumFoodTypes, "NumFoodTypes", properties);
	Type::GetUnitAttribute(m_iNumReleased, "NumReleased", properties);
	Type::GetUnitAttribute(m_iMaxReleasedForTrigger, "MaxReleasedForTrigger", properties);
	Type::GetUnitAttribute(m_iMaxReleasedHardLimit, "MaxReleasedHardLimit", properties);
	Type::GetUnitAttribute(m_fMinActualFrequency, "MinActualFrequency", properties);
	Type::GetUnitAttribute(m_fMaxActualFrequency, "MaxActualFrequency", properties);

	// The original doesn't check that there are at most five.
	for (int i = 0; i < m_iNumFoodTypes && i < static_cast<int>(std::size(m_aFoodTypes)); ++i)
	{
		const PProperties* section = Type::GetSubSection("Food", i, properties);
		if (!section)
			continue;
		jpog::FoodType& food = m_aFoodTypes[i];
		Type::GetUnitAttribute(food.m_sScreenName, "ScreenName", section);
		Type::GetUnitAttribute(food.m_sCodeName, "CodeName", section);
		Type::GetUnitAttribute(food.m_fDelay, "Delay", section);
		Type::GetUnitAttribute(food.m_iCost, "Cost", section);
		Type::GetUnitAttribute(food.m_fQuality, "Quality", section);
	}
}

int AVisFoodData::GetNumReleased()
{
	return m_iNumReleased;
}

int AVisFoodData::GetMaxReleasedForTrigger()
{
	return m_iMaxReleasedForTrigger;
}

int AVisFoodData::GetMaxReleasedHardLimit()
{
	return m_iMaxReleasedHardLimit;
}

float AVisFoodData::GetMinActualFrequency()
{
	return m_fMinActualFrequency;
}

float AVisFoodData::GetMaxActualFrequency()
{
	return m_fMaxActualFrequency;
}

bool AVisFoodData::IsIndexValid(int index) const
{
	return index >= 0 && index < m_iNumFoodTypes;
}

int AVisFoodData::GetNumFoodTypes() const
{
	return m_iNumFoodTypes;
}

const Toshi::TLString& AVisFoodData::GetFoodTypeScreenName(int index) const
{
	return m_aFoodTypes[index].m_sScreenName;
}

const Toshi::TPCString& AVisFoodData::GetFoodTypeCodeName(int index) const
{
	return m_aFoodTypes[index].m_sCodeName;
}

float AVisFoodData::GetFoodTypeDelay(int index) const
{
	return m_aFoodTypes[index].m_fDelay;
}

int AVisFoodData::GetFoodTypeCost(int index) const
{
	return m_aFoodTypes[index].m_iCost;
}

float AVisFoodData::GetFoodTypeQuality(int index) const
{
	return m_aFoodTypes[index].m_fQuality;
}
