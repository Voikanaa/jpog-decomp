#include "game/APhotoAnalyserComponent.h"

#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;

JPOG_DEFINE_CLASS(APhotoAnalyserComponent, TObject)

APhotoAnalyserComponent::APhotoAnalyserComponent() : APhotoAnalyserComponent(100.0f, nullptr)
{
}

APhotoAnalyserComponent::APhotoAnalyserComponent(float range, APhotoAnalyser* owner)
    : m_fRange(range), m_pOwner(owner), m_fScoreMultiplier(200.0f)
{
}

APhotoAnalyserComponent::~APhotoAnalyserComponent() = default;

void APhotoAnalyserComponent::Initialise()
{
	LoadAnalyserSettings();
}

float APhotoAnalyserComponent::DetermineScore(const TVector2&, const TVector2&, const float&)
{
	return 0.0f;
}

void APhotoAnalyserComponent::SetAnalyserRange(float range)
{
	m_fRange = range;
}

void APhotoAnalyserComponent::SetParam(const AParams&, AParams&)
{
}

void APhotoAnalyserComponent::LoadAnalyserSettings()
{
}

const float& APhotoAnalyserComponent::GetScoreMultiplier()
{
	return m_fScoreMultiplier;
}

void APhotoAnalyserComponent::SetScoreMultiplier(float multiplier)
{
	m_fScoreMultiplier = multiplier;
}

bool APhotoAnalyserComponent::IsLocationInView(const TVector2& location, const TVector2& position,
                                               const TVector2& direction, const float& fieldOfView)
{
	TVector2 toLocation = location - position;
	toLocation.Normalise();
	const auto along = static_cast<double>(TVector2::DotProduct(toLocation, direction));
	const auto across = static_cast<double>(TVector2::CrossProduct(direction, toLocation));
	const auto angle = static_cast<float>(std::atan2(across, along));
	return std::fabs(static_cast<double>(angle)) <= static_cast<double>(fieldOfView * 0.5f);
}

APhotoAnalyser* APhotoAnalyserComponent::GetOwner()
{
	return m_pOwner;
}
