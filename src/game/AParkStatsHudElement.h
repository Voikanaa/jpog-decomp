#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"

// The numbers of dinosaurs and visitors in the park (SimJP.exe, not exported; our names, except for the class).
class AParkStatsHudElement : public AWidgetHudElement
{
public:
	AParkStatsHudElement();
	~AParkStatsHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

protected:
	void Imp_UpdateAesthetics(float deltaTime) override;

	JPOG_DECLARE_GAME_CLASS()

	Toshi::TGUIWidget* m_pDinosaurs = nullptr;
	Toshi::TGUIWidget* m_pVisitors = nullptr;
};
