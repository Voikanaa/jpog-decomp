#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"

class PGUISliderBar;

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

// What is left in a small game: fuel, health, targets, visitors and things such as darts (SimJP.exe). Each part is
// hidden at first. The names of the functions are ours.
class AMiniGameStatsHudElement : public AWidgetHudElement
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AMiniGameStatsHudElement() = default;
	~AMiniGameStatsHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void ShowFuel(bool isShown);
	void SetFuel(float fuel, float capacity);                 // full with a negative capacity
	void SetLowFuelLevel(float level) { m_fLowFuel = level; } // from which on the bar blinks, from 0 to 1
	void ShowHealth(bool isShown);
	void SetHealth(float health); // on the slider's own scale
	void ShowTargets(bool isShown);
	void SetNumTargets(int count);
	void ShowVisitors(bool isShown);
	void SetNumVisitors(int count);
	void ShowItems(bool isShown);
	void SetItems(Toshi::TGUITextureSection* icon, int count, int maximum);

protected:
	void Imp_UpdateAesthetics(float deltaTime) override;

private:
	void ShowPart(Toshi::TGUIWidget& part, bool isShown);
	void BlinkFuel();

	Toshi::TGUIWidget* m_pItemPanel = nullptr;
	Toshi::TGUIWidget* m_pItemIcon = nullptr;
	Toshi::TGUIWidget* m_pItemCount = nullptr;
	Toshi::TGUIWidget* m_pItemMaxCount = nullptr;
	Toshi::TGUIWidget* m_pFuelIcon = nullptr;
	PGUISliderBar* m_pFuelSlider = nullptr;
	Toshi::TGUIWidget* m_pHealthIcon = nullptr;
	PGUISliderBar* m_pHealthSlider = nullptr;
	Toshi::TGUIWidget* m_pTargetPanel = nullptr;
	Toshi::TGUIWidget* m_pTargetIcon = nullptr;
	Toshi::TGUIWidget* m_pTargetCount = nullptr;
	Toshi::TGUIWidget* m_pVisitorPanel = nullptr;
	Toshi::TGUIWidget* m_pVisitorIcon = nullptr;
	Toshi::TGUIWidget* m_pVisitorCount = nullptr;
	float m_fLowFuel = 0.0f;
	float m_fBlinkPeriod = 0.15f;
	float m_fBlinkTime = 0.0f;
	bool m_bFuelLow = false;
	bool m_bRed = false;
	bool m_abShown[5]{}; // fuel, health, visitors, targets and items; nothing uses them
	bool m_bLayoutNeeded = true;
	Toshi::TGUITextureSection* m_pRedBlob = nullptr;
	Toshi::TGUITextureSection* m_pBlueBlob = nullptr;
};

JPOG_ASSERT_SIZE(AMiniGameStatsHudElement, 0x70);
