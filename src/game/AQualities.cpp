#include "game/AQualities.h"

#include "game/ADNAManager.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"

#include <algorithm>

const char* AQualities::scm_aszQualityTypeNames[] = {"Violent", "NonViolent", "Environmental"};

AQualities::AQualities() : m_afValues{}, m_uiDinoSeenMask(0)
{
}

AQualities::~AQualities() = default;

float AQualities::GetValueCapped(QualityTypes type) const
{
	return std::min(GetValue(type), 1.0f);
}

float AQualities::GetValueCapped(int type) const
{
	return GetValueCapped(static_cast<QualityTypes>(type));
}

float AQualities::GetOverallScore() const
{
	const float violent = GetValueCapped(QUALITY_VIOLENT);
	const float nonViolent = GetValueCapped(QUALITY_NON_VIOLENT);
	const float environmental = GetValueCapped(QUALITY_ENVIRONMENTAL);
	return (violent + nonViolent + environmental) * GetOONumTypes();
}

float AQualities::GetOONumTypes()
{
	return 1.0f / static_cast<float>(QUALITY_COUNT);
}

unsigned int AQualities::GetDinoSeenMask() const
{
	return m_uiDinoSeenMask;
}

int AQualities::GetBestDinoSeenWorth() const
{
	constexpr int MAX_SPECIES = 32;

	const ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	int best = 0;
	for (int i = 0; i < MAX_SPECIES; ++i)
		if (m_uiDinoSeenMask & 1u << i)
			best = std::max(best, static_cast<int>(dinos.GetDinoInfo(i)->GetWorth()));
	return best;
}

bool AQualities::Serialise(ASaveData& data)
{
	data.PutValue("QualitiesValues", m_afValues, QUALITY_COUNT);
	data.PutValue("QualitiesDinoSeen", m_uiDinoSeenMask);
	return true;
}

bool AQualities::Deserialise(ASaveData& data)
{
	data.GetValue("QualitiesValues", m_afValues, QUALITY_COUNT);
	data.GetValue("QualitiesDinoSeen", m_uiDinoSeenMask);
	return true;
}

float AQualities::GetValue(QualityTypes type) const
{
	return m_afValues[type];
}
