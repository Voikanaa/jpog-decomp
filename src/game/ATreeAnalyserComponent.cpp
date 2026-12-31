#include "game/ATreeAnalyserComponent.h"

#include "game/AParkManager.h"
#include "game/ATreeManager.h"
#include "game/PhotoScoreSettings.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;

JPOG_DEFINE_CLASS(ATreeAnalyserComponent, APhotoAnalyserComponent)

float ATreeAnalyserComponent::sm_fFullScoreTreeCount = 20.0f;

ATreeAnalyserComponent::ATreeAnalyserComponent() = default;

ATreeAnalyserComponent::ATreeAnalyserComponent(float range, APhotoAnalyser* owner)
    : APhotoAnalyserComponent(range, owner)
{
}

ATreeAnalyserComponent::~ATreeAnalyserComponent() = default;

float ATreeAnalyserComponent::DetermineScore(const TVector2&, const TVector2&, const float&)
{
	float part = static_cast<float>(AParkManager::GetTreeManager()->GetVisibleTreeCount()) / sm_fFullScoreTreeCount;
	Toshi::TMath::Clip(part, 0.0f, 1.0f);
	return part * m_fScoreMultiplier;
}

void ATreeAnalyserComponent::LoadAnalyserSettings()
{
	jpog::PhotoScoreSettings("TreeAnalyserComponent").Read("FullScoreTreeCount", sm_fFullScoreTreeCount);
}
