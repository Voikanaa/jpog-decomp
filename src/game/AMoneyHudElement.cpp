#include "game/AMoneyHudElement.h"

#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/GameKernel.h"
#include "game/WidgetText.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MONEY = 0x1;
constexpr float SWAP_TIME = 10.0f; // between the date and the weather
constexpr float FIRST_TEMPERATURE = 24.5f;

} // namespace

JPOG_DEFINE_CLASS(AMoneyHudElement, AWidgetHudElement)

AMoneyHudElement::AMoneyHudElement() = default;

AMoneyHudElement::~AMoneyHudElement() = default;

bool AMoneyHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("MoneyHUD"));
	const TGUIWidget& widget = *GetWidget();
	m_pMoney = widget.FindNamedChild("Money");
	m_pDatePanel = widget.FindNamedChild("DatePanel");
	m_pMonth = widget.FindNamedChild("Month");
	m_pYear = widget.FindNamedChild("Year");
	m_pWeatherPanel = widget.FindNamedChild("WeatherPanel");
	m_pTemperature = widget.FindNamedChild("Temperature");
	m_pWeather = widget.FindNamedChild("Weather");
	m_pStars = static_cast<PGUISliderBar*>(widget.FindNamedChild("Stars"));
	jpog::GiveText(*m_pTemperature);
	jpog::GiveText(*m_pMoney);
	jpog::GiveText(*m_pYear);
	ShowRating(AParkManager::GetParkInfo()->GetCurrent10Rating());
	ShowMoney(AParkManager::GetPlayerInfo()->GetPlayerMoney());
	AParkTime& time = *AParkManager::GetParkTime();
	ShowDate(static_cast<int>(time.GetCalanderMonth()), static_cast<int>(time.GetCalanderYear()));
	ShowWeather(AParkManager::GetWeatherManager()->GetCurrentWeather(), FIRST_TEMPERATURE);
	m_pWeatherPanel->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pDatePanel->SetState(TGUIWidget::STATE_VISIBLE, true);
	SetVisible(true);
	return true;
}

void AMoneyHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MONEY) != 0);
}

void AMoneyHudElement::Connect(AParkInfo& info, AParkTime& time, APlayerInfo& player, AWeatherManager& weather)
{
	m_oMoneyListener.Connect(&player.GetMoneyChangeEmitter(), this, OnMoneyChange, 0);
	m_oDateListener.Connect(&time.GetCalendarEmitter(), this, OnDateChange, 0);
	m_oRatingListener.Connect(&info.GetParkRatingChangeEmitter(), this, OnRatingChange, 0);
	m_oWeatherListener.Connect(&weather.GetWeatherChangeEmitter(), this, OnWeatherChange, 0);
}

void AMoneyHudElement::Imp_UpdateAesthetics(float)
{
	const float time = jpog::GetGameKernel()->GetScheduler()->GetTotalTime();
	if (time <= m_fSwapTime)
		return;
	for (TGUIWidget* panel : {m_pWeatherPanel, m_pDatePanel})
		panel->SetState(TGUIWidget::STATE_VISIBLE, !panel->IsVisible());
	m_fSwapTime = time + SWAP_TIME;
}

void AMoneyHudElement::ShowMoney(int money)
{
	ALocale::FormatMoney(money, jpog::GetOwnText(*m_pMoney));
	m_pMoney->SetState(TGUIWidget::STATE_SELECTED, money < 0); // another colour for a debt
	Resize();
}

void AMoneyHudElement::ShowRating(int rating)
{
	m_pStars->SetCurrentValue(static_cast<float>(rating) / 2.0f);
	Resize();
}

void AMoneyHudElement::ShowDate(int month, int year)
{
	jpog::FormatText(*m_pYear, TWString("%d"), year);
	m_pMonth->SetParameter(0, ALocale::GetMonthNameShort(month));
	Resize();
}

void AMoneyHudElement::ShowWeather(AWeatherManager::WEATHERTYPE weather, float temperature)
{
	m_pWeather->SetParameter(0, AWeatherManager::GetWeatherTypeLabel(weather));
	ALocale::FormatTemperature(temperature, jpog::GetOwnText(*m_pTemperature));
	Resize();
}

void AMoneyHudElement::Resize()
{
	GetWidget()->Layout(-1, -1);
	GetWidget()->Pack();
}

bool TSTDCALL AMoneyHudElement::OnRatingChange(AMoneyHudElement* element, AParkInfo*,
                                               AParkInfo::ParkRatingChangeEvent* event)
{
	element->ShowRating(event->GetNew10Rating());
	return true;
}

bool TSTDCALL AMoneyHudElement::OnDateChange(AMoneyHudElement* element, AParkTime*, AParkTime::CalendarEvent* event)
{
	element->ShowDate(event->GetMonth(), event->GetYear());
	return true;
}

bool TSTDCALL AMoneyHudElement::OnMoneyChange(AMoneyHudElement* element, APlayerInfo*,
                                              APlayerInfo::MoneyChangeEvent* event)
{
	element->m_pMoney->SetState(TGUIWidget::STATE_VISIBLE, event->m_bIsEnabled);
	if (event->m_bIsEnabled)
		element->ShowMoney(event->m_iMoney);
	return true;
}

bool TSTDCALL AMoneyHudElement::OnWeatherChange(AMoneyHudElement* element, AWeatherManager*,
                                                AWeatherManager::AWeatherChangedEvent* event)
{
	element->ShowWeather(event->m_eWeather, event->m_fTemperature);
	return true;
}
