// The states that lay roads, plant trees and remove things.

#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/ADemolishState.h"
#include "game/AFloraPlacementState.h"
#include "game/APathLayingState.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ASafariLayingState.h"
#include "game/ASafariNetwork.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASafariPoint.h"
#include "game/AUnitMaintenanceState.h"
#include "game/AUnitSelection.h"
#include "game/AWallLayingState.h"
#include "game/AWallManager.h"
#include "game/AWallUnitNode.h"
#include "game/GuiSystem.h"
#include "game/PlacementPark.h"
#include "game/PopupGui.h"
#include "game/RoadStatePark.h"
#include "simjpterrain/ASimJPTerrain.h"

using jpog::test::g_aTreeChanges;
using jpog::test::PlacementPark;
using jpog::test::RoadStatePark;
using Toshi::TVector3;

#if JPOG_TEST_TERRAIN
namespace
{

using Commands = AGUICommands;

AGUICommands::eSimJPCommandEnum GetButton(ARootState& state, int button)
{
	return jpog::HudView{state.GetHUDState()}.GetCommand(button);
}

std::string GetTreeChanges()
{
	std::string text;
	for (const auto& change : g_aTreeChanges)
		text += change.change + " " + std::to_string(change.x) + " " + std::to_string(change.z) + "; ";
	g_aTreeChanges.clear();
	return text;
}

// A park whose fences and buildings can be removed, with the question whether to do that.
struct DemolitionPark : PlacementPark
{
	explicit DemolitionPark(const char* folderName) : PlacementPark(folderName)
	{
		Write("hut", 2, 2, 300, ""); // its health is 100, as nothing else is said
		Write("gate", 0, 0, 150, "");
	}
	bool Press(ARootState& state, AGUICommands::eSimJPCommandEnum command,
	           Toshi::TInputInterface::EventType type = Toshi::TInputInterface::EVENT_BUTTON_DOWN)
	{
		const int key = 0x1000 + command;
		AInputMap& map = m_oStates.m_oKeys.m_oMap;
		if (!map.IsInput(key, command))
			Map(command, key);
		const Toshi::TInputInterface::InputEvent event(&m_oDevice, key, type);
		return state.ProcessInput(&event, &map);
	}
	bool IsAsking() { return m_oStates->GetCurrentGameState().IsA(AMessagePopupState::m_sClass); }
	int GetMoney() const { return park.player.GetPlayerMoney(); }
};

// Knows what the player would pay, and which models show that something can't be built.
struct FencePark : DemolitionPark
{
	explicit FencePark(const char* folderName) : DemolitionPark(folderName)
	{
		const auto model = jpog::test::MakeModel(jpog::test::MakeSkeleton());
		folder.Write("Data/Models/curpost.tmd", model);
		folder.Write("Data/Models/cursec90.tmd", model);
		jpog::test::WriteUnit(folder, "walker.ini",
		                      "Unit { TClass = TestUnit; }\nTraits { Radius = 2.0; }\nFlags { UnitFlags = 32; }\n");
		listener.Connect(&park.player.GetMoneyPreviewEmitter(), this, OnPreview, 0);
	}
	~FencePark() { listener.Disconnect(); }

	static bool TSTDCALL OnPreview(FencePark* park, APlayerInfo*, APlayerInfo::MoneyPreviewEvent* event)
	{
		park->preview = event->GetPreviewValue();
		return false;
	}
	int CountInvalid()
	{
		int count = 0;
		const Toshi::TResource* first = jpog::test::g_apSceneLights[4]->Child();
		for (const Toshi::TResource* child = first; child && (count == 0 || child != first); child = child->Next())
			++count;
		return count;
	}

	int preview = -1;
	Toshi::TListener<FencePark, APlayerInfo, APlayerInfo::MoneyPreviewEvent> listener;
};

// A garage at (48, 24), from where the cars drive towards larger z.
struct SafariStatePark : PlacementPark
{
	explicit SafariStatePark(const char* folderName, int maxLength = 500) : PlacementPark(folderName)
	{
		folder.Write("Data/Models/arrow.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		const std::string constants = "FloatConstants { JeepMaxAltitude = 8.5; JeepMinAltitude = 1.2; }\n"
		                              "IntConstants { MaxSafariPathLength = " +
		                              std::to_string(maxLength) + "; }\n";
		folder.Write("Data/Constant.ini", jpog::test::Bytes(constants.begin(), constants.end()));
		AConstants::Initialise();
		network = AParkManager::GetSafariNetworkManager()->CreateNetwork();
		Toshi::TVector2 garage(48.0f, 24.0f);
		unsigned int direction = 0;
		state = &Start(new ASafariLayingState(network, garage, garage, direction));
	}
	~SafariStatePark()
	{
		while (&m_oStates->GetCurrentGameState() != m_pState)
			m_oStates->GetCurrentGameState().RemoveSelf();
		AParkManager::GetSafariNetworkManager()->RemoveNetwork(network);
	}
	bool Place(float x, float z)
	{
		const int count = network->GetWaypointCount();
		Point(*state, x, z);
		Do(*state, Commands::COMMAND_PLACE);
		return network->GetWaypointCount() > count;
	}

	ASafariNetwork* network;
	ASafariLayingState* state;
};

} // namespace

TEST_SUITE("ASafariLayingState")
{
	TEST_CASE("a round trip")
	{
		SafariStatePark park("jpog_safari_state");
		CHECK(park.Place(80.0f, 64.0f));
		CHECK(park.Place(48.0f, 96.0f));
		CHECK(park.Place(24.0f, 64.0f));
		CHECK(park.IsCurrent(*park.state));
		CHECK(park.Place(56.0f, 30.0f)); // close to the garage is at the garage
		CHECK(park.IsCurrent(*park.m_pState));
		REQUIRE(park.network->GetWaypointCount() > 15);
		const Toshi::TVector2 garage(48.0f, 24.0f);
		CHECK(park.network->GetSafariPoint(0)->GetPosition().IsEqual(garage));
		CHECK(park.network->GetSafariPoint(park.network->GetWaypointCount() - 1)->GetPosition().IsEqual(garage));
		CHECK(park.network->GetLastKnownDir() == 4);
		CHECK(park.park.player.GetPlayerMoney() == 1000); // only gates would cost anything
		CHECK(park.terrain->Get().IsSafariPoint(80, 64));
	}

	TEST_CASE("undoing and leaving")
	{
		SafariStatePark park("jpog_safari_undo");
		CHECK(park.Place(48.0f, 56.0f));
		const int count = park.network->GetWaypointCount();
		CHECK(count == 5);
		CHECK(park.Place(72.0f, 80.0f));
		CHECK(park.Do(*park.state, Commands::COMMAND_DELETE));
		CHECK(park.network->GetWaypointCount() == count);
		CHECK(park.Do(*park.state, Commands::COMMAND_DELETE));
		CHECK(park.network->GetWaypointCount() == 0);
		CHECK(park.Do(*park.state, Commands::COMMAND_DELETE)); // nothing is left

		CHECK(park.Place(48.0f, 56.0f)); // from the exit again
		CHECK(park.network->GetWaypointCount() == count);
		CHECK(park.Do(*park.state, Commands::COMMAND_BACK));
		CHECK(park.IsCurrent(*park.m_pState));
		CHECK(park.network->GetWaypointCount() == 0); // it doesn't lead to the entry
		CHECK_FALSE(park.terrain->Get().IsSafariPoint(48, 56));
	}

	TEST_CASE("where it can't go")
	{
		SafariStatePark park("jpog_safari_blocked", 60);
		CHECK_FALSE(park.Place(48.0f, 0.0f));  // behind the garage
		CHECK_FALSE(park.Place(48.0f, 24.0f)); // no way at all
		CHECK_FALSE(park.Place(48.0f, 88.0f)); // 64 long
		CHECK(park.Place(48.0f, 64.0f));       // 40 long
		CHECK_FALSE(park.Place(48.0f, 88.0f)); // 24 more
		CHECK(park.Place(48.0f, 72.0f));
	}

	TEST_CASE("shows the way")
	{
		SafariStatePark park("jpog_safari_shown");
		auto& selection = park.park.selection;
		const auto getNewPlaces = [&](float x, float z)
		{
			const std::size_t before = jpog::test::TerrainSelectionAccess::GetFootPrints(selection).size();
			park.Point(*park.state, x, z);
			const auto places = jpog::test::TerrainSelectionAccess::GetFootPrints(selection);
			return places.size() - before;
		};
		CHECK(getNewPlaces(48.0f, 56.0f) == 4); // all but the start
		CHECK(getNewPlaces(48.0f, 24.0f) == 1); // the start
		CHECK(getNewPlaces(48.0f, 0.0f) == 2);  // a straight line without its ends
	}
}

TEST_SUITE("AWallLayingState")
{
	TEST_CASE("fences from place to place")
	{
		FencePark park("jpog_wall_state");
		auto& state = park.Start(new AWallLayingState(AWallManager::WALLSIZE_SMALL));
		CHECK(GetButton(state, 1) == Commands::COMMAND_NONE); // there is no fence to delete
		park.Point(state, 30.0f, 30.0f);
		CHECK(park.preview == 0);
		CHECK(park.CountInvalid() == 0);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.walls->GetWallCount() == 0); // only the start
		park.Point(state, 78.0f, 30.0f);
		CHECK(park.preview == 600); // two parts of three sections
		CHECK(park.CountInvalid() == 0);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.walls->GetWallCount() == 6);
		CHECK(park.GetMoney() == 400);
		CHECK(GetButton(state, 1) == Commands::COMMAND_DELETE);

		// The end is the start of the next one, which costs too much.
		park.Point(state, 78.0f, 78.0f);
		CHECK(park.preview == 600);
		park.Point(state, 78.0f,
		           79.0f); // in the same cell: after the check, the models have the light of what can't be
		CHECK(park.CountInvalid() == 13); // built: a post at the end, and six with their sections
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.walls->GetWallCount() == 6);
		park.park.player.SetInitialMoney(600);
		park.Point(state, 78.0f, 54.0f);
		CHECK(park.preview == 300);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.walls->GetWallCount() == 9);
		CHECK(park.GetMoney() == 300);

		CHECK(park.Do(state, Commands::COMMAND_PLACE_NEW));
		park.Point(state, 30.0f, 78.0f);
		CHECK(park.preview == 0);
		CHECK(park.Do(state, Commands::COMMAND_MENU));
		CHECK(park.IsCurrent(*park.m_pState));
	}

	TEST_CASE("what is in the way")
	{
		FencePark park("jpog_wall_blocked");
		REQUIRE(park.Build(28.0f, 28.0f, 52.0f, 28.0f, AWallManager::WALLSIZE_MEDIUM));
		auto& state = park.Start(new AWallLayingState(AWallManager::WALLSIZE_SMALL));
		CHECK(GetButton(state, 1) == Commands::COMMAND_DELETE);
		park.Point(state, 52.0f, 28.0f); // a fence of another size
		CHECK(park.CountInvalid() == 1);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		park.Point(state, 28.0f, 76.0f);
		CHECK(park.preview == 0);
		park.terrain->Get().SetUIFlags(28, 76, ASimJPTerrain::s_uiRoad);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		park.Point(state, 76.0f, 76.0f);
		CHECK(park.preview == 0);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.preview == 0);

		// A unit between the start and the end.
		AUnit* walker = park.manager->CreateUnit("walker", TVector3(40.0f, 0.0f, 76.0f), TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(walker != nullptr);
		park.terrain->Get().SetUIFlags(28, 76, 0);
		park.Point(state, 28.0f, 76.0f);
		CHECK(park.preview == 600);
		const int count = park.walls->GetWallCount();
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.walls->GetWallCount() == count);
		// Then it goes away. The state notices it after a while.
		walker->GetSteer().SetPosition(TVector3(40.0f, 0.0f, 90.0f));
		state.OnUpdate(1.0f);
		CHECK(park.CountInvalid() == 0);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.walls->GetWallCount() == count + 6);
	}

	TEST_CASE("from a post")
	{
		FencePark park("jpog_wall_from_post");
		REQUIRE(park.Build(28.0f, 28.0f, 52.0f, 28.0f, AWallManager::WALLSIZE_LARGE));
		park.park.player.SetInitialMoney(5000);
		auto& state = park.Start(new AWallLayingState(AWallManager::WALLSIZE_SMALL, &park.PostAt(52, 28)));
		park.Point(state, 52.0f, 52.0f);
		CHECK(park.preview == 1500); // of the same size as the post
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.WallAt(52, 32).GetType() == WALLTYPE_LARGE_SECTION);
	}
}

TEST_SUITE("APathLayingState")
{
	TEST_CASE("roads from place to place")
	{
		RoadStatePark park("jpog_path_state");
		auto& state = park.Start(new APathLayingState);
		CHECK(GetButton(state, 1) == Commands::COMMAND_NONE); // there is no road to delete
		park.Point(state, 5.0f, 3.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.network->GetRoadCount() == 0); // only the start
		park.Point(state, 36.0f, 4.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.network->GetRoadCount() == 5);
		CHECK(park.At(36, 4) != nullptr);
		CHECK(GetButton(state, 1) == Commands::COMMAND_DELETE);
		// CreateRoadPoint takes the price of each cell, too.
		const int money = park.GetMoney();
		CHECK(money <= 9500);

		// The end is the start of the next one. The cell that has a road is free.
		park.Point(state, 36.0f, 20.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.network->GetRoadCount() == 7);
		CHECK(park.At(36, 12)->IsConnected(park.At(36, 4)));
		CHECK((10000 - park.GetMoney()) * 5 == (10000 - money) * 7);

		CHECK(park.Do(state, Commands::COMMAND_PLACE_NEW));
		park.Point(state, 4.0f, 28.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.network->GetRoadCount() == 7);
		park.Point(state, 4.0f, 28.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE)); // the start alone
		CHECK(park.network->GetRoadCount() == 8);
		CHECK(park.At(4, 28)->GetNumSegments() == 0);
		park.Point(state, 4.0f, 28.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE)); // there is one already
		CHECK(park.network->GetRoadCount() == 8);
	}

	TEST_CASE("a single point after pointing elsewhere")
	{
		RoadStatePark park("jpog_path_single");
		auto& state = park.Start(new APathLayingState);
		park.Point(state, 60.0f, 60.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		park.Point(state, 84.0f, 60.0f); // outside the park
		park.Point(state, 36.0f, 60.0f);
		park.Point(state, 60.0f, 60.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.network->GetRoadCount() == 0); // the original's bug
	}

	TEST_CASE("where no road can start or be paid")
	{
		RoadStatePark park("jpog_path_blocked");
		auto& state = park.Start(new APathLayingState);
		park.GetTerrain().SetUIFlags(60, 60, ASimJPTerrain::s_uiFence);
		park.Point(state, 60.0f, 60.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE)); // not a start
		park.Point(state, 28.0f, 20.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE)); // the start
		CHECK(park.network->GetRoadCount() == 0);
		park.park.player.SetInitialMoney(250);
		park.Point(state, 28.0f, 36.0f); // 300
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.network->GetRoadCount() == 0);
		CHECK(park.GetMoney() == 250);
		park.Point(state, 28.0f, 28.0f); // 200
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.network->GetRoadCount() > 0);
	}

	TEST_CASE("it goes on from a road, and can turn to demolition")
	{
		RoadStatePark park("jpog_path_from");
		park.Build(4.0f, 4.0f, 20.0f, 4.0f);
		auto& state = park.Start(new APathLayingState(park.At(20, 4)));
		CHECK(GetButton(state, 1) == Commands::COMMAND_DELETE);
		park.Point(state, 36.0f, 4.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.network->GetRoadCount() == 5);
		CHECK(park.Do(state, Commands::COMMAND_DELETE));
		CHECK((*park.states)->GetCurrentGameState().IsExactly(ADemolishState::m_sClass));
	}
}

TEST_SUITE("AFloraPlacementState")
{
	TEST_CASE("trees in one, four or nine cells")
	{
		RoadStatePark park("jpog_flora_state");
		g_aTreeChanges.clear();
		AFloraPlacementState::ResetPlacedFlag();
		auto& state = park.Start(new AFloraPlacementState(true));
		CHECK(GetButton(state, 2) == Commands::COMMAND_FLORA_PLACE_PALEO);
		CHECK(park.Press(state, Commands::COMMAND_SIZE)); // from nine to one
		park.Point(state, 42.0f, 50.0f);
		CHECK(park.Press(state, Commands::COMMAND_SELECT));
		CHECK(GetTreeChanges() == "paleo 42 50; ");
		CHECK(AFloraPlacementState::TreesPlaced());
		CHECK(park.Press(state, Commands::COMMAND_SELECT)); // the same are there already
		CHECK(GetTreeChanges() == "");

		CHECK(park.Press(state, Commands::COMMAND_NEXT_SELECTION)); // four
		CHECK(park.Press(state, Commands::COMMAND_FLORA_PLACE_MODERN));
		CHECK(GetTreeChanges() == "modern 42 50; modern 42 58; modern 50 50; modern 50 58; ");
		CHECK(park.Press(state, Commands::COMMAND_NEXT_SELECTION)); // nine
		CHECK(park.Press(state, Commands::COMMAND_NEXT_SELECTION)); // and no more
		park.GetTerrain().SetUIFlags(34, 42, ASimJPTerrain::s_uiRoad);
		CHECK(park.Press(state, Commands::COMMAND_FLORA_PLACE_MODERN));
		CHECK(GetTreeChanges() == "modern 34 50; modern 34 58; modern 42 42; modern 50 42; ");

		CHECK(park.Press(state, Commands::COMMAND_CLEAR)); // always nine cells
		CHECK(GetTreeChanges() == "remove 34 50; remove 34 58; remove 42 42; remove 42 50; remove 42 58; "
		                          "remove 50 42; remove 50 50; remove 50 58; ");
		CHECK(park.Press(state, Commands::COMMAND_CLEAR));
		CHECK(GetTreeChanges() == "");
	}

	TEST_CASE("the edge of the park and the kind of trees")
	{
		RoadStatePark park("jpog_flora_edge");
		g_aTreeChanges.clear();
		auto& state = park.Start(new AFloraPlacementState(false));
		park.Point(state, 2.0f, 2.0f);
		CHECK(park.Press(state, Commands::COMMAND_SELECT));
		CHECK(GetTreeChanges() == "modern 2 2; modern 2 10; modern 10 2; modern 10 10; ");
		CHECK(park.Press(state, Commands::COMMAND_CLEAR)); // the original's bug: nothing near the edge
		CHECK(GetTreeChanges() == "");
		park.Press(state, Commands::COMMAND_FLORA_TYPE);
		CHECK(GetButton(state, 2) == Commands::COMMAND_FLORA_PLACE_PALEO);
	}
}

TEST_SUITE("AParkManager")
{
	TEST_CASE("clearing cells")
	{
		RoadStatePark park("jpog_clear_roads");
		AParkManager& manager = park.park.manager;
		park.Build(4.0f, 4.0f, 36.0f, 4.0f);
		manager.ClearUIFlags(20, 0, ~1u);
		CHECK(park.At(20, 4) != nullptr);
		manager.ClearUIFlags(20, 0, 1);
		CHECK(park.At(20, 4) == nullptr);
		CHECK(park.network->GetRoadCount() == 4);
		manager.ClearUIFlags(0, 0, 9, 1, 1); // two cells
		CHECK(park.At(4, 4) == nullptr);
		CHECK(park.At(12, 4) == nullptr);
		CHECK(park.At(28, 4) != nullptr);

		park.GetTerrain().SetUIFlags(60, 60, ASimJPTerrain::s_uiModernTree);
		jpog::test::g_aShakenTrees.clear();
		manager.ClearUIFlags(60, 60, 1);
		CHECK(jpog::test::g_aShakenTrees.empty());
		manager.ClearUIFlags(60, 60, 2);
		CHECK(jpog::test::g_aShakenTrees.size() == 1);
	}

	TEST_CASE("clearing fences and buildings")
	{
		DemolitionPark park("jpog_clear_buildings");
		AParkManager& manager = park.park.manager;
		REQUIRE(park.Build(28.0f, 28.0f, 52.0f, 28.0f));
		manager.ClearUIFlags(28, 28, 4);
		CHECK(park.walls->GetPost(28, 28) == nullptr);

		AUnitBuilding* hut = static_cast<AUnitBuilding*>(
		    park.manager->CreateUnit("hut", TVector3(80.0f, 0.0f, 80.0f), TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(hut != nullptr);
		park.terrain->Get().SetUIFlags(76, 76, ASimJPTerrain::s_uiBuilding);
		CHECK(hut->GetHalfFootPrint().x == 8.0f);
		const int count = PlacementPark::CountUnits(*park.manager);
		manager.ClearUIFlags(76, 76, 1);
		CHECK(PlacementPark::CountUnits(*park.manager) == count);
		manager.ClearUIFlags(76, 76, 8);
		CHECK(PlacementPark::CountUnits(*park.manager) == count - 1);
	}
}

TEST_SUITE("ADemolishState")
{
	// Roads turn red with a picture on the ground, which needs a real terrain (#66).
	TEST_CASE("trees")
	{
		RoadStatePark park("jpog_demolish_trees");
		park.GetTerrain().SetUIFlags(60, 60, ASimJPTerrain::s_uiPaleoTree);
		g_aTreeChanges.clear();
		jpog::test::g_aShakenTrees.clear();
		auto& roads = park.Start(new ADemolishState(ADemolishState::DEMOLISH_ROADS, false));
		park.Point(roads, 60.0f, 60.0f);
		CHECK(GetTreeChanges() == "");
		auto& state = park.Start(new ADemolishState(ADemolishState::DEMOLISH_TREES, false));
		park.Point(state, 60.0f, 60.0f);
		park.Point(state, 61.0f, 61.0f); // the same cell
		CHECK(GetTreeChanges() == "red 60 60; ");
		CHECK(park.Press(state, Commands::COMMAND_PLACE));
		REQUIRE(jpog::test::g_aShakenTrees.size() == 1);
		CHECK(jpog::test::g_aShakenTrees[0] == -1.0f);
		CHECK(GetTreeChanges() == "not red 0 0; ");
	}

	TEST_CASE("the three sections of a fence")
	{
		DemolitionPark park("jpog_demolish_fence");
		REQUIRE(park.Build(28.0f, 28.0f, 76.0f, 28.0f));
		const int walls = park.walls->GetWallCount();
		const int money = park.GetMoney();
		auto& state = park.Start(new ADemolishState(ADemolishState::DEMOLISH_FENCES, false));
		park.Point(state, 64.0f, 28.0f);
		CHECK(park.Press(state, Commands::COMMAND_PLACE));
		CHECK(park.walls->GetWallCount() == walls - 3);
		CHECK(park.walls->GetWall(56, 28, WALLDIR_POSZ, true) == nullptr);
		CHECK(park.walls->GetWall(72, 28, WALLDIR_POSZ, true) == nullptr);
		CHECK(&park.WallAt(48, 28) != nullptr);
		CHECK(park.GetMoney() > money);
	}

	TEST_CASE("a gate, after a question")
	{
		DemolitionPark park("jpog_demolish_gate");
		REQUIRE(park.Build(52.0f, 28.0f, 76.0f, 28.0f));
		REQUIRE(park.walls->ChangeWallIntoAddon(&park.WallAt(64, 28), AWallManager::WALLADDON_GATE, false, nullptr));
		jpog::test::PopupGui popup(park.folder);
		const int money = park.GetMoney();
		auto& state = park.Start(new ADemolishState(ADemolishState::DEMOLISH_FENCES, false));
		park.Point(state, 64.0f, 28.0f);
		CHECK(park.Press(state, Commands::COMMAND_PLACE));
		REQUIRE(park.IsAsking());
		CHECK(park.Do(park.m_oStates->GetCurrentGameState(), Commands::COMMAND_BACK)); // no
		REQUIRE(park.IsCurrent(state));
		CHECK(park.walls->GetAddonAtPos(64, 28) != nullptr);
		park.Point(state, 64.0f, 28.0f);
		CHECK(park.Press(state, Commands::COMMAND_PLACE));
		REQUIRE(park.IsAsking());
		popup.Press("Button1"); // yes
		CHECK(park.walls->GetAddonAtPos(64, 28) == nullptr);
		CHECK(park.GetMoney() == money + 75);
		CHECK(park.walls->GetWallCount() == 3); // a section takes its place
		CHECK_FALSE(park.WallAt(64, 28).IsAddon());
	}

	TEST_CASE("a building, after a question")
	{
		DemolitionPark park("jpog_demolish_building");
		auto* hut = static_cast<AUnitBuilding*>(
		    park.manager->CreateUnit("hut", TVector3(80.0f, 0.0f, 80.0f), TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(hut != nullptr);
		for (const unsigned int x : {76, 84})
			for (const unsigned int z : {76, 84})
				park.terrain->Get().SetUIFlags(x, z, ASimJPTerrain::s_uiBuilding);
		jpog::test::PopupGui popup(park.folder);
		const int money = park.GetMoney();
		auto& state = park.Start(new ADemolishState(ADemolishState::DEMOLISH_BUILDINGS, false));
		park.Point(state, 76.0f, 76.0f); // the target finds no unit
		CHECK(park.Press(state, Commands::COMMAND_PLACE));
		CHECK_FALSE(park.IsAsking());

		// As if it had found the building.
		AParkManager::GetUnitSelection()->SetSelectedUnit(hut);
		hut->GetCommonBuildingComponent()->SetHealth(50); // of 100
		CHECK(park.Press(state, Commands::COMMAND_PLACE));
		REQUIRE(park.IsAsking());
		popup.Press("Button1"); // yes
		CHECK(park.IsCurrent(state));
		CHECK(park.GetMoney() == money + 75); // a quarter of the price
		CHECK(hut->IsDying());
		CHECK(AParkManager::GetUnitSelection()->GetSelectedUnit() == nullptr);
	}

	TEST_CASE("damaging buildings")
	{
		DemolitionPark park("jpog_demolish_damage");
		auto* hut = static_cast<AUnitBuilding*>(
		    park.manager->CreateUnit("hut", TVector3(80.0f, 0.0f, 80.0f), TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(hut != nullptr);
		park.terrain->Get().SetUIFlags(76, 76, ASimJPTerrain::s_uiBuilding);
		auto& state = park.Start(
		    new ADemolishState(ADemolishState::DEMOLISH_BUILDINGS | ADemolishState::DAMAGE_BUILDINGS, false));
		CHECK(GetButton(state, 1) == Commands::COMMAND_REPAIR);
		park.Point(state, 76.0f, 76.0f);
		AParkManager::GetUnitSelection()->SetSelectedUnit(hut);
		CHECK(park.Press(state, Commands::COMMAND_PLACE));
		CHECK(park.Press(state, Commands::COMMAND_PLACE));
		CHECK(hut->GetCommonBuildingComponent()->GetHealth() == 80);
		CHECK(park.Press(state, Commands::COMMAND_REPAIR));
		CHECK(hut->GetCommonBuildingComponent()->GetHealth() == 90);
	}
}

TEST_SUITE("AUnitMaintenanceState")
{
	// With the GUI system, for the dialogs.
	struct MaintenancePark : DemolitionPark
	{
		explicit MaintenancePark(const char* folderName) : DemolitionPark(folderName), gui(folder)
		{
			GuiSystem::LoadFiles(gui, folder, "", GetDialogs());
			access = std::make_unique<jpog::test::GuiSystemAccess>(gui);
			jpog::test::g_pGuiInterface = gui.m_pInterface;
			jpog::test::g_pGuiScreen = gui.m_pScreen;
			auto& links = jpog::test::g_oStates;
			links.guiSystem = &access->m_oSystem;
			links.getDialog = [this](const char* name) { return access->m_oSystem.GetSkuDialog(name); };
			links.getGameDialog = [this](const Toshi::TClass* dialogClass)
			{ return access->m_oSystem.GetCachedGameDialog(dialogClass); };
			access->m_oSystem.SetupGUIMenus();
		}
		~MaintenancePark()
		{
			while (!IsCurrent(*m_pState))
				m_oStates->GetCurrentGameState().RemoveSelf();
			access->m_oSystem.FlushDialogCaches();
			access.reset();
			auto& links = jpog::test::g_oStates;
			links.guiSystem = nullptr;
			links.getDialog = nullptr;
			links.getGameDialog = nullptr;
			jpog::test::g_pGuiInterface = nullptr;
			jpog::test::g_pGuiScreen = nullptr;
		}
		static std::string GetDialogs()
		{
			std::string text = GuiSystem::Dialog("AUnitRepairPopup") +
			                   GuiSystem::Widget("PGUIDialog", "RepairCost", "Label") +
			                   GuiSystem::Dialog("AMessagePopup");
			for (const char* name : {"Heading", "Message", "ButtonBox"})
				text += GuiSystem::Widget("PGUIDialog", name, "Label");
			for (const char* name : {"Button1", "Button2", "Button3", "Button4"})
				text += GuiSystem::Widget("PGUIPushButton", name, "CurrentItem");
			return text;
		}
		AUnitMaintenanceState& Maintain(AUnit& unit)
		{
			return Start(new AUnitMaintenanceState(jpog::GetUnitProxy(unit)));
		}
		void Demolish(AUnitMaintenanceState& state, const char* button)
		{
			CHECK(state.ProcessCommand(Commands::COMMAND_DEMOLISH, nullptr));
			REQUIRE(IsAsking());
			Toshi::TGUIActionEvent event{};
			Toshi::TGUIWidget* widget = access->m_oSystem.GetSkuDialog("AMessagePopup")->FindNamedChild(button);
			static_cast<PGUIButton*>(widget)->GetActionEmitter()->Throw(&event);
		}

		using GuiSystem = jpog::test::GuiSystem;
		jpog::test::TestGui gui;
		std::unique_ptr<jpog::test::GuiSystemAccess> access;
	};

	TEST_CASE("a building")
	{
		MaintenancePark park("jpog_maintain_building");
		auto* hut = static_cast<AUnitBuilding*>(
		    park.manager->CreateUnit("hut", TVector3(80.0f, 0.0f, 80.0f), TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(hut != nullptr);
		for (const unsigned int x : {76, 84})
			park.terrain->Get().SetUIFlags(x, 84, ASimJPTerrain::s_uiBuilding);
		auto& state = park.Maintain(*hut);
		CHECK(GetButton(state, 0) == Commands::COMMAND_BACK);
		CHECK(GetButton(state, 1) == Commands::COMMAND_NONE);
		CHECK(GetButton(state, 2) == Commands::COMMAND_REPAIR);

		hut->GetCommonBuildingComponent()->SetHealth(20); // of 100
		CHECK(state.ProcessCommand(Commands::COMMAND_REPAIR, nullptr));
		CHECK(hut->GetCommonBuildingComponent()->GetHealth() == 70);

		park.Demolish(state, "Button2"); // no
		CHECK(park.IsCurrent(state));
		CHECK_FALSE(hut->IsDying());
		park.Demolish(state, "Button1");
		CHECK(hut->IsDying());
		CHECK(park.terrain->Get().GetUIFlags(76, 84) == 0);
		CHECK(park.terrain->Get().GetUIFlags(84, 84) == 0);
	}

	TEST_CASE("a gate, which leaves a gap")
	{
		MaintenancePark park("jpog_maintain_gate");
		REQUIRE(park.Build(52.0f, 28.0f, 76.0f, 28.0f));
		REQUIRE(park.walls->ChangeWallIntoAddon(&park.WallAt(64, 28), AWallManager::WALLADDON_GATE, false, nullptr));
		const int count = park.walls->GetWallCount();
		park.Demolish(park.Maintain(*park.walls->GetAddonAtPos(64, 28)->GetAddonUnit()), "Button1");
		CHECK(park.walls->GetAddonAtPos(64, 28) == nullptr);
		CHECK(park.walls->GetWallCount() == count); // without gates
		CHECK(park.walls->GetWall(64, 28, WALLDIR_POSZ, true) == nullptr);
	}
}
#endif
