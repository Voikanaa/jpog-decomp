#include "game/AAnimatableObject.h"
#include "game/AUnitSelection.h"
#include "game/TestParkManagers.h"
#include "game/TestUnit.h"
#include "game/TestVisibleUnit.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <string>

using jpog::test::VisiblePark;
using Toshi::TGUIColour;
using Toshi::TVector3;

namespace
{

using Event = AUnitSelection::UnitSelectionEvent;

constexpr int FLAGS = AUnit::FLAG_SELECTABLE | AUnit::FLAG_HASHING | AUnit::FLAG_AESTHETICS;

struct SelectionPark : VisiblePark
{
	explicit SelectionPark(int flags = FLAGS)
	    : VisiblePark("Unit { TClass = TestVisibleUnit; } Flags { UnitFlags = " + std::to_string(flags) +
	                  "; }\nAnimations { Model = raptor; }\n"),
	      selection(managers.unitSelection)
	{
		jpog::test::WriteUnit(folder, "other.ini",
		                      "Unit { TClass = TestUnit; ScreenName = \"$Other\"; } Flags { UnitFlags = " +
		                          std::to_string(flags) + "; }\n");
	}

	jpog::test::ParkManagerAccess managers;
	AUnitSelection& selection;
};

// What the listeners were told last.
struct LastEvent
{
	static bool TSTDCALL Receive(LastEvent* last, AUnitSelection*, Event* event)
	{
		++last->iCount;
		const auto unit = event->GetUnit();
		last->pUnit = unit ? AUnit::GetUnitFromProxy(unit) : nullptr;
		last->uiColour = event->GetColour().GetARGB();
		last->iType = event->GetType();
		return true;
	}

	int iCount = 0;
	AUnit* pUnit = nullptr;
	unsigned int uiColour = 0;
	int iType = -1;
};

} // namespace

TEST_SUITE("AUnitSelection")
{
	TEST_CASE("tells which unit is selected")
	{
		SelectionPark park;
		AUnitSelection& selection = park.selection;
		LastEvent last;
		Toshi::TListener<LastEvent, AUnitSelection, Event> listener;
		listener.Connect(&selection.GetUnitSelectionEmitter(), &last, LastEvent::Receive, 0);

		TestVisibleUnit& unit = park.Create();
		CHECK(selection.GetSelectedUnit() == nullptr);
		selection.SetSelectedUnit(&unit);
		CHECK(selection.GetSelectedUnit() == &unit);
		CHECK(last.pUnit == &unit);
		CHECK(last.uiColour == 0xFFFFFFFF);
		CHECK(last.iType == 0);
		selection.SetSelectionColour(AUnitSelection::COLOUR_RED);
		CHECK(last.uiColour == 0xFFDD3B25);
		CHECK(AUnitSelection::GetSelectionColour(AUnitSelection::COLOUR_BLUE).GetARGB() == 0xFFA8E2FF);
		CHECK(last.iCount == 2);

		const auto marks = static_cast<AUnitSelection::UnitSelectionType>(2);
		selection.SetSelection(&unit, marks);
		CHECK(last.iType == 2);
		CHECK(last.iCount == 3);
		selection.SetSelection(&unit, marks); // nothing new
		CHECK(last.iCount == 3);
		selection.SetTarget(&unit, marks); // for others
		CHECK(last.iCount == 3);

		selection.OnUpdate(0.1f);
		CHECK(last.iCount == 3);
		park.manager->DestroyUnit(&unit);
		CHECK(selection.GetSelectedUnit() == nullptr);
		selection.OnUpdate(0.1f);
		CHECK(last.iCount == 4);
		CHECK(last.pUnit == nullptr);
	}

	TEST_CASE("goes to other units")
	{
		SelectionPark park;
		AUnitSelection& selection = park.selection;
		selection.SelectNextUnit(); // nothing without a unit
		CHECK(selection.GetSelectedUnit() == nullptr);

		TestVisibleUnit& a = park.Create(TVector3(10.0f, 0.0f, 20.0f));
		AUnit* other = park.manager->CreateUnit("other", TVector3(12.0f, 0.0f, 20.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(other != nullptr);
		TestVisibleUnit& b = park.Create(TVector3(14.0f, 0.0f, 20.0f));
		TestVisibleUnit& c = park.Create(TVector3(90.0f, 0.0f, 90.0f));

		selection.SetSelectedUnit(&a);
		selection.SelectNextUnit(); // the original never gets further
		CHECK(selection.GetSelectedUnit() == &a);
		selection.SelectNextUnitSameType();
		CHECK(selection.GetSelectedUnit() == &b);
		selection.SelectNextUnitSameType();
		CHECK(selection.GetSelectedUnit() == &c);
		selection.SelectNextUnitSameType();
		CHECK(selection.GetSelectedUnit() == &a);
		selection.SelectPrevUnitSameType();
		CHECK(selection.GetSelectedUnit() == &c);
		b.SetSelectable(false);
		CHECK(AUnitSelection::GetPrevUnitSameType(&c) == &a);

		CHECK(AUnitSelection::GetNextNearestUnit(&a) == other);
		CHECK(AUnitSelection::GetPrevNearestUnit(&a) == other);
		CHECK(AUnitSelection::GetNextNearestUnit(&c) == &c);
		b.SetSelectable(true);
		const AUnit* next = AUnitSelection::GetNextNearestUnit(&a);
		const AUnit* previous = AUnitSelection::GetPrevNearestUnit(&a);
		CHECK(next != previous);
		CHECK((next == &b || next == other));
		CHECK((previous == &b || previous == other));
	}

	TEST_CASE("shows the names of all units")
	{
		SelectionPark park;
		TestVisibleUnit& a = park.Create();
		park.Create(TVector3(30.0f, 0.0f, 20.0f)).SetSelectable(false);
		park.Create(TVector3(50.0f, 0.0f, 20.0f));
		park.selection.SetSelectedUnit(&a);
		park.selection.SetSelectionColour(AUnitSelection::COLOUR_YELLOW);
		jpog::test::g_aFloatingTexts.clear();
		park.selection.GenerateCallouts();
		CHECK(jpog::test::g_aFloatingTexts.empty());
		park.selection.EnableCallouts(true);
		park.selection.GenerateCallouts();
		REQUIRE(jpog::test::g_aFloatingTexts.size() == 2);
		CHECK(jpog::test::g_aFloatingTexts[0].argb == 0xFFEEFF90);
		CHECK(jpog::test::g_aFloatingTexts[1].argb == 0xFFFFFFFF);
		jpog::test::g_aFloatingTexts.clear();
	}

	TEST_CASE("knows where to look")
	{
		SelectionPark park(FLAGS | AUnit::FLAG_DINOSAUR);
		TVector3 position;
		AUnitSelection::GetExactUnitPosition(nullptr, position);
		CHECK(position == TVector3::VEC_ZERO);
		// The model has no such bone.
		TestVisibleUnit& unit = park.Create();
		AUnitSelection::GetExactUnitPosition(&unit, position);
		CHECK(position == TVector3(10.0f, 0.0f, 20.0f));

		jpog::test::SkeletonOptions options;
		options.boneNames[1] = "D_Spine1";
		park.folder.Write("Data/Models/spine.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(options)));
		jpog::test::WriteUnit(park.folder, "spine.ini",
		                      "Unit { TClass = TestVisibleUnit; } Flags { UnitFlags = 2048; }\n"
		                      "Animations { Model = spine; }\n");
		AUnit* spine = park.manager->CreateUnit("spine", TVector3(10.0f, 0.0f, 20.0f), TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(spine != nullptr);
		static_cast<TestVisibleUnit*>(spine)->GetAnimatableObject()->SetTranslateDirect(TVector3(10.0f, 0.0f, 20.0f));
		park.selection.SetStateUpdatedNeeded();
		AUnitSelection::GetExactUnitPosition(spine, position);
		CHECK(position == TVector3(11.0f, 0.0f, 20.0f)); // the bone is 1 to the side
	}
}
