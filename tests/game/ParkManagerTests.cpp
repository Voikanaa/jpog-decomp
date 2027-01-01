// AParkManager as a task, with the real managers. A program of its own, as the other tests replace the park.

#include "game/AAccessor.h"
#include "game/ACleanerControllerList.h"
#include "game/ADinoVetControllerList.h"
#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParticleSystem.h"
#include "game/ARangerControllerList.h"
#include "game/AResearchManager.h"
#include "game/ATreeManager.h"
#include "game/AUnitManager.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/TestGameKernel.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <new>
#include <string>

namespace
{

// Without the HUD, which OnCreate makes.
class ParkWithoutHud : public AParkManager
{
public:
	static Toshi::TClass m_sClass;

	Toshi::TClass& GetClass() const override { return m_sClass; }

protected:
	void OnDestroy() override { GetWallManager()->Destroy(); }

private:
	static Toshi::TObject* TSTDCALL CreateObject() { return new ParkWithoutHud; }
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory) { return new (memory) ParkWithoutHud; }
	static void TSTDCALL DoNothing() {}
};
Toshi::TClass ParkWithoutHud::m_sClass("ParkWithoutHud", &AParkManager::m_sClass, CreateObject, CreateObjectInPlace,
                                       DoNothing, DoNothing, 0x10000);

struct Park
{
	Park()
	    : folder("jpog_park_manager"), scheduler(*kernel->GetScheduler()), units(Create<AUnitManager>()),
	      particles(Create<AParticleSystem>()), manager(CreatePark())
	{
	}
	~Park()
	{
		for (Toshi::TTask* task : {static_cast<Toshi::TTask*>(&manager), static_cast<Toshi::TTask*>(&particles),
		                           static_cast<Toshi::TTask*>(&units)})
		{
			scheduler.DestroyTask(*task);
			scheduler.Update();
		}
		CHECK_FALSE(AParkManager::DoesParkManagerExist());
	}

	template <class Task> Task& Create() { return *static_cast<Task*>(scheduler.CreateTask(Task::m_sClass, nullptr)); }

	// The fences need their types.
	AParkManager& CreatePark()
	{
		jpog::test::SetGameFolder(folder.Get());
		for (const Toshi::TCString& name : AWallManager::sm_aszWallNames)
			jpog::test::WriteUnit(folder, (std::string(name.GetString(0)) + ".ini").c_str(),
			                      "Unit { TClass = TestUnit; }\nUnitSpecific { UnitsAllowed = 20; }\n");
		return Create<ParkWithoutHud>();
	}

	TestGameKernel kernel;
	jpog::test::TemporaryFolder folder;
	Toshi::TScheduler& scheduler;
	AMissionController missions;
	AUnitManager& units;
	AParticleSystem& particles;
	AParkManager& manager;
};

} // namespace

TEST_SUITE("AParkManager")
{
	TEST_CASE("creates its managers and deletes them")
	{
		Park park;
		AParkManager& manager = park.manager;
		CHECK(AParkManager::GetParkManager() == &manager);
		CHECK(manager.GetParkState() == AParkManager::PARK_CLOSED);
		CHECK(manager.IsNewGame());
		CHECK_FALSE(manager.IsPaused());
		CHECK(manager.GetBuildingFlattenHeight() == 1.8f);
		CHECK(AParkManager::GetWeatherManager() != nullptr);
		CHECK(AParkManager::GetTreeManager()->IsExactly(ATreeManager::m_sClass));
		CHECK(manager.GetCleanerControllerList()->IsExactly(ACleanerControllerList::m_sClass));
		CHECK(manager.GetRangerControllerList()->IsExactly(ARangerControllerList::m_sClass));
		CHECK(manager.GetStaffControllerList(2)->IsExactly(ADinoVetControllerList::m_sClass));
	}

	TEST_CASE("can be paused more than once")
	{
		Park park;
		AParkManager& manager = park.manager;
		const auto isActive = [&]
		{
			const bool isResearching = AParkManager::GetResearchManager()->IsActive();
			CHECK(park.units.IsActive() == isResearching);
			CHECK(park.particles.IsActive() == isResearching);
			CHECK(AParkManager::GetParkEventSystem()->IsActive() == isResearching);
			CHECK(AParkManager::GetWeatherManager()->IsActive() == isResearching);
			CHECK(park.missions.IsPaused() != isResearching);
			return isResearching;
		};
		const bool isTreeActive = AParkManager::GetTreeManager()->IsActive();
		manager.Pause(true);
		manager.Pause(true);
		CHECK_FALSE(isActive());
		manager.Pause(false);
		CHECK(manager.IsPaused());
		CHECK_FALSE(isActive());
		manager.Pause(false);
		CHECK_FALSE(manager.IsPaused());
		CHECK(isActive());
		manager.Pause(false); // once too often
		manager.Pause(true);
		CHECK(manager.IsPaused());
		CHECK_FALSE(isActive());
		CHECK(AParkManager::GetTreeManager()->IsActive() == isTreeActive);
		manager.Pause(false);
	}

	TEST_CASE("gives dialogs the values of the park")
	{
		Park park;
		AParkManager::GetParkInfo()->Create();
		AAccessorCollection values;
		park.manager.FillAccessorCollection(values);
		PPropertyValue value;
		CHECK(values.AccessGet(Toshi::TSystem::GetCStringPool()->Get("VisitorNeutralPopulation"), value));
	}
}
