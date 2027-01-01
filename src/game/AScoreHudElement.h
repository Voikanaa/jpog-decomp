#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"

// The points in a small game (SimJP.exe).
class AScoreHudElement : public AWidgetHudElement
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AScoreHudElement() = default;
	~AScoreHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void SetScore(int score); // our name

private:
	Toshi::TGUIWidget* m_pScore = nullptr;
};

JPOG_ASSERT_SIZE(AScoreHudElement, 0x20);
