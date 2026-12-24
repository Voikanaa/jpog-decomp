#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/SaveFixture.h"
#include "game/TestGameKernel.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TWStringPool.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <memory>
#include <random>
#include <vector>

using jpog::test::Pooled;
using Toshi::TManagedPtr;
using Toshi::TNodeList;
using Toshi::TVector3;

namespace
{

const TVector3 ORIGIN(0.0f, 0.0f, 0.0f);

// A manager with the units "raptor", a dinosaur, and "visitor".
struct Park
{
	Park() : folder("jpog_unit_manager"), manager(std::make_unique<AUnitManager>())
	{
		jpog::test::SetGameFolder(folder.Get());
		const std::string priority = AUnitTraits::GetTraitString(0x25);
		jpog::test::WriteUnit(folder, "raptor.ini",
		                      "Unit { TClass = TestUnit; } Flags { UnitFlags = 2048; UnitFlagsID = 7; } Traits { " +
		                          priority + " = 2.5; }\n");
		jpog::test::WriteUnit(folder, "visfvln1.ini", "Unit { TClass = TestUnit; } Flags { UnitFlags = 32768; }\n");
	}

	~Park() { manager->DestroyAllUnits(); }

	TestUnit& Create(const char* type, const TVector3& position)
	{
		AUnit* unit = manager->CreateUnit(type, position, TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(unit != nullptr);
		return static_cast<TestUnit&>(*unit);
	}

	TestGameKernel kernel;
	jpog::test::TemporaryFolder folder;
	std::unique_ptr<AUnitManager> manager;
};

std::vector<AUnit*> Units(const AProxUnit* units, unsigned int count)
{
	std::vector<AUnit*> result;
	for (unsigned int i = 0; i < count; ++i)
		result.push_back(units[i].m_pUnit);
	std::sort(result.begin(), result.end());
	return result;
}

bool TSTDCALL IsRaptor(AUnit* unit)
{
	return unit->IsDinosaur();
}

} // namespace

TEST_CASE("AUnitManager: creates, finds and destroys units")
{
	Park park;
	AUnitManager& manager = *park.manager;
	CHECK(AUnitManager::GetUnitManager() == &manager);
	CHECK(manager.GetNextFreeUnitUID() == 1);
	CHECK_FALSE(manager.BeenCreated(Pooled("raptor")));

	TestUnit& first = park.Create("raptor", TVector3(10.0f, 0.0f, 20.0f));
	TestUnit& second = park.Create("raptor", TVector3(100.0f, 0.0f, 20.0f));
	TestUnit& visitor = park.Create("vpsfvln1", ORIGIN); // a name from old saved games
	CHECK(manager.BeenCreated(Pooled("raptor")));
	CHECK(manager.BeenCreated(Pooled("visfvln1")));
	CHECK_FALSE(manager.BeenCreated(Pooled("vpsfvln1")));
	CHECK(manager.GetNumUnits("raptor") == 2);
	CHECK(first.GetUID() == 1);
	CHECK(visitor.GetUID() == 3);
	CHECK(first.GetUnitManager() == &manager);
	CHECK(first.GetSteer().GetPosition() == TVector3(10.0f, 0.0f, 20.0f));

	CHECK(first.IsDinosaur());
	CHECK(first.IsHashing());
	CHECK_FALSE(first.IsVisitor());
	CHECK(visitor.IsVisitor());
	CHECK(first.GetUnitFlagID() == 7);
	CHECK(first.GetTrait(0x25) == 2.5f);
	CHECK(first.GetTrait(0) == 0.0f);
	CHECK(first.IsSameSpecies(second));
	CHECK_FALSE(first.IsSameSpecies(visitor));

	CHECK(manager.UnitRetrieveByUID_TempPtr(2) == &second);
	CHECK(manager.UnitExistsByUID(3));
	CHECK_FALSE(manager.UnitExistsByUID(4));
	TManagedPtr<AUnitProxy> proxy;
	manager.GetPersistantUnitRef(first, proxy);
	CHECK(AUnit::GetUnitFromProxy(proxy) == &first);

	CHECK(manager.GetTypeLookupList(AUnitManager::LIST_DINOSAURS).Count() == 2);
	CHECK(manager.GetTypeLookupList(AUnitManager::LIST_VISITORS).Count() == 1);
	const AUnitFactoryUnitType* raptor = manager.GetUnitType("raptor");
	CHECK(manager.FindClosestUnitOfType(raptor, TVector3(80.0f, 0.0f, 0.0f)) == &second);
	TNodeList<AUnit>::Iterator iterator = manager.GetUnitList().Begin();
	CHECK(manager.FindUnitOfType(raptor, iterator) == &first);
	CHECK(manager.FindUnitOfType(raptor, iterator) == &second);
	CHECK(manager.FindUnitOfType(raptor, iterator) == nullptr);

	manager.DestroyUnit(&first);
	CHECK(first.IsDying());
	CHECK(proxy->GetUnit() == nullptr);
	CHECK(manager.GetNumUnits("raptor") == 1);
	CHECK(manager.GetTypeLookupList(AUnitManager::LIST_DINOSAURS).Count() == 1);
	CHECK(manager.GetUnitList().Count() == 3);
	manager.ForceRemoveDyingUnits();
	CHECK(manager.GetUnitList().Count() == 2);
	manager.DestroyAllUnits();
	CHECK(manager.GetUnitList().Count() == 0);
	CHECK(manager.BeenCreated(Pooled("raptor")));
}

TEST_CASE("AUnitManager: the unit hash finds the same units as a search of all")
{
	Park park;
	AUnitManager& manager = *park.manager;
	AUnitHash hash;
	hash.Create(manager, 1500.0f, 1500.0f, 12, 12); // squares of 125
	std::mt19937 random(1);
	std::uniform_real_distribution<float> place(-300.0f, 1500.0f); // also outside the park
	std::uniform_real_distribution<float> size(0.5f, 80.0f);
	for (int i = 0; i < 200; ++i)
	{
		TestUnit& unit = park.Create(i % 3 == 0 ? "raptor" : "visfvln1", TVector3(place(random), 0.0f, place(random)));
		unit.m_oSteerTraits.m_fRadius = size(random);
		manager.ForceHashUnitRelease(unit);
		hash.UnitHash(unit, false);
	}

	unsigned int found = 0;
	for (int i = 0; i < 100; ++i)
	{
		const TVector3 position(place(random), 0.0f, place(random));
		const float radius = 3.0f * size(random);
		const AUnitHash::Filter filter = i % 2 == 0 ? nullptr : &IsRaptor;
		unsigned int count = 0;
		const AProxUnit* units = hash.VicinityHashCompare(position, radius, count, false, 500, false, filter);
		const auto byHash = Units(units, count);
		units = hash.VicinityHashCompare(position, radius, count, false, 500, true, filter);
		const auto all = Units(units, count);
		CHECK(byHash == all);
		found += count;
	}
	CHECK(found > 100);

	for (AUnit* unit = manager.GetUnitList().Begin(); unit != manager.GetUnitList().End(); unit = unit->Next())
	{
		unsigned int count = 0;
		const AProxUnit* units = hash.UnitHashCompare(*unit, count, false, 500, nullptr);
		const auto near = Units(units, count);
		CHECK(std::find(near.begin(), near.end(), unit) == near.end()); // not itself
		const TVector3 position = unit->GetSteer().GetPosition();
		units =
		    hash.VicinityHashCompare(position, unit->GetSteer().GetCollisionRadius(), count, false, 500, true, nullptr);
		CHECK(Units(units, count).size() == near.size() + 1);
	}

	unsigned int count = 0;
	hash.VicinityHashCompare(TVector3(700.0f, 0.0f, 700.0f), 2000.0f, count, false, 5, false, nullptr);
	CHECK(count == 5);
	// The search in three dimensions also looks at the height.
	hash.VicinityHashCompare(TVector3(700.0f, 5000.0f, 700.0f), 1000.0f, count, true, 500, true, nullptr);
	CHECK(count == 0);
	hash.VicinityHashCompare(TVector3(700.0f, 5000.0f, 700.0f), 1000.0f, count, false, 500, true, nullptr);
	CHECK(count > 0);
	for (AUnit* unit = manager.GetUnitList().Begin(); unit != manager.GetUnitList().End(); unit = unit->Next())
		hash.UnitRelease(*unit);
}

TEST_CASE("AUnitManager: saves and loads references to units")
{
	Park park;
	AUnitManager& manager = *park.manager;
	TestUnit& first = park.Create("raptor", ORIGIN);
	TestUnit& second = park.Create("raptor", ORIGIN);
	const jpog::test::TemporaryFolder folder("jpog_unit_references");
	jpog::test::SaveText(folder,
	                     [&](ASaveData& data)
	                     {
		                     TManagedPtr<AUnitProxy> none;
		                     TManagedPtr<AUnitProxy> units[2] = {jpog::GetUnitProxy(second), none};
		                     manager.SerialiseUnitProxyArray(data, units, 2);
		                     Toshi::TArray<TManagedPtr<AUnitProxy>> array(1, 1);
		                     array.Push(jpog::GetUnitProxy(first));
		                     array.Push(jpog::GetUnitProxy(second));
		                     manager.SerialiseUnitProxyArray(data, array);
		                     TNodeList<AUnitProxyNode> list;
		                     auto* node = new AUnitProxyNode;
		                     node->m_pUnit = jpog::GetUnitProxy(first);
		                     list.InsertTail(node);
		                     manager.SerialiseUnitProxyList(data, list);
		                     manager.SerialiseUnitPtr(data, &second);
		                     manager.SerialiseUnitPtr(data, nullptr);
		                     manager.SerialiseUID(data);
	                     });
	jpog::test::LoadText(folder,
	                     [&](ASaveData& data)
	                     {
		                     TManagedPtr<AUnitProxy> units[2] = {nullptr, jpog::GetUnitProxy(first)};
		                     manager.DeserialiseUnitProxyArray(data, units, 2);
		                     CHECK(AUnit::GetUnitFromProxy(units[0]) == &second);
		                     CHECK_FALSE(units[1]);
		                     Toshi::TArray<TManagedPtr<AUnitProxy>> array(1, 1);
		                     array.Push(jpog::GetUnitProxy(second));
		                     manager.DeserialiseUnitProxyArray(data, array);
		                     REQUIRE(array.GetNumElements() == 2);
		                     CHECK(AUnit::GetUnitFromProxy(array[0]) == &first);
		                     CHECK(AUnit::GetUnitFromProxy(array[1]) == &second);
		                     TNodeList<AUnitProxyNode> list;
		                     list.InsertTail(new AUnitProxyNode);
		                     manager.DeserialiseUnitProxyList(data, list);
		                     REQUIRE(list.Count() == 1);
		                     CHECK(AUnit::GetUnitFromProxy(list.Begin()->m_pUnit) == &first);
		                     AUnit* pointer = nullptr;
		                     manager.DeserialiseUnitPtr(data, pointer);
		                     manager.PostDeserialiseLinkUnitPtr(pointer);
		                     CHECK(pointer == &second);
		                     manager.DeserialiseUnitPtr(data, pointer);
		                     manager.PostDeserialiseLinkUnitPtr(pointer);
		                     CHECK(pointer == nullptr);
		                     manager.DeserialiseUID(data);
		                     CHECK(manager.GetNextFreeUnitUID() == 3);
	                     });
}

TEST_CASE("AUnit: saves its state and steer")
{
	Park park;
	TestUnit& unit = park.Create("raptor", TVector3(4.0f, 0.0f, 5.0f));
	unit.SetFlag(AUnit::FLAG_SELECTABLE);
	CHECK(unit.IsSelectable());
	unit.SetSelectable(false);
	CHECK_FALSE(unit.IsSelectable());
	TestUnit& other = park.Create("raptor", ORIGIN);
	const std::string text = jpog::test::CheckSaved(unit, other);
	CHECK(text.find("AStationarySteer") != std::string::npos);
	CHECK(other.GetSteer().GetPosition() == TVector3(4.0f, 0.0f, 5.0f));
	CHECK_FALSE(other.IsSelectable());
	CHECK(&other.GetSteer().GetParentUnit() == &other);
}

TEST_CASE("AUnit: who gives way, and panic")
{
	Park park;
	TestUnit& first = park.Create("raptor", ORIGIN);
	TestUnit& second = park.Create("raptor", TVector3(5.0f, 0.0f, 0.0f));
	TestUnit& far = park.Create("raptor", TVector3(500.0f, 0.0f, 0.0f));
	CHECK(&AUnit::LowestCollisionPriority(first, second) == &first); // the lower id
	CHECK(&AUnit::LowestCollisionPriority(second, first) == &first);
	second.SetTrait(0x25, 2.0f);
	CHECK(&AUnit::LowestCollisionPriority(first, second) == &second);
	CHECK(&AUnit::LowestCollisionPriority(second, first) == &second);
	CHECK(first.GetTraitIndex(Toshi::TCString("no such trait")) == -1);

	AUnit::MakePanicRegion(&first, 20.0f);
	CHECK(second.m_pPanicCause == &first);
	CHECK(far.m_pPanicCause == nullptr);

	jpog::test::g_fVisibility = 0.25f;
	CHECK(first.IsLineToUnitObstructed(second));
	CHECK(first.GetLineToUnitVisiblityRating(second) == 0.25f);
	jpog::test::g_fVisibility = 1.0f;
	CHECK_FALSE(first.IsLineToUnitObstructed(second));
	CHECK_FALSE(first.IsUnitInBuilding());

	PPropertyValue text;
	second.m_uiIdentifier = 2;
	second.GetUnitCountIdentifierString(text);
	CHECK(text == PPropertyValue(Toshi::TSystem::GetWStringPool()->Get(Toshi::TWString("2/3"))));
}
