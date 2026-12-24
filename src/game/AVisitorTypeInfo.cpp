#include "game/AVisitorTypeInfo.h"

#include "game/AUnitFactoryUnitType.h"

namespace
{

bool IsSet(const char* name, const PProperties* properties)
{
	int value = 0;
	return AUnitFactoryUnitType::GetUnitAttribute(value, name, properties) && value > 0;
}

} // namespace

AVisitorTypeInfo::AVisitorTypeInfo() = default;
AVisitorTypeInfo::~AVisitorTypeInfo() = default;

bool AVisitorTypeInfo::Load(const Toshi::TPCString& typeName, VisitorExperienceType experienceType,
                            const PProperties* properties)
{
	m_eExperienceType = experienceType;
	m_sTypeName = typeName;
	m_uiFlags = 0;
	if (IsSet("IsMale", properties))
		m_uiFlags |= FLAG_MALE;
	if (IsSet("IsVip", properties))
		m_uiFlags |= FLAG_VIP;
	if (IsSet("IsSpecial", properties))
		m_uiFlags |= FLAG_SPECIAL;
	return true;
}

const Toshi::TPCString& AVisitorTypeInfo::GetTypeName() const
{
	return m_sTypeName;
}

AVisitorTypeInfo::VisitorExperienceType AVisitorTypeInfo::GetExperienceType() const
{
	return m_eExperienceType;
}

unsigned int AVisitorTypeInfo::GetFlags() const
{
	return m_uiFlags;
}

bool AVisitorTypeInfo::IsMale() const
{
	return GetFlagConstant(FLAG_MALE);
}

bool AVisitorTypeInfo::IsVip() const
{
	return GetFlagConstant(FLAG_VIP);
}

bool AVisitorTypeInfo::IsSpecial() const
{
	return GetFlagConstant(FLAG_SPECIAL);
}

bool AVisitorTypeInfo::GetFlagConstant(FlagConstants flag) const
{
	return (m_uiFlags & flag) != 0;
}
