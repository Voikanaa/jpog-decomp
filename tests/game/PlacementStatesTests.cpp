// The states that place things other than buildings on free land.

#include "game/AArtifactPlacementState.h"
#include "game/AConstants.h"
#include "game/ADeployArtifactServiceTarget.h"
#include "game/AGatePlacementState.h"
#include "game/ARoadAddonPlacementState.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/AWallAddonPlacementState.h"
#include "game/PlacementPark.h"
#include "game/RoadStatePark.h"
#include "simjpterrain/ASimJPTerrain.h"

#include <cmath>
#include <string>
#include <utility>
#include <vector>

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

std::vector<jpog::test::TestDecal> g_aLastDecals;

// The middles of the pictures since the last call, whose colours HasColour tells.
std::string GetMiddles()
{
	std::string text;
	g_aLastDecals = std::exchange(g_aDecals, {});
	for (const jpog::test::TestDecal& decal : g_aLastDecals)
	{
		const auto getMiddle = [](float min, float max) { return std::to_string(std::lround((min + max) * 0.5f)); };
		text += (text.empty() ? "" : ", ") + getMiddle(decal.min.x, decal.max.x) + " " +
		        getMiddle(decal.min.y, decal.max.y);
	}
	return text;
}
bool HasColour(std::size_t index, AConstantTypes::eVector3Constants colour)
{
	const auto& decals = g_aDecals.empty() ? g_aLastDecals : g_aDecals;
	return decals.at(index).colour.IsEqual(AConstants::GetVector3Constant(colour));
}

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

TEST_SUITE("AGatePlacementState")
{
	TEST_CASE("a gate")
	{
		PlacementPark park("jpog_gate_state");
		park.Write("gate", 0, 0, 150, "");
		REQUIRE(park.Build(28.0f, 28.0f, 76.0f, 28.0f));
		auto& state = park.Start(new AGatePlacementState(AWallManager::WALLADDON_GATE));
		g_aDecals.clear();
		park.Point(state, 100.0f, 100.0f); // no fence is near
		CHECK(g_aDecals.empty());
		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(park.IsCurrent(state));

		park.Point(state, 57.0f, 30.0f); // the middle of the block is at 64
		park.Point(state, 58.0f, 31.0f); // the same cell
		CHECK(GetMiddles() == "68 28, 60 28");
		CHECK(HasColour(0, AConstantTypes::DecalColourBuildingSquareValid));
		CHECK(HasColour(1, AConstantTypes::DecalColourBuildingSquareValid));
		CHECK(park.Do(state, AGUICommands::COMMAND_FACING_ROTATE)); // through the same cells
		CHECK(GetMiddles() == "60 28, 68 28");
		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(park.IsCurrent(*park.m_pState));
		CHECK(park.walls->GetAddonAtPos(64, 28) != nullptr);
		CHECK(park.park.player.GetPlayerMoney() == 850);

		// There is a gate already.
		auto& second = park.Start(new AGatePlacementState(AWallManager::WALLADDON_GATE));
		g_aDecals.clear();
		park.Point(second, 57.0f, 30.0f);
		CHECK(HasColour(0, AConstantTypes::DecalColourBuildingSquareInvalid));
		CHECK(park.Do(second, AGUICommands::COMMAND_PLACE));
		CHECK(park.IsCurrent(second));

		park.park.player.SetInitialMoney(149);
		park.Point(second, 33.0f, 30.0f);
		CHECK(park.Do(second, AGUICommands::COMMAND_PLACE)); // ends without a word
		CHECK(park.IsCurrent(*park.m_pState));
		CHECK(park.walls->GetAddonAtPos(40, 28) == nullptr);
		CHECK(park.park.player.GetPlayerMoney() == 149);
	}

	TEST_CASE("the cells of a viewing vent")
	{
		PlacementPark park("jpog_vent_state");
		REQUIRE(park.Build(28.0f, 52.0f, 76.0f, 52.0f));
		auto& state = park.Start(new AGatePlacementState(AWallManager::WALLADDON_VENT));
		g_aDecals.clear();
		park.Point(state, 57.0f, 52.0f);
		// Its cells, and those for its two roads.
		CHECK(GetMiddles() == "68 52, 60 52, 60 60, 68 60, 60 68, 68 68");
		CHECK(HasColour(5, AConstantTypes::DecalColourRoadPointValid));

		park.terrain->Get().SetUIFlags(68, 44, ASimJPTerrain::s_uiBuilding);
		park.terrain->Get().SetUIFlags(60, 36, ASimJPTerrain::s_uiBuilding);
		CHECK(park.Do(state, AGUICommands::COMMAND_FACING_ROTATE)); // to the other side
		CHECK(GetMiddles() == "60 36, 68 36, 60 52, 68 52, 60 44, 68 44");
		CHECK(HasColour(0, AConstantTypes::DecalColourRoadPointInvalid));
		CHECK(HasColour(1, AConstantTypes::DecalColourRoadPointValid));
		CHECK(HasColour(4, AConstantTypes::DecalColourBuildingSquareValid));
		CHECK(HasColour(5, AConstantTypes::DecalColourBuildingSquareInvalid));
		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(park.IsCurrent(state)); // a building is in the way
	}

	TEST_CASE("the cells of the others")
	{
		PlacementPark park("jpog_other_gate_states");
		REQUIRE(park.Build(28.0f, 52.0f, 76.0f, 52.0f));
		auto& hatchery = park.Start(new AGatePlacementState(AWallManager::WALLADDON_HATCHERY));
		g_aDecals.clear();
		park.Point(hatchery, 57.0f, 52.0f);
		CHECK(GetMiddles() == "60 60, 68 60, 52 60, 76 60, 60 68, 68 68, 52 68, 76 68, 60 76, 68 76, 52 76, 76 76, "
		                      "60 84, 68 84, 52 84, 76 84");
		auto& safari = park.Start(new AGatePlacementState(AWallManager::WALLADDON_SAFARI));
		park.Point(safari, 57.0f, 52.0f);
		CHECK(GetMiddles() == "68 52, 60 52, 60 60, 68 60, 60 68, 68 68, 60 44, 68 44, 68 76");
	}

	TEST_CASE("posts beside a gate")
	{
		PlacementPark park("jpog_gate_posts");
		REQUIRE(park.Build(28.0f, 28.0f, 76.0f, 28.0f));
		REQUIRE(park.Build(76.0f, 28.0f, 76.0f, 76.0f));
		AGatePlacementState state(AWallManager::WALLADDON_GATE);
		CHECK(state.CanGateBePlacedBesideThisPost(&park.PostAt(60, 28)));
		CHECK_FALSE(state.CanGateBePlacedBesideThisPost(&park.PostAt(28, 28))); // the end
		CHECK_FALSE(state.CanGateBePlacedBesideThisPost(&park.PostAt(76, 28))); // the corner
		REQUIRE(park.walls->ChangeWallIntoAddon(&park.WallAt(64, 28), AWallManager::WALLADDON_GATE, false, nullptr));
		CHECK_FALSE(state.CanGateBePlacedBesideThisPost(&park.PostAt(60, 28)));
		CHECK(state.CanGateBePlacedBesideThisPost(&park.PostAt(52, 28)));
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
