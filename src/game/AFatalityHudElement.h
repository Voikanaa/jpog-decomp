#pragma once

#include "game/AParkInfo.h"
#include "game/APopupHudElement.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

// How many people died lately, and what that cost (SimJP.exe).
class AFatalityHudElement : public APopupHudElement
{
public:
	AFatalityHudElement();
	~AFatalityHudElement() override;

	bool Init() override;
	void Trigger() override; // does nothing: the park's event shows it

	Toshi::TListener<AFatalityHudElement, AParkInfo, AParkInfo::HumanFatalityEvent>& GetFatalityListener();
	static bool TSTDCALL OnHumanFatality(AFatalityHudElement* element, AParkInfo* park,
	                                     AParkInfo::HumanFatalityEvent* event);

protected:
	void OnEndTrigger() override;
	void AddFatalityData(int count, int cost);

	JPOG_DECLARE_GAME_CLASS()

	Toshi::TGUIWidget* m_pMoney = nullptr;
	Toshi::TGUIWidget* m_pCount = nullptr;
	int m_iCost = 0;
	int m_iCount = 0;
	Toshi::TListener<AFatalityHudElement, AParkInfo, AParkInfo::HumanFatalityEvent> m_oFatalityListener;
};

JPOG_ASSERT_SIZE(AFatalityHudElement, 0x4C);
