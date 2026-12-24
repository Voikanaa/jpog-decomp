// Herds of dinosaurs.

#include "game/AFlock.h"
#include "game/AFlockManager.h"
#include "game/SaveFixture.h"
#include "game/TestVisibleUnit.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TVector3;

namespace
{

struct Fixture : jpog::test::VisiblePark
{
	Fixture()
	    : VisiblePark("Unit { TClass = TestVisibleUnit; } Flags { UnitFlags = 2048; } Animations { Model = raptor; }\n")
	{
	}

	TestVisibleUnit& Join(AFlock& flock, const TVector3& position, const TVector3& facing = TVector3(1.0f, 0.0f, 0.0f))
	{
		TestVisibleUnit& unit = Create(position, facing);
		REQUIRE(flocks.JoinFlock(&flock, unit.GetUID()));
		unit.SetFlock(&flock);
		return unit;
	}
	AFlock& MakeFlock(int maxSize = 5)
	{
		AFlock* flock = flocks.CreateFlock();
		CHECK(flock->Create(static_cast<AFlock::FLOCK_MODES>(1), 10.0f, 4.0f, 30.0f, maxSize));
		return *flock;
	}

	AFlockManager flocks;
};

void CheckNear(const TVector3& value, const TVector3& expected)
{
	CAPTURE(value.x);
	CAPTURE(value.y);
	CAPTURE(value.z);
	CHECK((value - expected).MagnitudeSq() < 1e-9f);
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "AFlock: members come and go")
{
	AFlock& flock = MakeFlock(3);
	CHECK(flock.GetAlphaUnit() == nullptr);
	CHECK_FALSE(flock.SetAlpha(1));
	TestVisibleUnit& first = Join(flock, TVector3(0.0f, 0.0f, 0.0f));
	TestVisibleUnit& second = Join(flock, TVector3(1.0f, 0.0f, 0.0f));
	CHECK_FALSE(flocks.JoinFlock(&flock, second.GetUID())); // is a member
	TestVisibleUnit& third = Join(flock, TVector3(2.0f, 0.0f, 0.0f));
	CHECK(flock.IsFlockFull());
	CHECK_FALSE(flocks.JoinFlock(&flock, Create().GetUID()));
	CHECK(flock.GetFlockSize() == 3);
	CHECK(flock.GetAlphaUnit() == &first);
	CHECK(flock.SetAlpha(third.GetUID()));
	CHECK(flock.GetAlphaUnit() == &third);
	CHECK(flock.GetFlockUnits().Last()->GetUnit() == &second);

	CHECK_FALSE(flocks.LeaveFlock(&flock, third.GetUID()));
	CHECK(flock.GetAlphaUnit() == &first); // the next one
	CHECK_FALSE(flock.RemoveUnitInternal(third.GetUID()));
	flock.SetMaxFlockSize(1);
	CHECK(flock.GetFlockSize() == 1);
	CHECK(second.GetFlock() == nullptr);
	CHECK(first.GetFlock() == &flock);
	flocks.DestroyFlock(&flock);
	CHECK(first.GetFlock() == nullptr);
}

TEST_CASE_FIXTURE(Fixture, "AFlock: herds of one end, and herds join")
{
	AFlock& pair = MakeFlock();
	TestVisibleUnit& first = Join(pair, TVector3(0.0f, 0.0f, 0.0f));
	TestVisibleUnit& second = Join(pair, TVector3(1.0f, 0.0f, 0.0f));
	CHECK(flocks.LeaveFlock(&pair, first.GetUID()));
	CHECK(second.GetFlock() == nullptr);

	AFlock& flock = MakeFlock(3);
	AFlock& other = MakeFlock();
	Join(flock, TVector3(0.0f, 0.0f, 0.0f));
	TestVisibleUnit& a = Join(other, TVector3(0.0f, 0.0f, 0.0f));
	TestVisibleUnit& b = Join(other, TVector3(0.0f, 0.0f, 0.0f));
	TestVisibleUnit& c = Join(other, TVector3(0.0f, 0.0f, 0.0f));
	CHECK_FALSE(flocks.MergeFlocks(&flock, &other)); // there is no room for all
	CHECK(a.GetFlock() == &other);
	CHECK(b.GetFlock() == &flock);
	CHECK(c.GetFlock() == &flock);
	flock.SetMaxFlockSize(4);
	CHECK(flocks.MergeFlocks(&flock, &other));
	CHECK(a.GetFlock() == &flock);
	CHECK(flock.GetFlockSize() == 4);
}

TEST_CASE_FIXTURE(Fixture, "AFlock: the middle and the direction are mostly those of the alpha")
{
	AFlock& flock = MakeFlock();
	flocks.Update(0.1f);
	CheckNear(flock.GetCentreMass(), TVector3(0.0f, 0.0f, 0.0f));
	CheckNear(flock.GetAlignmentDir(), TVector3(1.0f, 0.0f, 0.0f));

	Join(flock, TVector3(10.0f, 0.0f, 0.0f), TVector3(0.0f, 0.0f, 1.0f));
	TestVisibleUnit& second = Join(flock, TVector3(20.0f, 0.0f, 40.0f));
	flocks.Update(0.1f);
	CheckNear(flock.GetCentreMass(), TVector3(0.2f * 15.0f + 8.0f, 0.0f, 0.2f * 20.0f));
	CheckNear(flock.GetAlignmentDir(), TVector3(0.1f, 0.0f, 0.9f));
	CHECK_FALSE(flock.IsWithinFlockMass(second));
	TestVisibleUnit& near = Create(TVector3(11.0f, 0.0f, 9.0f)); // 5 away: the square is less than 30
	CHECK(flock.IsWithinFlockMass(near));
	near.SetPosition(TVector3(11.0f, 0.0f, 10.0f));
	CHECK_FALSE(flock.IsWithinFlockMass(near));
}

TEST_CASE_FIXTURE(Fixture, "AFlock: members keep together, but not too close")
{
	AFlock& flock = MakeFlock();
	TestVisibleUnit& unit = Join(flock, TVector3(0.0f, 0.0f, 0.0f));
	TVector3 direction;
	CHECK_FALSE(flock.CalcLocalParams(unit, direction));
	CheckNear(direction, TVector3(0.0f, 0.0f, 1.0f)); // what TVector3::Normalise makes of no direction

	// Between both ranges only the direction counts.
	TestVisibleUnit& other = Join(flock, TVector3(6.0f, 0.0f, 0.0f), TVector3(0.0f, 0.0f, 1.0f));
	CHECK(flock.CalcLocalParams(unit, direction));
	CheckNear(direction, TVector3(0.0f, 0.0f, 1.0f));
	const float half = 0.70710678f;
	other.SetPosition(TVector3(20.0f, 0.0f, 0.0f));
	CHECK(flock.CalcLocalParams(unit, direction));
	CheckNear(direction, TVector3(half, 0.0f, half));
	other.SetPosition(TVector3(2.0f, 0.0f, 0.0f));
	CHECK(flock.CalcLocalParams(unit, direction));
	CheckNear(direction, TVector3(-half, 0.0f, half));

	unit.m_uiDrive = 0xB; // flees
	CHECK_FALSE(flock.CalcLocalParams(unit, direction));
	CheckNear(direction, TVector3(0.0f, 0.0f, 0.0f));
}

TEST_CASE_FIXTURE(Fixture, "AFlock: needs and what it hunts")
{
	AFlock& flock = MakeFlock();
	const TestVisibleUnit& prey = Create();
	CHECK(flock.GetFlockTarget() == nullptr);
	flock.SetFlockNeed(1, true);
	flock.SetFlockNeed(4, true);
	CHECK(flock.GetFlockNeed(1));
	CHECK_FALSE(flock.GetFlockNeed(2));
	CHECK(flock.GetNeedCount() == 2);
	flock.SetFlockTarget(prey.GetUID());
	flock.SetFlockNeed(1, false);
	CHECK_FALSE(flock.GetFlockNeed(1));
	CHECK(flock.GetFlockTarget() == &prey);
	flock.SetFlockNeed(4, false);
	CHECK(flock.GetFlockTarget() == nullptr);
}

TEST_CASE_FIXTURE(Fixture, "AFlockManager: saves the herds")
{
	AFlock& flock = MakeFlock();
	Join(flock, TVector3(10.0f, 0.0f, 0.0f));
	TestVisibleUnit& dying = Join(flock, TVector3(30.0f, 0.0f, 0.0f));
	flocks.Update(0.0f);
	MakeFlock(); // an empty one
	manager->DestroyUnit(&dying);

	TestVisibleUnit& last = Join(flock, TVector3(40.0f, 0.0f, 0.0f));
	flock.SetAlpha(last.GetUID());

	AFlockManager others; // takes the same units
	const std::string text = jpog::test::CheckSaved(flocks, others);
	CHECK(last.GetFlock() != &flock);
	REQUIRE(last.GetFlock() != nullptr);
	CHECK(last.GetFlock()->GetAlphaUnit() == &last);
	CHECK(last.GetFlock()->GetFlockSize() == 2);
	CHECK(last.GetFlock()->GetCohesionRange() == 10.0f);
	CHECK(last.GetFlock()->GetSeparationRange() == 4.0f);
	CHECK(last.GetFlock()->GetFlockRadius() == 30.0f);
	CHECK(last.GetFlock()->GetMaxFlockSize() == 5);
	CHECK(text.find("NumFlocks") != std::string::npos);
	CHECK(text.find("NumUnits") != text.rfind("NumUnits"));
	flocks.SetRenderDebugData(true);
	CHECK(flocks.GetRenderDebugData());
	flocks.RenderDebugData();
}
