#include "game/ALocale.h"
#include "game/AMoneyHudElement.h"
#include "game/AParkStatsHudElement.h"
#include "game/AUnitLabelHudElement.h"
#include "game/AUnitStatsHudElement.h"
#include "game/ParkGui.h"
#include "game/TestDinosaur.h"
#include "pguicore/PGUISliderBar.h"

#include <doctest/doctest.h>

using jpog::test::GuiSystem;
using Toshi::TGUIWidget;

namespace
{

std::string Bars()
{
	std::string text;
	for (int i = 1; i <= 6; ++i)
	{
		const std::string number = std::to_string(i);
		text += "widget {\ntype = PGUIDialog;\nname = Panel" + number + ";\nstyle = Label;\nEnabled = true;\n" +
		        GuiSystem::Widget("PGUIDialog", ("StatIcon" + number).c_str(), "Label") +
		        GuiSystem::Widget("PGUISliderBar", ("StatSlider" + number).c_str(), "Slider") + "}\n";
	}
	return text;
}

std::string Labels(std::initializer_list<const char*> names)
{
	std::string text;
	for (const char* name : names)
		text += GuiSystem::Widget("PGUIDialog", name, "Label");
	return text;
}

// A park with these parts of the HUD.
class HudPark : public jpog::test::ParkGui<jpog::test::DinosaurPark>
{
public:
	HudPark() : ParkGui(GetDialogs(), {}) {}

	template <class Element> Element& Add()
	{
		auto* element = new Element();
		CHECK(element->Init());
		GetSystem().AddHudElement(element);
		element->SetHudVisibility(static_cast<AGUIGameHUD::HUDComponents>(0xFFFF));
		return *element;
	}

private:
	static std::string GetDialogs()
	{
		for (const Toshi::TClass* used : {&PGUISliderBar::m_sClass})
			CHECK(used != nullptr);
		return GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Dialog("MoneyHUD") +
		       Labels({"Money", "DatePanel", "Month", "Year", "WeatherPanel", "Temperature", "Weather"}) +
		       "widget {\ntype = PGUISliderBar;\nname = Stars;\nstyle = Slider;\nEnabled = true;\nVisible = true;\n"
		       "valuemin = 0.0;\nvaluemax = 5.0;\n}\n" +
		       GuiSystem::Dialog("ParkStatHUD") + Labels({"StatValue1", "StatValue2"}) +
		       GuiSystem::Dialog("UnitLabelHUD") + Labels({"Message"}) + GuiSystem::Dialog("UnitStatHUD") +
		       Labels({"LeftEnd", "Crown", "Gauge", "Score"}) + Bars();
	}
};

TGUIWidget& Child(const AWidgetHudElement& element, const char* name)
{
	TGUIWidget* child = element.GetWidget()->FindNamedChild(name);
	REQUIRE(child != nullptr);
	return *child;
}

std::string TextOf(const AWidgetHudElement& element, const char* name)
{
	return GuiSystem::GetText(Child(element, name));
}

} // namespace

TEST_SUITE("HUD elements of the park")
{
	TEST_CASE("the money, and the date or the weather")
	{
		HudPark park;
		auto& element = park.Add<AMoneyHudElement>();
		element.Connect(*AParkManager::GetParkInfo(), *AParkManager::GetParkTime(), *AParkManager::GetPlayerInfo(),
		                *AParkManager::GetWeatherManager());
		CHECK(element.IsShown());
		CHECK(GuiSystem::IsVisible(Child(element, "DatePanel")));
		CHECK_FALSE(GuiSystem::IsVisible(Child(element, "WeatherPanel")));

		APlayerInfo& player = *AParkManager::GetPlayerInfo();
		player.SetInitialMoney(0);
		player.CheatGiveMoney(1500);
		CHECK(TextOf(element, "Money") ==
		      Toshi::TCString(ALocale::FormatMoney(player.GetPlayerMoney()).GetLocalisedString()).GetString(0));
		CHECK_FALSE(Child(element, "Money").IsState(TGUIWidget::STATE_SELECTED));
		APlayerInfo::MoneyChangeEvent debt(-20, 0, true);
		player.GetMoneyChangeEmitter().Throw(&debt);
		CHECK(Child(element, "Money").IsState(TGUIWidget::STATE_SELECTED));
		APlayerInfo::MoneyChangeEvent off(7, 0, false);
		player.GetMoneyChangeEmitter().Throw(&off);
		CHECK_FALSE(GuiSystem::IsVisible(Child(element, "Money")));

		AParkTime::CalendarEvent date(4, 2007);
		AParkManager::GetParkTime()->GetCalendarEmitter().Throw(&date);
		CHECK(TextOf(element, "Year") == "2007");

		AParkInfo::ParkRatingChangeEvent rating(7, 6);
		AParkManager::GetParkInfo()->GetParkRatingChangeEmitter().Throw(&rating);
		CHECK(static_cast<PGUISliderBar&>(Child(element, "Stars")).GetCurrentValue() == 3.5f);

		AWeatherManager::AWeatherChangedEvent weather{AWeatherManager::WEATHER_NORMAL, 31.0f};
		AParkManager::GetWeatherManager()->GetWeatherChangeEmitter().Throw(&weather);
		CHECK(TextOf(element, "Temperature") ==
		      Toshi::TCString(ALocale::FormatTemperature(31.0f).GetLocalisedString()).GetString(0));
	}

	TEST_CASE("how many dinosaurs and visitors there are")
	{
		HudPark park;
		auto& element = park.Add<AParkStatsHudElement>();
		park.Create("raptor");
		AParkManager::GetParkStats()->SetStatistic(AParkStatistics::STATISTIC_VISITOR_POPULATION, 42.0f);
		element.Update(0.1f);
		CHECK(TextOf(element, "StatValue1") == "1");
		CHECK(TextOf(element, "StatValue2") == "42");
	}

	TEST_CASE("the name and the state of the selected unit")
	{
		HudPark park;
		auto& label = park.Add<AUnitLabelHudElement>();
		auto& stats = park.Add<AUnitStatsHudElement>();
		AUnitSelection& selection = *AParkManager::GetUnitSelection();
		label.Connect(selection);
		stats.Connect(selection);
		label.Update(0.1f);
		stats.Update(0.1f);
		CHECK_FALSE(label.IsShown());
		CHECK_FALSE(stats.IsShown());

		TestDinosaur& trex = park.Create("trex");
		TestDinosaur& raptor = park.Create("raptor");
		raptor.SetVar(AActiveUnit::VAR_HEALTH, 0.25f);
		const auto nameOf = [](const AUnit& unit)
		{ return std::string(Toshi::TCString(unit.GetScreenName().GetLocalisedString()).GetString(0)); };
		selection.SetTargetedUnit(&trex);
		label.Update(0.1f);
		CHECK(label.IsShown());
		CHECK(TextOf(label, "Message") == nameOf(trex));

		// The selected unit is more important than the one that the pointer is at.
		selection.SetSelectedUnit(&raptor);
		stats.Update(0.1f);
		CHECK(stats.IsShown());
		CHECK(TextOf(label, "Message") == nameOf(raptor));
		CHECK(static_cast<PGUISliderBar&>(Child(stats, "StatSlider6")).GetCurrentValue() == 0.25f);
		CHECK(GuiSystem::IsVisible(Child(stats, "Panel6")));

		selection.SetSelectedUnit(nullptr);
		CHECK(TextOf(label, "Message") == nameOf(trex));
		selection.SetTargetedUnit(nullptr);
		label.Update(0.1f);
		stats.Update(0.1f);
		CHECK_FALSE(label.IsShown());
		CHECK_FALSE(stats.IsShown());
	}
}
