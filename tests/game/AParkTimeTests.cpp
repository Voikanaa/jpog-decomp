#include "game/AParkTime.h"
#include "toshi/kernel/TEvent.h"

#include <doctest/doctest.h>
#include <utility>
#include <vector>

namespace
{

std::vector<std::pair<int, int>> s_aMonths;

struct Receiver
{
	static bool TSTDCALL OnMonth(Receiver*, AParkTime*, AParkTime::CalendarEvent* event)
	{
		s_aMonths.emplace_back(event->GetMonth(), event->GetYear());
		return true;
	}
};

} // namespace

TEST_CASE("AParkTime: a month takes five minutes")
{
	AParkTime time;
	CHECK(time.GetCalanderYear() == 2000);
	CHECK(time.GetCalanderMonth() == 0);

	Receiver receiver;
	Toshi::TListener<Receiver, AParkTime, AParkTime::CalendarEvent> listener;
	listener.Connect(&time.GetCalendarEmitter(), &receiver, &Receiver::OnMonth, 0);
	s_aMonths.clear();
	time.Create();
	for (int i = 0; i < 13; ++i)
	{
		time.IncrementTime(300.0f, i < 2);
		CHECK_FALSE(time.IsNewMonth()); // only after the end of the month
		time.IncrementTime(0.5f, false);
		CHECK(time.IsNewMonth());
	}
	time.IncrementTime(0.5f, false);
	CHECK_FALSE(time.IsNewMonth());
	CHECK(time.GetOpenParkTime() == 600.0f);
	CHECK(time.GetTotalParkTime() == 3907.0f);
	CHECK(time.GetTotalGameMonths() == doctest::Approx(13.0233f));
	CHECK(time.GetTotalGameYears() == doctest::Approx(1.08528f));
	CHECK(s_aMonths.size() == 14);
	CHECK(s_aMonths.front() == std::pair(0, 2000));
	CHECK(s_aMonths[11] == std::pair(11, 2000));
	CHECK(s_aMonths[12] == std::pair(0, 2001));
	CHECK(s_aMonths.back() == std::pair(1, 2001));
}

TEST_CASE("AParkTime: seconds and dates")
{
	AParkTime time;
	int seconds = 0;
	int quarters = 0;
	for (int i = 0; i < 40; ++i)
	{
		time.IncrementTime(0.125f, true);
		seconds += time.IsNewSecond() ? 1 : 0;
		quarters += time.IsNewQuarterSecond() ? 1 : 0;
	}
	CHECK(seconds == 5);
	CHECK(quarters == 40); // the original's flaw

	int month = -1;
	unsigned int year = 0;
	time.ConvertTimeToDate(3600.0f * 2.0f + 300.0f * 5.0f + 299.0f, month, year);
	CHECK(month == 5);
	CHECK(year == 2002);
}
