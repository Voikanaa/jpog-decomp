#pragma once

#include "common/layout.h"
#include "game/AQualities.h"

// How much an experience counts for each quality (SimJP.exe).
class AExperienceModifiers
{
public:
	AExperienceModifiers();
	AExperienceModifiers(const AExperienceModifiers& other) = default;
	AExperienceModifiers& operator=(const AExperienceModifiers& other) = default;
	virtual ~AExperienceModifiers();

	void SetValues(const float* const values); // one for each quality
	float GetValue(int quality) const;
	float GetValue(AQualities::QualityTypes quality) const;

private:
	float m_aValues[AQualities::QUALITY_COUNT];
};

// Modifiers for each of a number of things, such as types of visitors.
class AExperienceModifierSet
{
public:
	explicit AExperienceModifierSet(int count);
	AExperienceModifierSet(int count, const float (*const values)[AQualities::QUALITY_COUNT]);
	AExperienceModifierSet(const AExperienceModifierSet&) = delete;
	AExperienceModifierSet& operator=(const AExperienceModifierSet&) = delete;
	~AExperienceModifierSet();

	void SetModifier(int index, const float* const values);
	const AExperienceModifiers* GetModifier(int index) const;
	int GetNumModifiers() const;

private:
	AExperienceModifiers* m_pModifiers;
	int m_iCount;
};

JPOG_ASSERT_SIZE(AExperienceModifiers, 0x10);
JPOG_ASSERT_SIZE(AExperienceModifierSet, 8);
