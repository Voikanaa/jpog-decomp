#pragma once

#include "game/AGUICommands.h"
#include "game/AHudElement.h"
#include "game/DeclareClass.h"

// What the mouse buttons do in a mini game, at the bottom left (SimJP.exe).
class AMiniGameMouseHudElement : public AWidgetHudElement
{
public:
	enum Button : int // our names
	{
		BUTTON_LEFT,
		BUTTON_RIGHT,
		BUTTON_COUNT
	};

	AMiniGameMouseHudElement();
	~AMiniGameMouseHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void SetContextCommand(Button button, AGUICommands::eSimJPCommandEnum command);

	JPOG_DECLARE_GAME_CLASS()

	Toshi::TGUIWidget* m_apLabels[BUTTON_COUNT] = {};
};

JPOG_ASSERT_SIZE(AMiniGameMouseHudElement, 0x24);
