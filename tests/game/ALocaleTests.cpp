// Numbers, dates and texts for the player, with texts like those of the English game.

#include "game/ALocale.h"
#include "game/TestGameKernel.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/kernel/strings/TWStringPool.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TCString;
using Toshi::TLString;
using Toshi::TWString;

namespace
{

std::string Text(const TLString& text)
{
	return TCString(text.GetLocalisedString()).GetString(0);
}

TLString Make(const char* text)
{
	return Toshi::TSystem::GetLocale()->GetTemporary(TWString(text));
}

void AddTexts(int id, std::initializer_list<const char*> texts)
{
	for (const char* text : texts)
		Toshi::TSystem::GetLocale()->Insert(id++, Toshi::TSystem::GetWStringPool()->Get(TWString(text).GetString(0)));
}

struct Fixture
{
	Fixture()
	{
		AddTexts(0x1C06, {"%d days", "%d months", "1 day", "1 month", "1 week", "1 year", "%d weeks", "%d years", "-$",
		                  "$", ",", "%0.1f C", "%0.1f F", "January", "February"});
		AddTexts(0x1C1D, {"November", "December", "Jan", "Feb"});
		AddTexts(0x1C2A, {"Dec"});
		AddTexts(0x1C3C, {"cm", "centimeters", "centimeter", "0.01",   "m",  "meters", "meter", "1",
		                  "km", "kilometers",  "kilometer",  "1000",   "in", "inches", "inch",  "0.0254",
		                  "ft", "feet",        "foot",       "0.3048", "mi", "miles",  "mile",  "1609.344"});
		ALocale::SetMeasurementSystem(ALocale::MeasurementSystem_Metric);
	}
	~Fixture() { ALocale::SetMeasurementSystem(ALocale::MeasurementSystem_Metric); }

	TestGameKernel kernel;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "ALocale: distances and temperatures")
{
	const auto pool = [](const char* name) { return Toshi::TSystem::GetCStringPool()->Get(name); };
	CHECK(ALocale::FindMeasurementSystem(pool("metric")) == ALocale::MeasurementSystem_Metric);
	CHECK(ALocale::FindMeasurementSystem(pool("imperial")) == ALocale::MeasurementSystem_Imperial);
	CHECK(ALocale::FindMeasurementSystem(pool("nautical")) == ALocale::MeasurementSystem_Unknown);

	CHECK(Text(ALocale::FormatDistance(2500.0f)) == "2.50 km");
	CHECK(Text(ALocale::FormatDistance(1999.0f)) == "1999.00 m");
	CHECK(Text(ALocale::FormatDistance(1.5f)) == "150.00 cm");
	CHECK(Text(ALocale::FormatDistance(-3.0f)) == "-300.00 cm");
	CHECK(Text(ALocale::FormatDistanceLong(3400.0f)) == "3 kilometers");
	CHECK(Text(ALocale::FormatDistanceLong(2.5f)) == "2 meters"); // to the even number
	CHECK(Text(ALocale::FormatDistanceLong(0.01f)) == "1 centimeter");
	CHECK(Text(ALocale::FormatDistanceLong(0.0f)) == "1 centimeter");
	CHECK(Text(ALocale::FormatTemperature(21.55f)) == "21.5 C");

	ALocale::SetMeasurementSystem(ALocale::MeasurementSystem_Imperial);
	CHECK(*ALocale::GetMeasurementSystemName(ALocale::GetMeasurementSystem()) == "imperial");
	CHECK(Text(ALocale::FormatDistance(3218.688f)) == "2.00 mi");
	CHECK(Text(ALocale::FormatDistance(3.048f)) == "10.00 ft");
	CHECK(Text(ALocale::FormatDistanceLong(0.254f)) == "10 inches");
	CHECK(Text(ALocale::FormatTemperature(20.0f)) == "68.0 F");
}

TEST_CASE_FIXTURE(Fixture, "ALocale: money")
{
	CHECK(Text(ALocale::FormatMoney(0)) == "$0");
	CHECK(Text(ALocale::FormatMoney(999)) == "$999");
	CHECK(Text(ALocale::FormatMoney(-1002)) == "-$1,002");
	CHECK(Text(ALocale::FormatMoney(1000000)) == "$1,000,000");
	CHECK(Text(ALocale::FormatMoney(2147483647)) == "$2,147,483,647");
	CHECK(Text(ALocale::FormatMoney(-2147483647 - 1)) == "-$2,147,483,648");
}

TEST_CASE_FIXTURE(Fixture, "ALocale: dates and times")
{
	Toshi::TDateTime date{};
	date.m_usYear = 2003;
	date.m_ucMonth = 1;
	date.m_ucDay = 7;
	date.m_ucHour = 8;
	date.m_ucMinute = 5;
	date.m_ucSecond = 59;
	CHECK(Text(ALocale::FormatDate(date)) == "7 Feb 2003 8:05:59");
	date.m_ucMonth = 12;
	CHECK(Text(ALocale::FormatDate(date)) == "7 Dec 2003 8:05:59");
	CHECK(Text(ALocale::GetMonthNameLong(1)) == "February");
	CHECK(Text(ALocale::GetMonthNameShort(0)) == "Jan");

	CHECK(Text(ALocale::FormatTime(0.0f)) == "0 days");
	CHECK(Text(ALocale::FormatTime(1.0f)) == "1 day");
	CHECK(Text(ALocale::FormatTime(19.9f)) == "1 day");
	CHECK(Text(ALocale::FormatTime(-20.0f)) == "2 days");
	CHECK(Text(ALocale::FormatTime(74.0f)) == "7 days");
	CHECK(Text(ALocale::FormatTime(75.0f)) == "1 week");
	CHECK(Text(ALocale::FormatTime(299.0f)) == "3 weeks");
	CHECK(Text(ALocale::FormatTime(300.0f)) == "1 month");
	CHECK(Text(ALocale::FormatTime(3599.0f)) == "11 months");
	CHECK(Text(ALocale::FormatTime(3600.0f)) == "1 year");
	CHECK(Text(ALocale::FormatTime(9000.0f)) == "2 years");
}

TEST_CASE_FIXTURE(Fixture, "ALocale: one value in a text")
{
	TWString money("Costs %$ now");
	TWString time("Takes %#.");
	TWString number("%d of 9");
	TWString fraction("%.1f stars");
	CHECK(Text(ALocale::MagicFormat(money, 1500)) == "Costs $1,500 now");
	CHECK(Text(ALocale::MagicFormat(money, 1500.9f)) == "Costs $1,500 now");
	CHECK(Text(ALocale::MagicFormat(time, 600)) == "Takes 2 months.");
	CHECK(Text(ALocale::MagicFormat(time, 600.0f)) == "Takes 2 months.");
	CHECK(Text(ALocale::MagicFormat(number, 4)) == "4 of 9");
	CHECK(Text(ALocale::MagicFormat(fraction, 2.5f)) == "2.5 stars");
}

TEST_CASE_FIXTURE(Fixture, "ALocale: tags in a text")
{
	const PPropertyValue one(1);
	const PPropertyValue many(1200);
	const PPropertyValue seconds(600.0f);
	const PPropertyValue name(Make("Rex"));
	const PPropertyValue pooled(Toshi::TSystem::GetWStringPool()->Get(TWString("Blue").GetString(0)));
	CHECK(Text(ALocale::FormatTags(Make("plain"))) == "plain");
	CHECK(Text(ALocale::FormatTags(Make(""))).empty());
	CHECK(Text(ALocale::FormatTags(Make("100%% %x %"))) == "100% %x %");
	CHECK(Text(ALocale::FormatTags(Make("%1 and %2, %1"), name, pooled)) == "Rex and Blue, Rex");
	CHECK(Text(ALocale::FormatTags(Make("%1 %{2:goat:goats}, %3 %{3:goat:goats}"), name, many, one)) ==
	      "Rex goats, 1 goat");
	CHECK(Text(ALocale::FormatTags(Make("%{1:$}, %{2:$}, %{2:#}, %{1:#}, %2"), many, seconds)) ==
	      "$1,200, $600, 2 months, *ERROR*, 600.000000");
	CHECK(Text(ALocale::FormatTags(Make("Press %{command:Jump}!"))) == "Press (KEY Jump)!");
	CHECK(Text(ALocale::FormatTags(Make("[%{1:a::b}%{x:$}%{1}]"), one)) == "[]");
	CHECK(Text(ALocale::FormatTags(Make("%{1::s}|%{1:$"), many)) == "s|%{1:$");
	CHECK(Text(ALocale::FormatTags(Make("[%2%{4:$}%0]"), one)) == "[]"); // there is only one value
	CHECK(Text(ALocale::FormatTags(Make("%1"), PPropertyValue())) == "*ERROR*");

	AddTexts(100, {"%1-%2-%3"});
	CHECK(Text(ALocale::FormatTags(100)) == "--");
	CHECK(Text(ALocale::FormatTags(100, one)) == "1--");
	CHECK(Text(ALocale::FormatTags(100, one, many)) == "1-1200-");
	CHECK(Text(ALocale::FormatTags(100, one, many, name)) == "1-1200-Rex");
}
