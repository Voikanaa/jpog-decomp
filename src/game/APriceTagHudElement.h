#pragma once

#include "game/AHudElement.h"
#include "game/APlayerInfo.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

// What the thing that the player is about to buy costs, at the top left (SimJP.exe).
class APriceTagHudElement : public AWidgetHudElement
{
public:
	APriceTagHudElement();
	~APriceTagHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	Toshi::TListener<APriceTagHudElement, APlayerInfo, APlayerInfo::MoneyPreviewEvent>& GetMoneyPreviewListener();
	static bool TSTDCALL OnMoneyPreview(APriceTagHudElement* element, APlayerInfo* player,
	                                    APlayerInfo::MoneyPreviewEvent* event);

protected:
	void Imp_Update(float deltaTime) override;
	void Imp_UpdateAesthetics(float deltaTime) override;
	void SetPriceTagText(unsigned int price, const Toshi::TLString& description);

	JPOG_DECLARE_GAME_CLASS()

	Toshi::TGUIWidget* m_pLabel = nullptr;
	Toshi::TGUIWidget* m_pDescription = nullptr;
	int m_iUnused24 = 0;
	Toshi::TListener<APriceTagHudElement, APlayerInfo, APlayerInfo::MoneyPreviewEvent> m_oMoneyPreviewListener;
};

JPOG_ASSERT_SIZE(APriceTagHudElement, 0x3C);
