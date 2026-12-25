#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"

// How many jeeps a mini game has left, as pictures at the top right (SimJP.exe).
class AJeepsLeftHUDElement : public AWidgetHudElement
{
public:
	AJeepsLeftHUDElement();
	~AJeepsLeftHUDElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void SetMaxJeeps(int count); // never shown
	void SetJeepsRemaining(int count);

protected:
	void Imp_UpdateAesthetics(float deltaTime) override;

	JPOG_DECLARE_GAME_CLASS()

	static constexpr int PICTURE_COUNT = 5;

	int m_iRemaining = 3;
	int m_iMax = 3;
	bool m_bChanged = true;
	Toshi::TGUIWidget* m_apEmpty[PICTURE_COUNT] = {}; // hidden, always
	Toshi::TGUIWidget* m_apFull[PICTURE_COUNT] = {};
};

JPOG_ASSERT_SIZE(AJeepsLeftHUDElement, 0x50);
