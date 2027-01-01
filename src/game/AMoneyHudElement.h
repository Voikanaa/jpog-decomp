#pragma once

#include "game/AHudElement.h"
#include "game/AParkInfo.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/AWeatherManager.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

class PGUISliderBar;

// The player's money, the rating of the park, and the date or the weather, which take turns (SimJP.exe, not exported;
// our names, except for the class).
class AMoneyHudElement : public AWidgetHudElement
{
public:
	AMoneyHudElement();
	~AMoneyHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	// Shows the changes that these tell about.
	void Connect(AParkInfo& info, AParkTime& time, APlayerInfo& player, AWeatherManager& weather);

protected:
	void Imp_UpdateAesthetics(float deltaTime) override;

	JPOG_DECLARE_GAME_CLASS()

	void ShowMoney(int money);
	void ShowRating(int rating); // in half stars
	void ShowDate(int month, int year);
	void ShowWeather(AWeatherManager::WEATHERTYPE weather, float temperature);
	void Resize();

	static bool TSTDCALL OnRatingChange(AMoneyHudElement* element, AParkInfo* info,
	                                    AParkInfo::ParkRatingChangeEvent* event);
	static bool TSTDCALL OnDateChange(AMoneyHudElement* element, AParkTime* time, AParkTime::CalendarEvent* event);
	static bool TSTDCALL OnMoneyChange(AMoneyHudElement* element, APlayerInfo* player,
	                                   APlayerInfo::MoneyChangeEvent* event);
	static bool TSTDCALL OnWeatherChange(AMoneyHudElement* element, AWeatherManager* manager,
	                                     AWeatherManager::AWeatherChangedEvent* event);

	Toshi::TGUIWidget* m_pMoney = nullptr;
	Toshi::TGUIWidget* m_pMonth = nullptr;
	Toshi::TGUIWidget* m_pYear = nullptr;
	Toshi::TGUIWidget* m_pTemperature = nullptr;
	Toshi::TGUIWidget* m_pWeather = nullptr;
	Toshi::TGUIWidget* m_pWeatherPanel = nullptr;
	Toshi::TGUIWidget* m_pDatePanel = nullptr;
	PGUISliderBar* m_pStars = nullptr;
	Toshi::TListener<AMoneyHudElement, AParkInfo, AParkInfo::ParkRatingChangeEvent> m_oRatingListener;
	Toshi::TListener<AMoneyHudElement, AParkTime, AParkTime::CalendarEvent> m_oDateListener;
	Toshi::TListener<AMoneyHudElement, APlayerInfo, APlayerInfo::MoneyChangeEvent> m_oMoneyListener;
	Toshi::TListener<AMoneyHudElement, AWeatherManager, AWeatherManager::AWeatherChangedEvent> m_oWeatherListener;
	float m_fSwapTime = 0.0f; // of the scheduler
};
