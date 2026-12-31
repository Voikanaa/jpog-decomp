#pragma once

#include "game/APhotoAnalyserComponent.h"
#include "game/DeclareClass.h"

// Points for the butterflies and other small animals in a photo (SimJP.exe).
class AWildLifeAnalyserComponent : public APhotoAnalyserComponent
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AWildLifeAnalyserComponent();
	AWildLifeAnalyserComponent(float range, APhotoAnalyser* owner);
	~AWildLifeAnalyserComponent() override;

	float DetermineScore(const Toshi::TVector2& position, const Toshi::TVector2& direction,
	                     const float& fieldOfView) override;
	void LoadAnalyserSettings() override;
};

JPOG_ASSERT_SIZE(AWildLifeAnalyserComponent, 0x10);
