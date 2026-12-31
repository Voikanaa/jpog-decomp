#include "game/AWildLifeAnalyserComponent.h"

#include "game/AParticleSystem.h"
#include "game/ParkState.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;

JPOG_DEFINE_CLASS(AWildLifeAnalyserComponent, APhotoAnalyserComponent)

AWildLifeAnalyserComponent::AWildLifeAnalyserComponent() = default;

AWildLifeAnalyserComponent::AWildLifeAnalyserComponent(float range, APhotoAnalyser* owner)
    : APhotoAnalyserComponent(range, owner)
{
}

AWildLifeAnalyserComponent::~AWildLifeAnalyserComponent() = default;

float AWildLifeAnalyserComponent::DetermineScore(const TVector2&, const TVector2&, const float&)
{
	return jpog::GetParticleSystem()->GetVisibleWildlifeScore() * m_fScoreMultiplier;
}

void AWildLifeAnalyserComponent::LoadAnalyserSettings()
{
}
