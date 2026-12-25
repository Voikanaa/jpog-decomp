// ATerrainSelection: the cursor on the ground, levelling, and the preview of new terrain.

#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/GameKernel.h"
#include "game/TestGameKernel.h"
#include "game/TestParkState.h"
#include "game/TestSoundManager.h"
#include "game/WallPark.h"
#include "render/FakeRenderer.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TMath.h"

#include <doctest/doctest.h>
#include <initializer_list>
#include <vector>

using doctest::Approx;
using jpog::test::FakeSysMesh;
using jpog::test::g_aDecals;
using jpog::test::SysVertex;
using jpog::test::WallPark;
using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;

#if JPOG_TEST_TERRAIN

namespace
{

struct SelectionPark : WallPark
{
	explicit SelectionPark(const char* folderName)
	    : WallPark(folderName),
	      selection(static_cast<ATerrainSelection*>(GetScheduler().CreateTask(ATerrainSelection::m_sClass, nullptr)))
	{
		REQUIRE(selection->Create());
		jpog::test::g_pTarget = &target;
		FakeSysMesh::s_apRendered.clear();
		g_aDecals.clear();
	}
	~SelectionPark()
	{
		jpog::test::g_pTarget = nullptr;
		selection->Activate(false);
		GetScheduler().DestroyTask(*selection);
		GetScheduler().Update();
	}
	static Toshi::TScheduler& GetScheduler() { return *jpog::GetGameKernel()->GetScheduler(); }

	ASimJPTerrain& GetTerrain() { return terrain->Get(); }
	float GetHeight(unsigned int x, unsigned int z) { return GetTerrain().GetHeightField()->GetHeight(x, z); }
	const std::vector<FakeSysMesh*>& Render()
	{
		FakeSysMesh::s_apRendered.clear();
		selection->Render();
		return FakeSysMesh::s_apRendered;
	}

	ATarget target;
	ATerrainSelection* selection;
};

const SysVertex& FindVertex(const FakeSysMesh& mesh, float x, float z)
{
	for (unsigned int i = 0; i < mesh.m_uiNumVertices; ++i)
		if (mesh.m_aVertices[i].x == x && mesh.m_aVertices[i].z == z)
			return mesh.m_aVertices[i];
	FAIL("no vertex at ", x, ", ", z);
	return mesh.m_aVertices[0];
}

std::vector<int> GetIndices(const FakeSysMesh& mesh, unsigned int count)
{
	return std::vector<int>(mesh.m_aIndices.begin(), mesh.m_aIndices.begin() + count);
}

} // namespace

TEST_SUITE("ATerrainSelection")
{
	TEST_CASE("the cursor follows the target")
	{
		SelectionPark park("jpog_selection_cursor");
		ATerrainSelection& selection = *park.selection;
		selection.Activate(true);
		CHECK(g_aDecals.empty()); // without a shape
		selection.SetSquareSelection(TVector2(20.0f, 28.0f), 6, 10);
		CHECK(selection.IsSquareSelection());
		CHECK_FALSE(selection.IsCircleSelection());
		CHECK(selection.GetWidth() == 6);
		CHECK(selection.GetHeight() == 10);
		REQUIRE(g_aDecals.size() == 1);
		CHECK(g_aDecals[0].min == TVector2(16.0f, 24.0f)); // always 8 wide
		CHECK(g_aDecals[0].max == TVector2(24.0f, 32.0f));
		CHECK(g_aDecals[0].alpha == 1.0f);

		park.target.SetTargetPoint(TVector3(45.0f, 0.0f, 50.5f));
		selection.OnUpdate(0.1f);
		CHECK(selection.GetCenter() == TVector2(45.0f, 50.5f));
		REQUIRE(g_aDecals.size() == 2);
		CHECK(g_aDecals[1].min == TVector2(41.0f, 46.5f));
		selection.OnUpdate(0.1f);
		CHECK(g_aDecals.size() == 2); // it didn't move
		selection.SetFlags(ATerrainSelection::FLAG_CELLS);
		selection.OnUpdate(0.1f);
		CHECK(selection.GetCenter() == TVector2(44.0f, 52.0f));

		selection.Activate(false);
		CHECK_FALSE(selection.IsSquareSelection());
	}

	TEST_CASE("an animated cursor gets darker and brighter")
	{
		SelectionPark park("jpog_selection_animation");
		ATerrainSelection& selection = *park.selection;
		selection.Activate(true);
		selection.SetSelectionType(ATerrainSelection::SELECT_MATERIAL_C);
		// The decal is only made again when the cursor moves.
		const auto update = [&](float deltaTime)
		{
			const float x = selection.GetCenter().x == 20.0f ? 24.0f : 20.0f;
			park.target.SetTargetPoint(TVector3(x, 0.0f, 20.0f));
			selection.OnUpdate(deltaTime);
			return g_aDecals.back().alpha;
		};
		CHECK(update(1.0f) == 0.5f);
		CHECK(g_aDecals.back().colour.x == 0.625f); // its own
		selection.SetFlags(ATerrainSelection::FLAG_ANIMATED);
		CHECK(update(1.0f) == Approx(0.7f));
		CHECK(update(1.0f) == Approx(0.501f));
		CHECK(update(1.0f) == Approx(0.801f));
		CHECK(update(1.0f) == 1.0f);
		CHECK(update(1.0f) == Approx(0.7f));
		selection.ClearFlags(ATerrainSelection::FLAG_ANIMATED);
		CHECK(update(1.0f) == 0.5f);
	}

	TEST_CASE("levels the ground with slopes around it")
	{
		SelectionPark park("jpog_selection_level");
		ATerrainSelection& selection = *park.selection;
		CHECK_FALSE(selection.Level(5.0f, false)); // nothing is selected
		selection.SetSquareSelection(TVector2(64.0f, 64.0f), 16, 16);
		jpog::test::g_aRefreshed.clear();
		REQUIRE(selection.Level(5.0f, false));
		CHECK(selection.GetSelectedHeight() == Approx(5.0f));
		CHECK(park.GetHeight(58, 70) == Approx(5.0f));
		CHECK(park.GetHeight(80, 64) > 0.0f); // the slope is 5 * 3.1 = 15.5 long
		CHECK(park.GetHeight(80, 64) < 5.0f);
		CHECK(park.GetHeight(90, 64) == Approx(0.0f).epsilon(0.01));
		CHECK(jpog::test::g_iSteepnessUpdates > 0);

		// Ground at 0 is water, but only sections that were changed are looked at.
		CHECK(park.GetTerrain().GetUIFlags(64, 64) == 0);
		CHECK(park.GetTerrain().GetUIFlags(88, 64) == ASimJPTerrain::s_uiWater);
		CHECK(park.GetTerrain().GetUIFlags(8, 8) == 0);
		REQUIRE(jpog::test::g_aRefreshed.size() == 1);
		const jpog::test::Region region = jpog::test::g_aRefreshed[0];
		CHECK(region.left <= 41);
		CHECK(region.top <= 41);
		CHECK(region.right >= 87);
		CHECK(region.bottom >= 87);

		// A circle, relative to the ground.
		selection.SetCircleSelection(TVector2(64.0f, 64.0f), 8, 8);
		const float before = selection.GetSelectedHeight();
		REQUIRE(selection.Raise(2.0f));
		CHECK(selection.GetSelectedHeight() > before);
		const float after = selection.GetSelectedHeight();
		REQUIRE(selection.Lower(3.0f));
		CHECK(selection.GetSelectedHeight() < after);
	}

	TEST_CASE("doesn't move buildings")
	{
		SelectionPark park("jpog_selection_building");
		ATerrainSelection& selection = *park.selection;
		park.GetTerrain().SetUIFlags(76, 64, ASimJPTerrain::s_uiBuilding);
		selection.SetSquareSelection(TVector2(64.0f, 64.0f), 16, 16);
		jpog::test::g_aChannels.clear();
		CHECK_FALSE(selection.Level(5.0f, false));
		CHECK(selection.GetSelectedHeight() == 0.0f);
		CHECK(jpog::test::g_aChannels.size() == 1);
	}

	TEST_CASE("the center stays on the island")
	{
		SelectionPark park("jpog_selection_center");
		ATerrainSelection& selection = *park.selection;
		selection.SetSquareSelection(TVector2(-20.0f, 1000.0f), 8, 8);
		selection.Level(0.0f, false);
		CHECK(selection.GetCenter() == TVector2(0.0f, 128.0f));
	}

	TEST_CASE("shows a new hill")
	{
		SelectionPark park("jpog_selection_hill");
		ATerrainSelection& selection = *park.selection;
		selection.RenderTerrainMesh(16.0f, 16.0f, 56.0f, 48.0f, 4.0f, 4.0f, 10.0f, 1.0f,
		                            ASimJPHeightField::TERRAIN_TYPE_HILLS);
		selection.Activate(true);
		REQUIRE(park.Render().size() == 1);
		const FakeSysMesh& mesh = *FakeSysMesh::s_apRendered[0];
		CHECK(mesh.m_uiNumVertices == 11 * 9);
		CHECK(mesh.m_uiNumIndices == 8 * (2 * 11 + 2));
		CHECK(GetIndices(mesh, 6) == std::vector<int>{0, 0, 11, 1, 12, 2});
		CHECK(mesh.m_aIndices[22] == 21); // the first row ends
		CHECK(mesh.m_aIndices[23] == 21);
		CHECK(mesh.m_aIndices[24] == 11);

		// In the middle: 0.2 * 10 * 0.5 + 0.8 * 10.
		const SysVertex& middle = FindVertex(mesh, 36.0f, 32.0f);
		CHECK(middle.y == Approx(-3.2f - 9.0f));
		CHECK(middle.uiColour == 0xFF00FF00);
		CHECK(middle.u == 5.0f);
		CHECK(middle.v == 4.0f);
		// The slopes are 10 long: 4 of 10 there, or 3.6.
		const float height = 3.6f * TMath::Gain075(0.4f);
		const SysVertex& slope = FindVertex(mesh, 20.0f, 32.0f);
		CHECK(slope.y == Approx(-3.2f - height));
		const float red = (1.0f - height / 6.0f) * 0.4f * 255.0f;
		CHECK(static_cast<int>(slope.uiColour >> 16 & 0xFF) == static_cast<int>(red));
		CHECK((slope.uiColour >> 8 & 0xFF) == 102); // 0.4
		CHECK(FindVertex(mesh, 16.0f, 16.0f).uiColour == 0xFF000000);
		CHECK(FindVertex(mesh, 56.0f, 48.0f).y == Approx(-3.2f));

		// What is in the way is red.
		selection.AddTerraformObstruction(36, 32);
		park.GetTerrain().SetUIFlags(24, 32, ASimJPTerrain::s_uiRoad);
		const auto getColour = [](float x, float z)
		{ return FindVertex(*FakeSysMesh::s_apRendered[0], x, z).uiColour; };
		park.Render();
		CHECK(getColour(36.0f, 32.0f) == 0xFF990000);
		CHECK(getColour(40.0f, 32.0f) == 0xFF990000); // within a step before it
		CHECK(getColour(44.0f, 32.0f) == 0xFF00FF00);
		CHECK(getColour(28.0f, 36.0f) == 0xFF990000); // the road
		selection.ClearTerraformObstructions();
		park.Render();
		CHECK(getColour(36.0f, 32.0f) == 0xFF00FF00);

		selection.Activate(false);
		CHECK(park.Render().empty());
	}

	TEST_CASE("shows water")
	{
		SelectionPark park("jpog_selection_lake");
		park.terrain->SetCliff(0, -5.0f);
		ATerrainSelection& selection = *park.selection;
		selection.Activate(true);
		const auto render = [&](float height, ASimJPHeightField::TERRAIN_TYPE type)
		{
			selection.RenderTerrainMesh(16.0f, 16.0f, 56.0f, 56.0f, 4.0f, 4.0f, height, 1.0f, type);
			REQUIRE(park.Render().size() == 1);
			return FindVertex(*FakeSysMesh::s_apRendered[0], 36.0f, 36.0f);
		};
		const SysVertex lake = render(-3.0f, ASimJPHeightField::TERRAIN_TYPE_LAKE);
		CHECK(lake.y == Approx(-3.2f + 1.0f));
		CHECK(lake.uiColour == 0xFF00009F); // 1 below the water, of 1.6

		// A lake is only where the ground is lower, but shallow water also digs.
		park.terrain->SetCliff(0, 7.0f);
		CHECK(render(-3.0f, ASimJPHeightField::TERRAIN_TYPE_LAKE).uiColour == 0xFFFFFFFF);
		CHECK(render(-1.0f, ASimJPHeightField::TERRAIN_TYPE_SHALLOW_WATER).uiColour == 0xFF00009F);
	}

	TEST_CASE("large areas need more meshes")
	{
		SelectionPark park("jpog_selection_large");
		ATerrainSelection& selection = *park.selection;
		selection.Activate(true);
		selection.RenderTerrainMesh(8.0f, 8.0f, 88.0f, 48.0f, 4.0f, 4.0f, 10.0f, 1.0f,
		                            ASimJPHeightField::TERRAIN_TYPE_MOUNTAINS);
		REQUIRE(park.Render().size() == 2);
		const FakeSysMesh& first = *FakeSysMesh::s_apRendered[0];
		const FakeSysMesh& second = *FakeSysMesh::s_apRendered[1];
		CHECK(first.m_uiNumVertices == 17 * 11);
		CHECK(second.m_uiNumVertices == 5 * 11);
		CHECK(second.m_aVertices[0].x == 72.0f); // the last ones of the first mesh again
		CHECK(second.m_aVertices[0].u == 0.0f);
		// The same meshes are used in each frame.
		for (int i = 0; i < 100; ++i)
			CHECK(park.Render().size() == 2);
	}

	TEST_CASE("draws pictures on the ground for one frame")
	{
		SelectionPark park("jpog_selection_pictures");
		park.terrain->SetCliff(0, 2.0f);
		ATerrainSelection& selection = *park.selection;
		selection.AddUIFootPrint(20, 28, ATerrainSelection::UIROT_0, 4.0f, TVector3(1.0f, 2.0f, -1.0f), nullptr);
		selection.AddUIFootPrint(36, 28, ATerrainSelection::UIROT_1, 4.0f, TVector3(1.0f, 1.0f, 1.0f), nullptr);
		REQUIRE(park.Render().size() == 2); // also while it isn't active
		const FakeSysMesh& mesh = *FakeSysMesh::s_apRendered[0];
		CHECK(mesh.m_uiNumVertices == 9);
		REQUIRE(mesh.m_uiNumIndices == 16);
		CHECK(GetIndices(mesh, 16) == std::vector<int>{0, 0, 3, 1, 4, 2, 5, 5, 3, 3, 6, 4, 7, 5, 8, 8});
		const SysVertex& corner = FindVertex(mesh, 24.0f, 24.0f);
		CHECK(corner.y == Approx(-3.0f));
		CHECK(corner.uiColour == 0xFFFFFF00);
		CHECK(corner.u == 1.0f);
		CHECK(corner.v == 0.0f);
		const SysVertex& turned = FindVertex(*FakeSysMesh::s_apRendered[1], 40.0f, 24.0f);
		CHECK(turned.u == 0.0f);
		CHECK(turned.v == 0.0f);
		CHECK(park.Render().empty());

		// 128 at most.
		for (int i = 0; i < 130; ++i)
			selection.AddUIFootPrint(20, 28, ATerrainSelection::UIROT_0, 4.0f, TVector3(1.0f, 1.0f, 1.0f), nullptr);
		CHECK(park.Render().size() == 128);
	}
}

#endif
