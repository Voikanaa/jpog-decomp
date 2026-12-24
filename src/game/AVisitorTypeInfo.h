#pragma once

#include "common/layout.h"
#include "toshi/kernel/strings/TCStringPool.h"

class PProperties;

// A type of visitors (SimJP.exe), from Data/VTypes.ini.
class AVisitorTypeInfo
{
public:
	enum VisitorExperienceType : int // our names: what they come to see
	{
		EXPERIENCE_VIOLENT,
		EXPERIENCE_NONVIOLENT,
		EXPERIENCE_ENVIRONMENTAL,
		EXPERIENCE_NEUTRAL
	};

	AVisitorTypeInfo();
	~AVisitorTypeInfo();

	bool Load(const Toshi::TPCString& typeName, VisitorExperienceType experienceType, const PProperties* properties);

	const Toshi::TPCString& GetTypeName() const; // of the units
	VisitorExperienceType GetExperienceType() const;
	unsigned int GetFlags() const;
	bool IsMale() const;
	bool IsVip() const;
	bool IsSpecial() const; // only appears in missions

private:
	enum FlagConstants // our names
	{
		FLAG_MALE = 1,
		FLAG_VIP = 2,
		FLAG_SPECIAL = 4
	};

	bool GetFlagConstant(FlagConstants flag) const;

	Toshi::TPCString m_sTypeName;
	unsigned char m_uiFlags = 0;
	VisitorExperienceType m_eExperienceType = EXPERIENCE_VIOLENT;
};

JPOG_ASSERT_SIZE(AVisitorTypeInfo, 0xC);
