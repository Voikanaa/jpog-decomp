// The states that place things other than buildings on free land.

#include "game/AArtifactPlacementState.h"
#include "game/ADeployArtifactServiceTarget.h"
#include "game/ARoadAddonPlacementState.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/AWallAddonPlacementState.h"
#include "game/PlacementPark.h"
#include "game/RoadStatePark.h"
#include "simjpterrain/ASimJPTerrain.h"

using jpog::test::g_aDecals;
using jpog::test::PlacementPark;
using Toshi::TVector2;
using Toshi::TVector3;

#if JPOG_TEST_TERRAIN
namespace
{

class TestWallAddon : public AWallAddonPlacementState
{
public:
	using AWallAddonPlacementState::AWallAddonPlacementState;

	unsigned int GetBlockFlags() const { return m_pInfo->m_uiBlockFlags; }
	int GetRotation() const { return m_pInfo->m_iRotation; }
	TVector2 GetFirstCorner() const
	{
		return TVector2(static_cast<float>(m_pInfo->m_iLeft * 8), static_cast<float>(m_pInfo->m_iTop * 8));
	}
};

class TestRoadAddon : public ARoadAddonPlacementState
{
public:
	using ARoadAddonPlacementState::ARoadAddonPlacementState;

	unsigned int GetBlockFlags() const { return m_pInfo->m_uiBlockFlags; }
};

struct WallAddonPark : PlacementPark
{
	explicit WallAddonPark(const char* folderName) : PlacementPark(folderName)
	{
		// As the game's
		Write("vent", 2, 2, 150,
		      "CentreOffset = { 0, 0, -4 }; NumWallPoints = 2; WallPoint[ 0 ] { PosX = 0; PosY = 1; }\n"
		      "WallPoint[ 1 ] { PosX = 1; PosY = 1; }");
	}
};

struct RoadAddonPark : jpog::test::RoadStatePark
{
	explicit RoadAddonPark(const char* folderName) : RoadStatePark(folderName)
	{
		Build(4.0f, 4.0f, 36.0f, 4.0f);
		money = GetMoney();
	}
	int money;
};

} // namespace

TEST_SUITE("AWallAddonPlacementState")
{
	TEST_CASE("a building in a fence")
	{
		WallAddonPark park("jpog_wall_addon_state");
		REQUIRE(park.Build(52.0f, 28.0f, 76.0f, 28.0f));
		park.park.player.SetInitialMoney(1000);
		auto& state = park.Start(new TestWallAddon(AWallManager::WALLADDON_VENT, "vent"));
		park.Point(state, 100.0f, 100.0f);
		CHECK(state.GetBlockFlags() == 0xFFFFFFFF); // no fence near
		park.Point(state, 60.0f, 34.0f);
		CHECK(state.GetBlockFlags() == 0); // the fence isn't in the way
		CHECK(state.GetRotation() == 0);
		CHECK(state.GetFirstCorner().x == 56.0f); // around the section at 64, 28
		CHECK(state.GetFirstCorner().y == 16.0f);
		CHECK(park.Do(state, AGUICommands::COMMAND_FACING_ROTATE));
		park.Point(state, 60.0f, 34.0f);
		CHECK(state.GetBlockFlags() == 0);
		CHECK(state.GetRotation() == 2);
		CHECK(state.GetFirstCorner().y == 24.0f); // on the other side

		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(park.park.player.GetPlayerMoney() == 850);
		AWallUnitNode* vent = park.walls->GetAddonAtPos(64, 28);
		REQUIRE(vent != nullptr);
		CHECK(vent->IsAddon());
		park.Point(state, 60.0f, 34.0f);
		CHECK(state.GetBlockFlags() == 0xFFFFFFFF); // there is one already
	}

	TEST_CASE("a building in a fence along the other axis")
	{
		WallAddonPark park("jpog_wall_addon_along_z");
		REQUIRE(park.Build(28.0f, 52.0f, 28.0f, 76.0f));
		park.park.player.SetInitialMoney(1000);
		auto& state = park.Start(new TestWallAddon(AWallManager::WALLADDON_VENT, "vent"));
		park.Point(state, 28.0f, 60.0f);
		CHECK(state.GetBlockFlags() == 0);
		CHECK((state.GetRotation() & 1) == 1);
		CHECK(state.GetFirstCorner().y == 56.0f);
		const float first = state.GetFirstCorner().x;
		CHECK(park.Do(state, AGUICommands::COMMAND_FACING_ROTATE));
		park.Point(state, 28.0f, 60.0f);
		CHECK(state.GetBlockFlags() == 0);
		CHECK(first + state.GetFirstCorner().x == 16.0f + 24.0f); // one on each side
		// Something next to the fence is in the way.
		park.terrain->Get().PlaceBuilding(static_cast<unsigned int>(state.GetFirstCorner().x) == 16 ? 20 : 36, 60);
		park.Point(state, 28.0f, 60.0f);
		CHECK(state.GetBlockFlags() != 0);
	}
}

TEST_SUITE("ARoadAddonPlacementState")
{
	TEST_CASE("a bin at a road")
	{
		RoadAddonPark park("jpog_road_addon_state");
		TestRoadAddon& state = park.Start(new TestRoadAddon("Bin"));
		park.Point(state, 60.0f, 60.0f);
		CHECK(state.GetBlockFlags() == 0xFFFFFFFF); // no road
		park.Point(state, 20.0f, 4.0f);
		CHECK(state.GetBlockFlags() == 0);
		CHECK(state.ProcessCommand(AGUICommands::COMMAND_PLACE, nullptr));
		CHECK(park.At(20, 4)->GetAddonIndex() == park.network->GetBinRoadAddonIndex());
		CHECK(park.park.player.GetPlayerMoney() == park.money - 30);
		// A second one there costs nothing, as nothing happens.
		park.Point(state, 20.0f, 4.0f);
		CHECK(state.ProcessCommand(AGUICommands::COMMAND_PLACE, nullptr));
		CHECK(park.park.player.GetPlayerMoney() == park.money - 30);
		park.Point(state, 12.0f, 4.0f);
		CHECK(state.ProcessCommand(AGUICommands::COMMAND_PLACE, nullptr));
		CHECK(park.At(12, 4)->GetAddonIndex() == park.network->GetBinRoadAddonIndex());
	}

	TEST_CASE("something unknown ends the state")
	{
		RoadAddonPark park("jpog_road_addon_unknown");
		park.Start(new TestRoadAddon("Tree"));
		CHECK_FALSE((*park.states)->GetCurrentGameState().IsExactly(ARoadAddonPlacementState::m_sClass));
		CHECK((*park.states)->GetCurrentGameState().IsExactly(AScrollingState::m_sClass));
	}
}

TEST_SUITE("AArtifactPlacementState")
{
	TEST_CASE("the rangers bring it to a free place")
	{
		PlacementPark park("jpog_artifact_state");
		g_aDecals.clear();
		auto& state = park.Start(new AArtifactPlacementState(AArtifactPlacementState::ARTIFACT_CARNIVORE_LURE));
		CHECK(g_aDecals.size() == 1); // where the camera looks
		park.terrain->Get().PlaceBuilding(60, 60);
		park.target.SetTargetPoint(TVector3(60.0f, 0.0f, 60.0f));
		CHECK(state.OnUpdate(0.0f));
		state.Render();
		REQUIRE(g_aDecals.size() == 2);
		CHECK(g_aDecals[1].colour.x == ATerrainSelection::sm_vInvalidCol.x);
		CHECK(park.Do(state, AGUICommands::COMMAND_OK));
		CHECK(park.IsCurrent(state));

		park.target.SetTargetPoint(TVector3(30.0f, 0.0f, 40.0f));
		CHECK(state.OnUpdate(0.0f));
		state.Render();
		state.Render(); // nothing new
		REQUIRE(g_aDecals.size() == 3);
		CHECK(g_aDecals[2].colour.y == ATerrainSelection::sm_vValidCol.y);
		CHECK(g_aDecals[2].min.x == 28.0f);
		CHECK(g_aDecals[2].min.y == 38.0f);
		CHECK(g_aDecals[2].max.x == 32.0f);
		CHECK(g_aDecals[2].max.y == 42.0f);
		CHECK(park.Do(state, AGUICommands::COMMAND_OK));
		CHECK(park.IsCurrent(*park.m_pState));
		const auto& targets = jpog::test::g_oRangers.GetTargets();
		REQUIRE(targets.Begin() != targets.End());
		auto* deployed = static_cast<ADeployArtifactServiceTarget*>(targets.Begin());
		CHECK(deployed->IsExactly(ADeployArtifactServiceTarget::m_sClass));
		CHECK(deployed->GetArtifactType() == 1);
		CHECK(deployed->GetTargetPos().x == 30.0f);
		CHECK(deployed->GetTargetPos().z == 40.0f);
	}
}
#endif
