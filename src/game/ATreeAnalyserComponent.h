#pragma once

#include "game/APhotoAnalyserComponent.h"
#include "game/DeclareClass.h"

// Points for the trees in a photo (SimJP.exe).
class ATreeAnalyserComponent : public APhotoAnalyserComponent
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ATreeAnalyserComponent();
	ATreeAnalyserComponent(float range, APhotoAnalyser* owner);
	~ATreeAnalyserComponent() override;

	float DetermineScore(const Toshi::TVector2& position, const Toshi::TVector2& direction,
	                     const float& fieldOfView) override;
	void LoadAnalyserSettings() override;

private:
	static float sm_fFullScoreTreeCount; // with as many or more, a photo gets all the points
};

JPOG_ASSERT_SIZE(ATreeAnalyserComponent, 0x10);
