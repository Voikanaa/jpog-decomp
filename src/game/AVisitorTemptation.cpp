#include "game/AVisitorTemptation.h"

#include <algorithm>

const char AVisitorTemptation::m_szTemptationCodeNames[TYPE_COUNT][30] = {
    "VisRest", "VisWaste", "VisFood", "VisDinoViolent", "VisDinoNonViolent", "VisDinoEnvironmental",
    "VisExit", "VisSafe",  "VisShop"};
const unsigned char AVisitorTemptation::scm_iMaxValue = 255;
const float AVisitorTemptation::scm_fOOMetresPerUnitDroppoff = 1.0f;

AVisitorTemptation::AVisitorTemptation()
{
	Clear();
}

AVisitorTemptation::AVisitorTemptation(const AVisitorTemptation& other)
{
	Assign(other);
}

AVisitorTemptation& AVisitorTemptation::operator=(const AVisitorTemptation& other)
{
	Assign(other);
	return *this;
}

unsigned char AVisitorTemptation::GetMaxValue()
{
	return scm_iMaxValue;
}

void AVisitorTemptation::Clear()
{
	for (unsigned char& value : m_aValues)
		value = 0;
}

int AVisitorTemptation::GetValue(TYPES type) const
{
	return m_aValues[type];
}

void AVisitorTemptation::SetValue(TYPES type, int value)
{
	m_aValues[type] = static_cast<unsigned char>(std::clamp(value, 0, 255));
}

void AVisitorTemptation::SetValueIfHigher(TYPES type, int value)
{
	if (m_aValues[type] < std::clamp(value, 0, 255))
		SetValue(type, value);
}

void AVisitorTemptation::SetValueIfHigher(TYPES type, float value)
{
	SetValueIfHigher(type, static_cast<int>(static_cast<float>(scm_iMaxValue) * value));
}

bool AVisitorTemptation::AddEffect(const AVisitorTemptation& other, int distance, bool ignoreExitAndSafe)
{
	bool hasChanged = false;
	for (int i = 0; i < TYPE_COUNT; ++i)
	{
		const int value = std::max(other.m_aValues[i] - distance, 0);
		if (m_aValues[i] < value && !(ignoreExitAndSafe && (i == TYPE_EXIT || i == TYPE_SAFE)))
		{
			m_aValues[i] = static_cast<unsigned char>(value);
			hasChanged = true;
		}
	}
	return hasChanged;
}

bool AVisitorTemptation::Set(const AVisitorTemptation& other, bool& hasExitOrSafeDropped)
{
	bool hasChanged = false;
	hasExitOrSafeDropped = false;
	for (int i = 0; i < TYPE_COUNT; ++i)
	{
		if (m_aValues[i] == other.m_aValues[i])
			continue;
		hasChanged = true;
		if (other.m_aValues[i] < m_aValues[i] && (i == TYPE_EXIT || i == TYPE_SAFE))
			hasExitOrSafeDropped = true;
		m_aValues[i] = other.m_aValues[i];
	}
	return hasChanged;
}

void AVisitorTemptation::DebugPrint() const
{
}

void AVisitorTemptation::Assign(const AVisitorTemptation& other)
{
	for (int i = 0; i < TYPE_COUNT; ++i)
		m_aValues[i] = other.m_aValues[i];
}

AVisitorTemptationRef::AVisitorTemptationRef()
    : m_pTemptation(nullptr), m_pBuilding(nullptr), m_pRoadSegment(nullptr), m_pRoadPoint(nullptr), m_iDistance(0)
{
}

void AVisitorTemptationRef::AssignBuildingTemptation(const AVisitorTemptation* temptation, AUnitBuilding* building)
{
	m_pTemptation = temptation;
	m_pBuilding = building;
	m_pRoadSegment = nullptr;
	m_pRoadPoint = nullptr;
	m_iDistance = 1;
}

void AVisitorTemptationRef::AssignRoadTemptation(const AVisitorTemptation* temptation, ARoadSegment* segment,
                                                 ARoadPoint* point, int distance)
{
	m_pTemptation = temptation;
	m_pBuilding = nullptr;
	m_pRoadSegment = segment;
	m_pRoadPoint = point;
	m_iDistance = distance;
}

bool AVisitorTemptationRef::IsNullTemptation() const
{
	return m_pTemptation == nullptr;
}

const AVisitorTemptation* AVisitorTemptationRef::GetTemptation() const
{
	return m_pTemptation;
}

AUnitBuilding* AVisitorTemptationRef::GetBuilding() const
{
	return m_pBuilding;
}

ARoadSegment* AVisitorTemptationRef::GetRoadSegment() const
{
	return m_pRoadSegment;
}

ARoadPoint* AVisitorTemptationRef::GetRoadPoint() const
{
	return m_pRoadPoint;
}

int AVisitorTemptationRef::GetDistance() const
{
	return m_iDistance;
}
