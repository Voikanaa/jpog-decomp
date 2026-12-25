#include "game/AHQualities.h"

#include "game/AConstants.h"

#include <algorithm>

AHQualities::AHQualities() : m_afHabitatFinalLevels{}, m_iSpecialisedQuality(-1)
{
}

AHQualities::~AHQualities() = default;

void AHQualities::SetVisibleDinosaurs(unsigned int mask)
{
	m_uiDinoSeenMask = mask;
}

void AHQualities::SetHabitatFinalLevel(QualityTypes type, float level)
{
	m_afHabitatFinalLevels[type] = level;
}

void AHQualities::Smooth(float time, float minimum)
{
	if (time < 0.0f)
		return;
	const float fall = AConstants::GetFloatConstant(AConstantTypes::EAQualityFallRate) * time;
	const float rise = AConstants::GetFloatConstant(AConstantTypes::EAQualityRiseRate) * time;
	for (int i = 0; i < QUALITY_COUNT; ++i)
	{
		const float level = m_afHabitatFinalLevels[i] + minimum;
		const float part = m_afValues[i] < level ? rise : fall;
		m_afValues[i] = std::max(m_afValues[i] * (1.0f - part) + level * part, minimum);
	}
}

void AHQualities::ApplyHabitatEffect(QualityTypes type, float amount, float time)
{
	float& value = m_afValues[type];
	float effect = time * amount;
	if (value < amount && effect > 0.0f)
	{
		const float step = std::min(amount - value, effect);
		value += step;
		effect -= step;
	}
	if (value < amount + amount && effect > 0.0f)
	{
		const float step = std::min(amount + amount - value, effect);
		value += step * AConstants::GetFloatConstant(AConstantTypes::EAQualityOverBoostRate);
		effect -= step;
	}
	if (effect > 0.0f)
		value += effect * AConstants::GetFloatConstant(AConstantTypes::EAQualityHighOverBoostRate);
	value = std::min(value, AConstants::GetFloatConstant(AConstantTypes::EAMaxInternalQuality));
}

void AHQualities::SetSpecialisedQuality(int type)
{
	m_iSpecialisedQuality = type >= 0 && type < QUALITY_COUNT ? type : -1;
}

int AHQualities::GetSpecialisedQuality() const
{
	return m_iSpecialisedQuality;
}

float AHQualities::GetValue(QualityTypes type) const
{
	if (m_iSpecialisedQuality == -1)
		return m_afValues[type];
	if (m_iSpecialisedQuality == type)
		return AConstants::GetFloatConstant(AConstantTypes::EASpecialisedQualityWeight) * m_afValues[type];
	return AConstants::GetFloatConstant(AConstantTypes::EAMarginalisedQualityWeight) * std::min(m_afValues[type], 1.0f);
}
