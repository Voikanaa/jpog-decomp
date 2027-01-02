#include "game/AVisData.h"

#include "game/AUnit.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AVisData, AUnitStaticData)

AVisData::AVisData()
    : m_fDegTimeRate(0.0f), m_fDegVisitorRate(0.0f), m_iMinVisitorCapacity(0), m_iMaxVisitorCapacity(0),
      m_iInitialVisitorCapacity(0), m_iVisitorCapacityStep(1), m_iMinVisitorFee(0), m_iMaxVisitorFee(0),
      m_iInitialVisitorFee(0), m_iVisitorFeeStep(1), m_iExpectedVisitorFee(0), m_fBaseQuality(1.0f),
      m_fRangeQuality(0.0f), m_fBaseDuration(0.0f), m_fRangeDuration(0.0f), m_aUnused{-1, -1, -1}
{
}

AVisData::~AVisData() = default;

void AVisData::Initialise(const PProperties* properties)
{
	constexpr int UNNAMED_TEXT = 0x1C2B;

	AUnitStaticData::Initialise(properties);
	using Type = AUnitFactoryUnitType;
	Type::GetUnitAttribute(m_fDegTimeRate, "DegTimeRate", properties);
	Type::GetUnitAttribute(m_fDegVisitorRate, "DegVisRate", properties);
	int capacity = 0;
	if (Type::GetUnitAttribute(capacity, "Capacity", properties))
		m_iMinVisitorCapacity = m_iMaxVisitorCapacity = m_iInitialVisitorCapacity = capacity;
	Type::GetUnitAttribute(m_iMinVisitorCapacity, "MinCapacity", properties);
	Type::GetUnitAttribute(m_iMaxVisitorCapacity, "MaxCapacity", properties);
	Type::GetUnitAttribute(m_iInitialVisitorCapacity, "InitialCapacity", properties);
	Type::GetUnitAttribute(m_iVisitorCapacityStep, "StepCapacity", properties);
	Type::GetUnitAttribute(m_iMinVisitorFee, "MinVisitorFee", properties);
	Type::GetUnitAttribute(m_iMaxVisitorFee, "MaxVisitorFee", properties);
	Type::GetUnitAttribute(m_iInitialVisitorFee, "InitialVisitorFee", properties);
	Type::GetUnitAttribute(m_iVisitorFeeStep, "VisitorFeeStep", properties);
	Type::GetUnitAttribute(m_iExpectedVisitorFee, "ExpectedVisitorFee", properties);
	Type::GetUnitAttribute(m_fBaseQuality, "Quality", properties);
	Type::GetUnitAttribute(m_fBaseQuality, "BaseQuality", properties);
	Type::GetUnitAttribute(m_fRangeQuality, "RangeQuality", properties);
	Type::GetUnitAttribute(m_fBaseDuration, "Duration", properties);
	Type::GetUnitAttribute(m_fBaseDuration, "BaseDuration", properties);
	Type::GetUnitAttribute(m_fRangeDuration, "RangeDuration", properties);

	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	for (Toshi::TLString& name : m_aNames)
		name = locale->Get(UNNAMED_TEXT);
}

void AVisData::InitialiseNames(AUnit& unit)
{
	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	const char* type = unit.GetTypeInfo()->GetTypeName().GetCString().GetString(0);
	int index = 0;
	for (Toshi::TLString& name : m_aNames)
	{
		TCString text;
		text.Format("Unit_%s_uname_%d", type, index++);
		name = locale->Get(text.GetString(0));
	}
}

float AVisData::GetDegTimeRate() const
{
	return m_fDegTimeRate;
}

float AVisData::GetDegVisitorRate() const
{
	return m_fDegVisitorRate;
}

int AVisData::GetMinVisitorCapacity() const
{
	return m_iMinVisitorCapacity;
}

int AVisData::GetMaxVisitorCapacity() const
{
	return m_iMaxVisitorCapacity;
}

int AVisData::GetInitialVisitorCapacity() const
{
	return m_iInitialVisitorCapacity;
}

int AVisData::GetVisitorCapacityStep() const
{
	return m_iVisitorCapacityStep;
}

int AVisData::GetMinVisitorFee() const
{
	return m_iMinVisitorFee;
}

int AVisData::GetMaxVisitorFee() const
{
	return m_iMaxVisitorFee;
}

int AVisData::GetInitialVisitorFee() const
{
	return m_iInitialVisitorFee;
}

int AVisData::GetVisitorFeeStep() const
{
	return m_iVisitorFeeStep;
}

int AVisData::GetExpectedVisitorFee() const
{
	return m_iExpectedVisitorFee;
}

float AVisData::GetBaseQuality() const
{
	return m_fBaseQuality;
}

float AVisData::GetRangeQuality() const
{
	return m_fRangeQuality;
}

float AVisData::GetBaseDuration() const
{
	return m_fBaseDuration;
}

float AVisData::GetRangeDuration() const
{
	return m_fRangeDuration;
}

const Toshi::TLString& AVisData::GetAttractionName(int index) const
{
	// Quirk `attraction-no-name`: buildings without names have the index -1, for which the original takes
	// m_fRangeDuration, the number before the names, for a text. Ours is empty.
	static const Toshi::TLString s_sNone;
	return index >= 0 ? m_aNames[index] : s_sNone;
}
