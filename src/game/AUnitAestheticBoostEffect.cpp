#include "game/AUnitAestheticBoostEffect.h"

#include "game/AParkManager.h"
#include "game/AUnit.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AVisitorInterface.h"
#include "game/AWeatherManager.h"

AUnitAestheticBoostEffect* AUnitAestheticBoostEffect::LoadEffect(AUnit* unit)
{
	const PProperties* properties = unit->GetTypeInfo()->GetSubSection("AestheticEffect");
	return properties ? new AUnitAestheticBoostEffect(properties) : nullptr;
}

AUnitAestheticBoostEffect::AUnitAestheticBoostEffect(const PProperties* properties)
    : m_fBoost(0.0f), m_fMonthlyCost(0.0f), m_uiFlags(0)
{
	int isActive = 0;
	int isAtEntrance = 0;
	AUnitFactoryUnitType::GetUnitAttribute(m_fBoost, "AestheticBoost", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fMonthlyCost, "MonthlyCost", properties);
	AUnitFactoryUnitType::GetUnitAttribute(isActive, "StartOn", properties);
	AUnitFactoryUnitType::GetUnitAttribute(isAtEntrance, "ApplyAtEntrance", properties);
	if (isActive != 0)
		m_uiFlags |= FLAG_ACTIVE;
	if (isAtEntrance != 0)
		m_uiFlags |= FLAG_AT_ENTRANCE;
}

void AUnitAestheticBoostEffect::SetActive(bool isActive)
{
	if (isActive)
		m_uiFlags |= FLAG_ACTIVE;
	else
		m_uiFlags &= static_cast<unsigned char>(~FLAG_ACTIVE);
}

bool AUnitAestheticBoostEffect::IsActive()
{
	return (m_uiFlags & FLAG_ACTIVE) != 0;
}

void AUnitAestheticBoostEffect::ApplyEffect(AVisitorInterface* visitor, bool isAtEntrance)
{
	if (!IsActive() || (isAtEntrance && (m_uiFlags & FLAG_AT_ENTRANCE) == 0))
		return;
	if (m_fBoost <= 0.0f || visitor->GetCurrentState() != AVisitorData::VSTATE_NORMAL)
		return;
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	if (weather != AWeatherManager::WEATHER_LIGHT_RAIN && weather != AWeatherManager::WEATHER_HEAVY_RAIN)
		visitor->ApplyAestheticBoost(m_fBoost);
}

float AUnitAestheticBoostEffect::GetMonthlyCost()
{
	return IsActive() ? m_fMonthlyCost : 0.0f;
}
