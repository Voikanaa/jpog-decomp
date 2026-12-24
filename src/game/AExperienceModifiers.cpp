#include "game/AExperienceModifiers.h"

#include <cstddef>

AExperienceModifiers::AExperienceModifiers() : m_aValues{} // the original leaves them unset
{
}

AExperienceModifiers::~AExperienceModifiers() = default;

void AExperienceModifiers::SetValues(const float* const values)
{
	for (int i = 0; i < AQualities::QUALITY_COUNT; ++i)
		m_aValues[i] = values[i];
}

float AExperienceModifiers::GetValue(int quality) const
{
	return m_aValues[quality];
}

float AExperienceModifiers::GetValue(AQualities::QualityTypes quality) const
{
	return m_aValues[quality];
}

AExperienceModifierSet::AExperienceModifierSet(int count)
    : m_pModifiers(new AExperienceModifiers[static_cast<std::size_t>(count)]), m_iCount(count)
{
}

AExperienceModifierSet::AExperienceModifierSet(int count, const float (*const values)[AQualities::QUALITY_COUNT])
    : m_pModifiers(new AExperienceModifiers[static_cast<std::size_t>(count)]), m_iCount(count)
{
	for (int i = 0; i < count; ++i)
		SetModifier(i, values[i]);
}

AExperienceModifierSet::~AExperienceModifierSet()
{
	delete[] m_pModifiers;
}

void AExperienceModifierSet::SetModifier(int index, const float* const values)
{
	m_pModifiers[index].SetValues(values);
}

const AExperienceModifiers* AExperienceModifierSet::GetModifier(int index) const
{
	return &m_pModifiers[index];
}

int AExperienceModifierSet::GetNumModifiers() const
{
	return m_iCount;
}
