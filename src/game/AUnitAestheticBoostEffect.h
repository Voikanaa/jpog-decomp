#pragma once

#include "common/abi.h"
#include "common/layout.h"

class AUnit;
class AVisitorInterface;
class PProperties;

// Makes visitors near a building happier, for a monthly fee (SimJP.exe): the section "AestheticEffect" of its file.
class AUnitAestheticBoostEffect
{
public:
	static AUnitAestheticBoostEffect* TSTDCALL LoadEffect(AUnit* unit); // null if its type has none

	void SetActive(bool isActive);
	bool IsActive();
	void ApplyEffect(AVisitorInterface* visitor, bool isAtEntrance); // not in the rain
	float GetMonthlyCost();                                          // 0 while it isn't active

private:
	explicit AUnitAestheticBoostEffect(const PProperties* properties);

	enum Flags : unsigned char // our names
	{
		FLAG_ACTIVE = 1,
		FLAG_AT_ENTRANCE = 2 // also for those who only pass by
	};

	float m_fBoost;
	float m_fMonthlyCost;
	unsigned char m_uiFlags;
};

JPOG_ASSERT_SIZE(AUnitAestheticBoostEffect, 0xC);
