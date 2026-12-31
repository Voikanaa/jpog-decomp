// The visitors of a ride, with one that does nothing itself. Expected values are worked out by hand.

#include "game/AUnitFactoryUnitType.h"
#include "game/AVisRideComponent.h"
#include "game/DeclareClass.h"
#include "game/SaveFixture.h"
#include "game/TestVisitors.h"
#include "game/UnitFiles.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>
#include <vector>

using jpog::test::Pooled;
using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;

namespace
{

class TestRide : public AVisRideComponent
{
	JPOG_DECLARE_GAME_CLASS()

public:
	Toshi::TManagedPtr<AUnitProxy>& GetRideUnit() override { return m_pUnit; }
	Toshi::TLString GetUnitName() override { return {}; }

	bool CommenceRide() override
	{
		m_sLog += "go ";
		return true;
	}
	bool IsRideComplete() override { return m_bIsComplete; }
	bool DetachVisitorsFromRide() override
	{
		m_sLog += "detach ";
		return true;
	}
	bool UpdateVisitorsOnRide(float) override
	{
		m_sLog += "update ";
		return true;
	}
	bool AttachVisitorsToRide() override
	{
		m_sLog += "attach ";
		return true;
	}
	void AttachRescuedVisitorToRide(AVisibleUnit*) override { m_sLog += "rescue "; }
	void PurchaseNewUnit() override {}
	bool CanRideBeOpen() override { return m_bCanBeOpen; }
	void CanJumpToUnit(bool&, bool&) override {}
	void JumpToUnit(const PPropertyValue&) override {}
	AAccessorTable* GetAccessorTable() override { return &sm_oAccessorTable; }

	using AVisRideComponent::EjectVisitorsFromUnit;
	using AVisRideComponent::FindUserInList;
	using AVisRideComponent::GetRideState;
	using AVisRideComponent::GetVisitorsInQueCount;
	using AVisRideComponent::Imp_UpdateControl;
	using AVisRideComponent::IsRideEntryLocked;
	using AVisRideComponent::IsRideExitLocked;
	using AVisRideComponent::m_bCanLeaveQueue;
	using AVisRideComponent::m_eStatus;
	using AVisRideComponent::PATH_ENTER;
	using AVisRideComponent::PATH_LEAVE;
	using AVisRideComponent::PATH_LEAVE_QUEUE;
	using AVisRideComponent::PATH_QUEUE;
	using AVisRideComponent::RIDE_BOARDING;
	using AVisRideComponent::RIDE_CLOSED;
	using AVisRideComponent::RIDE_ENDING;
	using AVisRideComponent::RIDE_LEAVING;
	using AVisRideComponent::RIDE_RUNNING;
	using AVisRideComponent::RIDE_STARTING;
	using AVisRideComponent::STATUS_CLOSED;
	using AVisRideComponent::STATUS_NONE;
	using AVisRideComponent::STATUS_QUEUE_FULL;

	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
	std::string m_sLog;
	bool m_bIsComplete = false;
	bool m_bCanBeOpen = true;
};

// Like the versions of the real rides: without a minor one a save has another value.
JPOG_DEFINE_CLASS_WITH_VERSION(TestRide, AVisRideComponent, 0x10001)

using UIDMaps = std::vector<std::unique_ptr<AUIDMap>>;
UIDMaps* g_pGuests = nullptr; // one for each guest. The lists of the ride still point at those that have gone

class RideGuest : public Guest
{
public:
	RideGuest() { g_pGuests->emplace_back(std::make_unique<AUIDMap>())->Store(*this, m_pProxy); }
	void MoveVisitorToTerrain(TVector2& position, bool) override { m_vPlace = position; }
	void UnitHasExitedBuilding(AUnit&, LeaveBuildingReason reason) override { m_iReason = static_cast<int>(reason); }

	int m_iReason = -1;
	TVector2 m_vPlace{0.0f, 0.0f};
};

struct Fixture : VisitorPark
{
	Fixture()
	{
		g_pGuests = &guests;
		park.info.Create();
		jpog::test::WriteUnit(folder, "ride.ini",
		                      "Unit { TClass = TestUnit; }\nBuilding { MaxCapacity = 8; }\nTraits { Health = 1000; }\n"
		                      "Capacity = 10; MinVisitorFee = 1; MaxVisitorFee = 50; InitialVisitorFee = 10;\n"
		                      "VisitorFeeStep = 2; ExpectedVisitorFee = 20; MaxVisitorsOnRide = 2;\n"
		                      "MaxVisitorsInQue = 1; ExitFromQueueAvailable = 1;\n");
		type = units->GetUnitType("ride");
		building = std::make_unique<TestBuilding>(type, 0, 0, 1.0f);
		ride.Initialise(*building, type->GetProperties());
	}

	~Fixture() { g_pGuests = nullptr; }

	UIDMaps guests;
	AUnitFactoryUnitType* type = nullptr;
	std::unique_ptr<TestBuilding> building;
	TestRide ride;
};

} // namespace

TEST_SUITE("AVisRideComponent")
{
	TEST_CASE_FIXTURE(Fixture, "a full ride goes and comes back")
	{
		RideGuest a;
		RideGuest b;
		CHECK(ride.GetMaxVisitorsOnRideCount() == 2);
		CHECK(ride.IsRideEntryLocked());
		CHECK_FALSE(ride.IsRideExitLocked());
		CHECK_FALSE(ride.IsPathAllowed(a, TestRide::PATH_ENTER));

		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.GetRideState() == TestRide::RIDE_BOARDING);
		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.IsPathAllowed(a, TestRide::PATH_ENTER));
		CHECK_FALSE(ride.IsPathAllowed(a, TestRide::PATH_LEAVE));
		CHECK_FALSE(ride.IsPathAllowed(a, TestRide::PATH_LEAVE_QUEUE));

		ride.UnitEnteredPath(a, TestRide::PATH_QUEUE);
		CHECK(ride.GetVisitorsInQueCount() == 1);
		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.m_eStatus == TestRide::STATUS_QUEUE_FULL);
		ride.UnitExitedPath(a, TestRide::PATH_QUEUE);
		ride.UnitEnteredPath(a, TestRide::PATH_ENTER);
		CHECK(a.GetVisitorFlag(AVisitorInterface::VISITOR_NO_DRIVES));
		CHECK(ride.FindUserInList(a) == 0);
		CHECK(ride.FindUserInList(b) == -1);
		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.m_eStatus == TestRide::STATUS_NONE);
		CHECK(ride.GetRideState() == TestRide::RIDE_BOARDING); // one place is free
		ride.UnitEnteredPath(b, TestRide::PATH_ENTER);
		CHECK(ride.m_sLog.empty());
		a.SetExpectedPayment(10);
		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.GetRideState() == TestRide::RIDE_STARTING);
		CHECK_FALSE(ride.IsPathAllowed(a, TestRide::PATH_ENTER));
		ride.Imp_UpdateControl(1.0f);
		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.GetRideState() == TestRide::RIDE_RUNNING);
		ride.m_bIsComplete = true;
		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.GetRideState() == TestRide::RIDE_ENDING);
		CHECK_FALSE(ride.IsPathAllowed(a, TestRide::PATH_LEAVE));
		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.GetRideState() == TestRide::RIDE_LEAVING);
		CHECK(ride.m_sLog == "attach go update update detach ");
		CHECK(ride.IsPathAllowed(a, TestRide::PATH_LEAVE));

		ride.UnitExitedPath(a, TestRide::PATH_LEAVE);
		CHECK_FALSE(a.GetVisitorFlag(AVisitorInterface::VISITOR_NO_DRIVES));
		CHECK(a.m_uiCash == 990);
		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.GetRideState() == TestRide::RIDE_LEAVING);
		CHECK(ride.FindUserInList(b) == 0);
		ride.UnitExitedPath(b, TestRide::PATH_LEAVE);
		ride.m_bCanBeOpen = false;
		ride.Imp_UpdateControl(1.0f);
		CHECK(ride.GetRideState() == TestRide::RIDE_CLOSED);
		CHECK(ride.IsPathAllowed(a, TestRide::PATH_LEAVE_QUEUE));
		ride.m_bCanLeaveQueue = false;
		CHECK_FALSE(ride.IsPathAllowed(a, TestRide::PATH_LEAVE_QUEUE));
	}

	TEST_CASE_FIXTURE(Fixture, "one visitor waits for ten seconds")
	{
		RideGuest guest;
		ride.Imp_UpdateControl(1.0f);
		ride.Imp_UpdateControl(20.0f);
		CHECK(ride.GetRideState() == TestRide::RIDE_BOARDING); // empty
		ride.UnitEnteredPath(guest, TestRide::PATH_ENTER);
		ride.Imp_UpdateControl(9.5f);
		CHECK(ride.GetRideState() == TestRide::RIDE_BOARDING);
		ride.Imp_UpdateControl(0.5f);
		CHECK(ride.GetRideState() == TestRide::RIDE_STARTING);

		ride.ResetRide();
		CHECK(ride.GetVisitorsInRideCount() == 0);
		ride.SetStartRideWithoutVisitors(true);
		ride.Imp_UpdateControl(0.0f);
		ride.Imp_UpdateControl(0.0f);
		CHECK(ride.GetRideState() == TestRide::RIDE_STARTING);
	}

	TEST_CASE_FIXTURE(Fixture, "an accident")
	{
		RideGuest a;
		RideGuest rescued;
		RideGuest car;
		ride.UnitEnteredPath(a, TestRide::PATH_ENTER);
		ride.RescueUnit(&rescued);
		CHECK(ride.IsUnitRescued(&rescued));
		CHECK_FALSE(ride.IsUnitRescued(&a));
		CHECK(ride.GetTotalVisitorsInRideCount() == 2);
		ride.EjectVisitorsFromUnit(&car, 3.0f, true);
		CHECK(ride.m_sLog == "rescue detach ");
		CHECK(ride.GetTotalVisitorsInRideCount() == 0);
		CHECK(ride.GetVisitorsStrandedCount() == 2);
		for (const RideGuest* guest : {&a, &rescued}) // the car is at the origin
		{
			CHECK(guest->m_iReason == 4);
			CHECK(guest->m_vPlace.Magnitude() >= 2.49f);
			CHECK(guest->m_vPlace.Magnitude() <= 3.51f);
		}
	}

	TEST_CASE_FIXTURE(Fixture, "paths, the player's button and saving")
	{
		CHECK(ride.GetPathCodeForName(Pooled("que")) == TestRide::PATH_QUEUE);
		CHECK(ride.GetPathCodeForName(Pooled("EnterRide")) == TestRide::PATH_ENTER);
		CHECK(ride.GetPathCodeForName(Pooled("LeaveRide")) == TestRide::PATH_LEAVE);
		CHECK(ride.GetPathCodeForName(Pooled("LeaveRideFromQueue")) == TestRide::PATH_LEAVE_QUEUE);
		CHECK(ride.GetPathCodeForName(Pooled("Other")) == -1);

		AUnitComponent::InitialiseAllToshiStatics();
		ABaseAccessor* status = ride.GetAccessorTable()->FindAccessor(Pooled("Status"));
		REQUIRE(status != nullptr);
		CHECK(ride.GetAccessorTable()->FindAccessor(Pooled("PerUseFee")) != nullptr); // of the base class
		CHECK(status->CallAccessModify(&ride, PPropertyValue(1)));
		CHECK(building->IsForcedClosed());
		ride.Imp_UpdateControl(0.0f);
		CHECK(ride.m_eStatus == TestRide::STATUS_CLOSED);
		CHECK(status->CallAccessModify(&ride, PPropertyValue(1)));
		CHECK_FALSE(building->IsForcedClosed());

		TestRide other;
		other.Initialise(*building, type->GetProperties());
		const std::string text = jpog::test::CheckSaved(ride, other);
		CHECK(text.find("UnitsRescued") != std::string::npos);
		CHECK(other.GetRideState() == ride.GetRideState());
	}
}
