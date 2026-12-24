#include "game/AUnitTimer.h"
#include "game/TestGameKernel.h"
#include "toshi/kernel/time/THPTimer.h"

#include <doctest/doctest.h>

TEST_CASE("AUnitTimer: runs out")
{
	const TestGameKernel kernel;
	Toshi::THPTimer& clock = *kernel->GetSystemTimer();
	clock.Update();

	AUnitTimer timer;
	CHECK(timer.GetTimerLife() == 0.0f);
	timer.SetTimer(0.0f);
	CHECK(timer.GetTimerStart() == clock.GetCurrent());
	CHECK(!timer.IsTimerUp()); // no time has passed
	while (clock.GetCurrent() == timer.GetTimerStart())
		clock.Update();
	CHECK(timer.IsTimerUp());

	timer.SetTimer(1000.0f);
	CHECK(!timer.IsTimerUp());
	const AUnitTimer copy(timer);
	CHECK(AUnitTimer(copy).GetTimerLife() == 1000.0f);
}

TEST_CASE("AUnitTimers: numbers from ten on are always up")
{
	const TestGameKernel kernel;
	kernel->GetSystemTimer()->Update();

	AUnitTimers timers;
	timers.SetTimer(9, 1000.0f);
	CHECK(!timers.IsTimerUp(9));
	CHECK(timers.GetTimerLife(9) == 1000.0f);
	CHECK(timers.GetTimerLife(8) == 0.0f);
	timers.CreateTimer(0, 5.0f);
	CHECK(timers.GetTimerLife(0) == 5.0f);
	CHECK(timers.GetTimerStart(0) == timers.GetTimerStart(9));

	timers.SetTimer(10, 1000.0f);
	CHECK(timers.IsTimerUp(10));
	CHECK(timers.GetTimerLife(10) == 0.0f);
	CHECK(timers.GetTimerStart(10) == 0.0f);

	AUnitTimer timer;
	timer.SetTimer(3.0f);
	CHECK(AUnitTimers(timer).GetTimerLife(0) == 0.0f);
}
