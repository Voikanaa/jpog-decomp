#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"

namespace Toshi
{
class TLString;
} // namespace Toshi

// The lines of text that a mini game shows at the top right (SimJP.exe).
class AMiniGameMsgHudElement : public AWidgetHudElement
{
public:
	AMiniGameMsgHudElement();
	~AMiniGameMsgHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	virtual void SetLocalisedMessage(const Toshi::TLString& text, int line);
	virtual void ClearMessage();
	virtual void SetHideDelay(float seconds); // after which all lines go

protected:
	void Imp_UpdateAesthetics(float deltaTime) override;

	JPOG_DECLARE_GAME_CLASS()

	static constexpr int LINE_COUNT = 4;

	void HideLines();

	bool m_bChanged = true;
	Toshi::TGUIWidget* m_apLines[LINE_COUNT] = {};
	float m_fHideDelay = -1.0f; // or not
};

JPOG_ASSERT_SIZE(AMiniGameMsgHudElement, 0x34);
