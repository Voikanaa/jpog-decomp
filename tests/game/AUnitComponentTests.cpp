// The parts of units, and what those of the same type share.

#include "game/ACommonBuildingData.h"
#include "game/ASecurityManager.h"
#include "game/AUnitComponent.h"
#include "game/AUnitFactory.h"
#include "game/AUnitTypeList.h"
#include "game/AVisData.h"
#include "game/AVisitorTypeInfo.h"
#include "game/TestGameKernel.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "support/OriginalModule.h"
#include "toshi/kernel/math/TVector2.h"

#include <doctest/doctest.h>
#include <memory>
#include <vector>

using jpog::test::Pooled;

// Stands in for the camera, which isn't reimplemented yet.
class ASecurityCameraComponent
{
public:
	bool m_bSees = false;
	int m_iAlerts = 0;
	AUnitProxy* m_pUnit = nullptr;
};

bool jpog::AlertCameraOfBreakout(ASecurityCameraComponent& camera, const Toshi::TVector2&,
                                 const Toshi::TManagedPtr<AUnitProxy>& unit)
{
	++camera.m_iAlerts;
	camera.m_pUnit = unit.Get();
	return camera.m_bSees;
}

namespace
{

class TestComponent : public AUnitComponent
{
public:
	using AUnitComponent::AUnitComponent;
	using AUnitComponent::GetUnitStaticData;

	int GetPopulation() const override { return m_iPopulation; }
	int GetCapacity() const override { return m_iCapacity; }

	int m_iPopulation = 0;
	int m_iCapacity = 0;
	float m_fTime = 0.0f;

protected:
	const Toshi::TClass* GetStaticDataClass() override { return &ACommonBuildingData::m_sClass; }
	void Imp_UpdateControl(float time) override { m_fTime += time; }
};

constexpr char KIOSK[] = R"(Building {
	MaxCapacity = 8;
	CrowdingEffect = 0.25;
	CowerCapacity = 3;
	StaffAnimNum = 2;
	StaffAnimPlayNormal = 0;
	StaffAnimPlayCower = 1;
	DelayedThroughput = 1;
}
Traits { Health = 1000; }
Visitors {
	Capacity = 10;
	MaxCapacity = 20;
	StepCapacity = 5;
	MinVisitorFee = 1;
	MaxVisitorFee = 50;
	InitialVisitorFee = 11;
	VisitorFeeStep = 2;
	ExpectedVisitorFee = 49;
	Quality = 0.5;
	RangeQuality = 0.25;
	BaseDuration = 3.0;
	RangeDuration = 1.5;
	DegTimeRate = 0.125;
	DegVisRate = 0.75;
}
)";

} // namespace

TEST_CASE("AUnitComponent: shares data with the others of its type")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_unit_components");
	jpog::test::SetGameFolder(folder.Get());
	jpog::test::WriteUnit(folder, "kiosk.ini", KIOSK);
	AUnitFactory factory;
	AUnitFactoryUnitType* type = factory.GetUnitType(Pooled("kiosk"));
	REQUIRE(type != nullptr);
	const auto map = std::make_unique<AUIDMap>();
	{
		TestUnit unit(*map, 1);
		TestUnit other(*map, 2);
		unit.SetTypeInfo(type);
		other.SetTypeInfo(type);

		TestComponent first;
		TestComponent second(false);
		first.Initialise(unit, type->GetProperties());
		second.Initialise(other, type->GetProperties());
		CHECK(first.GetOwner() == &unit);
		CHECK(static_cast<const TestComponent&>(second).GetOwner() == &other);
		CHECK(type->GetNumUnitStaticData() == 1);
		CHECK(first.GetUnitStaticData() == type->GetUnitStaticData(0));
		CHECK(static_cast<const TestComponent&>(second).GetUnitStaticData() == type->GetUnitStaticData(0));

		const auto& data = *static_cast<ACommonBuildingData*>(first.GetUnitStaticData());
		CHECK(data.GetCapacity() == 8);
		CHECK(data.GetMaxHealth() == 1000);
		CHECK(data.GetCrowdingEffect() == 0.25f);
		CHECK(data.GetCowerCapacity() == 3);
		CHECK(data.GetStaffAnimNum() == 2);
		CHECK(data.GetStaffAnimPlayNormal() == 0);
		CHECK(data.GetStaffAnimPlayCower() == 1);
		CHECK(data.IsDelayedThroughput());

		first.UpdateControl(0.5f);
		second.UpdateControl(0.5f);
		CHECK(first.m_fTime == 0.5f);
		CHECK(second.m_fTime == 0.0f);
		second.SetDoUpdate(true);
		second.UpdateControl(0.25f);
		CHECK(second.m_fTime == 0.25f);

		CHECK(first.GetPopulationRatio() == 0.0f);
		CHECK_FALSE(first.IsFull());
		first.m_iCapacity = 8;
		first.m_iPopulation = 6;
		CHECK(first.GetPopulationRatio() == 0.75f);
		CHECK_FALSE(first.IsFull());
		first.m_iPopulation = 8;
		CHECK(first.IsFull());
	}
}

TEST_CASE("AUnitComponent: does nothing by default")
{
	const TestGameKernel kernel;
	const auto map = std::make_unique<AUIDMap>();
	TestUnit unit(*map, 1);
	AUnitComponent component;
	component.Initialise(unit, nullptr);
	CHECK(component.GetOwner() == &unit);
	CHECK(component.GetPathCodeForName(Pooled("Queue")) == 0);
	CHECK(component.IsPathAllowed(unit, 1));
	CHECK(component.IsPathEntryUnlocked(unit, 1));
	CHECK(component.IsPathExitUnlocked(unit, 1));
	CHECK(component.GetPathExitDelay(unit, 1) == 0.0f);
	CHECK(component.GetUserAestheticState(unit, 1) == AUnitComponent::AESTHETIC_NORMAL);
	CHECK(component.GetAccessorTable() == nullptr);
	CHECK_FALSE(component.HasPostCreatedGameState());

	CHECK_FALSE(ACommonBuildingData().IsDelayedThroughput());
	AUnitComponent::InitialiseAllToshiStatics();
	CHECK(AUnitComponent::m_sClass.IsStaticInitialised());
}

TEST_CASE("AVisData: reads what an attraction costs")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_attraction_data");
	jpog::test::SetGameFolder(folder.Get());
	jpog::test::WriteUnit(folder, "kiosk.ini", KIOSK);
	AUnitFactory factory;
	AUnitFactoryUnitType* type = factory.GetUnitType(Pooled("kiosk"));
	REQUIRE(type != nullptr);
	AVisData data;
	data.Initialise(type->GetSubSection("Visitors"));
	CHECK(data.GetMinVisitorCapacity() == 10);
	CHECK(data.GetMaxVisitorCapacity() == 20);
	CHECK(data.GetInitialVisitorCapacity() == 10);
	CHECK(data.GetVisitorCapacityStep() == 5);
	CHECK(data.GetMinVisitorFee() == 1);
	CHECK(data.GetMaxVisitorFee() == 50);
	CHECK(data.GetInitialVisitorFee() == 11);
	CHECK(data.GetVisitorFeeStep() == 2);
	CHECK(data.GetExpectedVisitorFee() == 49);
	CHECK(data.GetBaseQuality() == 0.5f);
	CHECK(data.GetRangeQuality() == 0.25f);
	CHECK(data.GetBaseDuration() == 3.0f);
	CHECK(data.GetRangeDuration() == 1.5f);
	CHECK(data.GetDegTimeRate() == 0.125f);
	CHECK(data.GetDegVisitorRate() == 0.75f);

	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	CHECK(data.GetAttractionName(0) == locale->Get(0x1C2B));
	TestUnit unit;
	unit.SetTypeInfo(type);
	data.InitialiseNames(unit);
	CHECK(data.GetAttractionName(0) == locale->Get("Unit_kiosk_uname_0"));
	CHECK(data.GetAttractionName(3) == locale->Get("Unit_kiosk_uname_3"));
}

TEST_CASE("AVisitorTypeInfo: reads a type")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_visitor_types");
	jpog::test::SetGameFolder(folder.Get());
	jpog::test::WriteUnit(folder, "types.ini", "Vip { IsMale = 1; IsVip = 1; } Woman { IsMale = 0; IsSpecial = 1; }\n");
	AUnitFactory factory;
	AUnitFactoryUnitType* types = factory.GetUnitType(Pooled("types"));
	REQUIRE(types != nullptr);
	AVisitorTypeInfo info;
	CHECK(info.Load(Pooled("vismvip"), AVisitorTypeInfo::EXPERIENCE_NEUTRAL, types->GetSubSection("Vip")));
	CHECK(info.GetTypeName() == Pooled("vismvip"));
	CHECK(info.GetExperienceType() == AVisitorTypeInfo::EXPERIENCE_NEUTRAL);
	CHECK(info.IsMale());
	CHECK(info.IsVip());
	CHECK_FALSE(info.IsSpecial());
	CHECK(info.Load(Pooled("visfvln1"), AVisitorTypeInfo::EXPERIENCE_VIOLENT, types->GetSubSection("Woman")));
	CHECK(info.GetFlags() == 4);
	CHECK_FALSE(info.IsMale());
	CHECK(info.IsSpecial());
}

TEST_CASE("AUnitTypeList: has each class once")
{
	const TestGameKernel kernel;
	AUnitTypeList list;
	list.AddUnitType(ACommonBuildingData::m_sClass);
	TestUnit unit;
	list.AddUnitType(unit);
	const auto found = list.Find(TestUnit::m_sClass);
	CHECK(found->m_pObject == &TestUnit::m_sClass);
	CHECK(found->Prev() == list.Find(ACommonBuildingData::m_sClass));
	list.AddUnitType(unit);
	CHECK(found->Next() == found->List()->End());
	CHECK(found->List()->Count() == 2);
	CHECK(list.Find(AVisData::m_sClass) == found->List()->End());

	AVisitorMemory memory;
	memory.SeenDinosaur(unit);
}

TEST_CASE("ASecurityManager: the first camera that sees it reports a breakout")
{
	const TestGameKernel kernel;
	ASecurityManager manager;
	CHECK(manager.Create());
	ASecurityCameraComponent blind;
	ASecurityCameraComponent seeing;
	ASecurityCameraComponent last;
	seeing.m_bSees = true;
	manager.AddCamera(&blind);
	manager.AddCamera(&seeing);
	manager.AddCamera(&last);
	const auto map = std::make_unique<AUIDMap>();
	const TestUnit unit(*map, 7);
	manager.AlertBreakout(Toshi::TVector2(1.0f, 2.0f), jpog::GetUnitProxy(unit));
	CHECK(blind.m_iAlerts == 1);
	CHECK(seeing.m_iAlerts == 1);
	CHECK(last.m_iAlerts == 0);
	CHECK(seeing.m_pUnit == jpog::GetUnitProxy(unit).Get());

	manager.RemoveCamera(&seeing);
	manager.RemoveCamera(&seeing); // no longer there
	manager.AlertBreakout(Toshi::TVector2(1.0f, 2.0f), jpog::GetUnitProxy(unit));
	CHECK(seeing.m_iAlerts == 1);
	CHECK(last.m_iAlerts == 1);
	CHECK(manager.GetSecurityCameraCount() == 0);
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_CASE("ACommonBuildingData: the game's buildings")
{
	const std::filesystem::path game = jpog::test::OriginalModuleDirectory();
	if (!std::filesystem::exists(game / "Data/Units"))
	{
		MESSAGE("skipped: no original game");
		return;
	}
	const TestGameKernel kernel;
	jpog::test::SetGameFolder(game);
	AUnitFactory factory;
	AUnitFactoryUnitType* kiosk = factory.GetUnitType(Pooled("kiosk"));
	AUnitFactoryUnitType* safari = factory.GetUnitType(Pooled("safari"));
	REQUIRE(kiosk != nullptr);
	REQUIRE(safari != nullptr);
	ACommonBuildingData data;
	data.Initialise(kiosk->GetProperties());
	CHECK(data.GetCapacity() == 8);
	CHECK(data.GetCowerCapacity() == 3);
	CHECK(data.GetStaffAnimNum() == 2);
	CHECK(data.GetMaxHealth() == 1000);
	ACommonBuildingData safariData;
	safariData.Initialise(safari->GetProperties());
	CHECK(safariData.GetCapacity() == 12);
	CHECK(safariData.GetCowerCapacity() == 0);
	CHECK(safariData.GetStaffAnimNum() == -1);
	CHECK(safariData.GetMaxHealth() == 2000);
	CHECK(safariData.IsDelayedThroughput());
}

#endif
