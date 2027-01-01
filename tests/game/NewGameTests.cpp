// The dialog for a new park and its island.

#include "game/AAnimatableObject.h"
#include "game/ADebugCamera.h"
#include "game/AFlyingModelParticles.h"
#include "game/AFrontEndNewGameState.h"
#include "game/AMoviePlayer.h"
#include "game/AParkManager.h"
#include "game/ASimJPTerrainPreview.h"
#include "game/GuiSystem.h"
#include "game/OptionsDialogs.h"
#include "game/ParticlePark.h"
#include "game/TestTerrain.h"
#include "game/TestWeatherLink.h"
#include "game/WholeScene.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIItemData.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TRandom.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <doctest/doctest.h>
#include <string>
#include <utility>
#include <vector>

using doctest::Approx;
using jpog::test::g_aChannels;
using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using Toshi::TInputInterface;
using Toshi::TPlane;
using Toshi::TVector3;
using Heights = ASimJPHeightField;
using Trees = ATreeManager;

struct jpog::PreviewAccess
{
	static ASimJPTerrain* SetTerrain(ASimJPTerrainPreview& preview, ASimJPTerrain* terrain)
	{
		return std::exchange(preview.m_pTerrain, terrain);
	}
	static ASimJPHeightFieldGeneration& GetHeights(ASimJPTerrainPreview& preview) { return *preview.m_aHeights[0]; }
	static Trees::ATreeRegionsPreview& GetRegions(ASimJPTerrainPreview& preview) { return *preview.m_aTreeRegions[0]; }
	static std::vector<TVector3> GetTrees(const ASimJPTerrainPreview& preview)
	{
		std::vector<TVector3> positions;
		for (unsigned int i = 0; i < preview.m_uiTreesShown; ++i)
			positions.push_back(jpog::GetModel(*preview.m_aTrees[i])->m_oPosition);
		return positions;
	}
	static AFlyingModelParticles* GetBirds(const ASimJPTerrainPreview& preview) { return preview.m_pBirds; }
	static void AddBirds(ASimJPTerrainPreview& preview) { preview.AddBirds(); }
	static void CreatePlanes(ASimJPTerrainPreview& preview, std::array<TPlane, 6>& planes, const TVector3& position)
	{
		preview.TestCreatePlanes(planes.data(), position, 1.0f, 100.0f, 0.5f, TVector3(0.0f, 1.0f, 0.0f),
		                         TVector3(0.0f, 0.0f, 1.0f));
	}
};
using Access = jpog::PreviewAccess;

namespace
{

constexpr const char* DIALOG = "FrontEndNewGame";

struct TestMovies : Toshi::AMoviePlayer
{
	bool ShutdownMoviePlayer() override
	{
		++shutdowns;
		return true;
	}
	int shutdowns = 0;
};

// A park's numbers for new islands; it puts them back.
struct Defaults
{
	~Defaults()
	{
		Heights::sm_uiDefaultSeed = seed;
		Heights::sm_fDefaultIslandShapePower = shape;
		Heights::sm_iDefaultNoOfMountains = mountains;
		Heights::sm_iDefaultNoOfRivers = rivers;
		Heights::sm_iDefaultNoOfRiverJoins = joins;
		Trees::sm_iDefaultNoOfClumpingPoints = points;
		Trees::sm_iDefaultClumpingDist = distance;
		Trees::sm_fDefaultChanceOfTreesOutsideClump = outside;
		Trees::sm_fDefaultChanceOfTreesOnFlatGround = flat;
		Trees::sm_fDefaultChanceOfTreesOnSteepGround = steep;
		Trees::sm_fDefaultNoise = noise;
		Trees::sm_fDefaultChanceOfAppearingHigh = high;
	}
	unsigned int seed = Heights::sm_uiDefaultSeed;
	float shape = Heights::sm_fDefaultIslandShapePower;
	int mountains = Heights::sm_iDefaultNoOfMountains;
	int rivers = Heights::sm_iDefaultNoOfRivers;
	int joins = Heights::sm_iDefaultNoOfRiverJoins;
	int points = Trees::sm_iDefaultNoOfClumpingPoints;
	int distance = Trees::sm_iDefaultClumpingDist;
	float outside = Trees::sm_fDefaultChanceOfTreesOutsideClump;
	float flat = Trees::sm_fDefaultChanceOfTreesOnFlatGround;
	float steep = Trees::sm_fDefaultChanceOfTreesOnSteepGround;
	float noise = Trees::sm_fDefaultNoise;
	float high = Trees::sm_fDefaultChanceOfAppearingHigh;
};

std::string MakeDialog()
{
	using Gui = jpog::test::OptionsGui;
	std::string text = GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Dialog(DIALOG);
	for (const char* name : {"TerrainParam", "TreeParam", "RiverParam", "MountainParam"})
		text += Gui::Slider(name, 1);
	for (const char* name : {"Generate", "Start"})
		text += GuiSystem::Widget("PGUIPushButton", name, "CurrentItem");
	return text;
}

struct IslandFixture : jpog::test::WholeSceneClass, jpog::test::ParticlePark
{
	IslandFixture() : gui(folder), system(gui)
	{
		REQUIRE(Toshi::TClass::Find(PGUISliderBar::m_sClass.GetName(), nullptr) == &PGUISliderBar::m_sClass);
		REQUIRE(ADebugCamera::m_sClass.GetName() != nullptr);
		folder.Write("Data/Models/IPTree1.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		GuiSystem::LoadFiles(gui, folder, "", MakeDialog());
		jpog::test::g_pGuiInterface = gui.m_pInterface;
		jpog::test::g_pGuiScreen = gui.m_pScreen;
		g_oStates.renderer = &renderer;
		g_oStates.guiSystem = &system.m_oSystem;
		g_oStates.screen = gui.m_pScreen;
		g_oStates.moviePlayer = &movies;
		g_oStates.getDialog = [this](const char* name) { return system.m_oSystem.GetSkuDialog(name); };
		CreateSystem();
		base = new ARootState();
		states->TransferControl(base);
		g_aChannels.clear();
	}
	~IslandFixture()
	{
		while (&states->GetCurrentGameState() != base)
			states->GetCurrentGameState().RemoveSelf();
		system.m_oSystem.FlushDialogCaches();
		jpog::test::g_pGuiInterface = nullptr;
		jpog::test::g_pGuiScreen = nullptr;
	}

	Defaults defaults;
	TestMovies movies;
	jpog::test::TestGui gui;
	jpog::test::StateStack states;
	jpog::test::GuiSystemAccess system;
	ARootState* base;
};

struct DialogFixture : IslandFixture
{
	DialogFixture() { Open(); }
	void Open()
	{
		state = new AFrontEndNewGameState(false);
		states->TransferControl(state);
	}
	template <class Type> Type& Find(const char* name)
	{
		auto* widget = system.m_oSystem.GetSkuDialog(DIALOG)->FindNamedChild(name);
		REQUIRE(widget != nullptr);
		return static_cast<Type&>(*widget);
	}
	void Move(const char* name, float value)
	{
		Toshi::TGUIValueChangeEvent event(value);
		Find<PGUISliderBar>(name).GetValueEmitter()->Throw(&event);
	}
	void Press(const char* name)
	{
		Toshi::TGUIActionEvent event = {};
		Find<PGUIButton>(name).GetActionEmitter()->Throw(&event);
	}

	AFrontEndNewGameState* state;
};

} // namespace

TEST_SUITE("New game") // for the cameras
{
	TEST_CASE_FIXTURE(IslandFixture, "the camera turns around the middle of the island")
	{
		ASimJPTerrainPreview preview;
		ACamera& camera = *preview.GetCamera();
		CHECK(&camera == cameras->GetActiveCamera());
		CHECK(camera.IsA(ADebugCamera::m_sClass));
		CHECK(camera.GetFocalPoint() == TVector3(56.0f, 0.0f, 56.0f));
		CHECK(camera.GetPitch() == Approx(camera.ConstMaxPitch()).epsilon(0.05));

		const float rotation = camera.GetRotation();
		CHECK(preview.Update(0.02f));
		CHECK(camera.GetRotation() != rotation);
		preview.RotateIsland(false);
		const float stopped = camera.GetRotation();
		preview.Update(0.02f);
		CHECK(camera.GetRotation() == stopped);

		AFlyingModelParticles* birds = Access::GetBirds(preview);
		REQUIRE(birds != nullptr);
		CHECK(birds->GetPosition() == TVector3(56.0f, -10.0f, 56.0f));
	}

	TEST_CASE_FIXTURE(IslandFixture, "the same numbers make the same island")
	{
		const auto generate = [](unsigned int seed, unsigned int mountains)
		{
			ASimJPTerrainPreview preview;
			preview.SetSeed(seed);
			preview.SetMountains(mountains);
			preview.SetRivers(0, 0);
			preview.SetTrees(7, 160, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f);
			preview.GenerateTerrain();
			std::vector<float> values;
			for (int z = 0; z < 112; z += 4)
				for (int x = 0; x < 112; x += 4)
				{
					// Below the sea level of a preview (-0.7) the ground is different each time.
					values.push_back(std::max(Access::GetHeights(preview).GetData(x, z), -0.7f));
					values.push_back(Access::GetRegions(preview).IsSet(x * 9, z * 9) ? 1.0f : 0.0f);
				}
			return values;
		};
		const std::vector<float> island = generate(1234, 2);
		CHECK(island == generate(1234, 2));
		CHECK(island != generate(1235, 2));
		CHECK(island != generate(1234, 8));
		int trees = 0;
		for (std::size_t i = 1; i < island.size(); i += 2)
			trees += island[i] == 1.0f;
		CHECK(trees > 10);
	}

	TEST_CASE_FIXTURE(IslandFixture, "one tree stands for many, and not in the sea")
	{
		jpog::test::TestTerrain ground(7);
		ground.SetCliff(64, 2.0f);
		ASimJPTerrainPreview preview;
		ASimJPTerrain* ownTerrain = Access::SetTerrain(preview, &ground.Get());
		Trees::ATreeRegionsPreview& regions = Access::GetRegions(preview);
		regions.Clear();
		for (int z = 0; z < 1008; z += 8)
			for (int x = 0; x < 1008; x += 8)
				regions.Set(x, z);
		CHECK(Access::GetTrees(preview).empty());
		preview.ShowTrees(true);
		const std::vector<TVector3> trees = Access::GetTrees(preview);
		CHECK(trees.size() > 300); // of 32x32 places, nearly half are on the cliff
		CHECK(trees.size() < 512);
		for (const TVector3& tree : trees)
		{
			CHECK(tree.x > 63.0f);
			CHECK(tree.x <= 110.0f);
			CHECK(tree.y < -0.6f);
			CHECK(tree.y >= -2.2f);
		}

		// They are always in the same places.
		preview.GenTextureFromTerrain(true);
		CHECK(Access::GetTrees(preview) == trees);
		preview.ShowTrees(false);
		CHECK(Access::GetTrees(preview).empty());

		// Four cells of trees aren't enough.
		regions.Clear();
		for (int x = 768; x < 800; x += 8)
			regions.Set(x, 320);
		preview.GenTextureFromTerrain(true);
		CHECK(Access::GetTrees(preview).empty());
		regions.Set(768, 328);
		preview.GenTextureFromTerrain(true);
		CHECK(Access::GetTrees(preview).size() == 1);
		Access::SetTerrain(preview, ownTerrain);
	}

	TEST_CASE_FIXTURE(IslandFixture, "the heights of a saved park")
	{
		// 2x2 sections, after what is before them in a saved game.
		std::vector<std::uint8_t> bytes(0x20, 0xFF);
		for (const unsigned int number : {2u, 2u, 0u})
			jpog::test::Append<std::uint32_t>(bytes, number);
		for (const float height : {1.0f, 2.0f, 3.0f, 4.0f})
			jpog::test::Append<float>(bytes, height);
		bytes.resize(bytes.size() + 32 * 32);
		bytes[bytes.size() - 1] = 64; // the last corner is higher
		jpog::test::BufferFile file(bytes);

		ASimJPTerrainPreview preview;
		preview.LoadFromTerrainSaveFile(nullptr);
		preview.LoadFromTerrainSaveFile(&file);
		ASimJPHeightFieldGeneration& heights = Access::GetHeights(preview);
		const float scale = 112.0f / 32.0f * 2.5f;
		CHECK(heights.GetData(0, 0) == Approx(1.0f * scale));
		CHECK(heights.GetData(60, 0) == Approx(2.0f * scale));
		CHECK(heights.GetData(0, 60) == Approx(3.0f * scale));
		CHECK(heights.GetData(60, 60) == Approx(4.0f * scale));
		CHECK(heights.GetData(111, 111) == Approx((4.0f + 64.0f * Toshi::THeightField::s_fSectionHRangeOn128) * scale));
	}

	TEST_CASE_FIXTURE(IslandFixture, "what the camera sees of the island")
	{
		ASimJPTerrainPreview preview;
		std::array<TPlane, 6> sides;
		const TVector3 eye(10.0f, 20.0f, 30.0f);
		Access::CreatePlanes(preview, sides, eye);
		const auto isInside = [&](const TVector3& way)
		{
			bool isSeen = true;
			for (const TPlane& plane : sides)
				isSeen = isSeen && TVector3::DotProduct(plane.GetNormal(), eye + way) >= plane.GetD();
			return isSeen;
		};
		CHECK(isInside(TVector3(0.0f, 0.0f, 50.0f)));
		CHECK_FALSE(isInside(TVector3(0.0f, 0.0f, 0.5f)));
		CHECK_FALSE(isInside(TVector3(0.0f, 0.0f, 101.0f)));
		const float edge = 50.0f * std::tan(0.5f); // the half angle is 0.5
		for (const float side : {-1.0f, 1.0f})
		{
			CHECK(isInside(TVector3(0.0f, side * edge * 0.99f, 50.0f)));
			CHECK_FALSE(isInside(TVector3(0.0f, side * edge * 1.01f, 50.0f)));
			CHECK(isInside(TVector3(side * edge * 4.0f / 3.0f * 0.99f, 0.0f, 50.0f)));
			CHECK_FALSE(isInside(TVector3(side * edge * 4.0f / 3.0f * 1.01f, 0.0f, 50.0f)));
		}
		Access::AddBirds(preview);
	}

	TEST_CASE_FIXTURE(DialogFixture, "starts with the last island, but another seed")
	{
		CHECK(movies.shutdowns == 1);
		CHECK(state->HasInitialized());
		CHECK(Find<PGUISliderBar>("TerrainParam").GetMaximumValue() == 4.0f);
		CHECK(Find<PGUISliderBar>("TreeParam").GetMaximumValue() == 3.0f);
		CHECK(Find<PGUISliderBar>("RiverParam").GetMaximumValue() == 5.0f);
		CHECK(Find<PGUISliderBar>("RiverParam").GetCurrentValue() == static_cast<float>(defaults.rivers));
		CHECK(Find<PGUISliderBar>("MountainParam").GetMaximumValue() == 10.0f);
		CHECK(Find<PGUISliderBar>("MountainParam").GetStepValue() == 2.0f);
		CHECK(Find<PGUISliderBar>("MountainParam").GetCurrentValue() == static_cast<float>(defaults.mountains));
		CHECK(g_aChannels.rbegin()->second.sound == 0x1E9); // the wind
		CHECK(jpog::test::g_oLook.background[2] == 80);
		CHECK(state->OnUpdate(0.1f));

		state->RemoveSelf();
		CHECK(jpog::test::g_oLook.background[2] == 0);
		CHECK(Heights::sm_fDefaultIslandShapePower == defaults.shape);
		CHECK(Heights::sm_iDefaultNoOfMountains == defaults.mountains);
	}

	TEST_CASE_FIXTURE(DialogFixture, "the sliders choose the next park")
	{
		Move("TerrainParam", 4.0f);
		Move("RiverParam", 3.0f);
		Move("MountainParam", 6.0f);
		const auto getTrees = [&](float value)
		{
			Move("TreeParam", value);
			state->RemoveSelf();
			return std::array{static_cast<float>(Trees::sm_iDefaultNoOfClumpingPoints),
			                  static_cast<float>(Trees::sm_iDefaultClumpingDist),
			                  Trees::sm_fDefaultChanceOfTreesOutsideClump, Trees::sm_fDefaultChanceOfTreesOnFlatGround};
		};
		using Numbers = std::array<float, 4>;
		SUBCASE("none")
		{
			CHECK(getTrees(0.0f) == Numbers{0.0f, 0.0f, 0.0f, 0.0f});
		}
		SUBCASE("a few")
		{
			CHECK(getTrees(0.5f) == Numbers{3.0f, 80.0f, 0.0f, 0.5f});
		}
		SUBCASE("some")
		{
			CHECK(getTrees(1.5f) == Numbers{10.0f, 180.0f, 0.0f, 1.0f});
		}
		SUBCASE("more")
		{
			CHECK(getTrees(2.0f) == Numbers{14.0f, 200.0f, 0.0f, 1.0f});
		}
		SUBCASE("many")
		{
			CHECK(getTrees(3.0f) == Numbers{25.0f, 220.0f, 0.05f, 1.0f});
		}
		SUBCASE("too many")
		{
			CHECK(getTrees(5.0f) == Numbers{25.0f, 220.0f, 0.05f, 1.0f});
		}
		CHECK(Heights::sm_fDefaultIslandShapePower == 6.0f);
		CHECK(Heights::sm_iDefaultNoOfRivers == 3);
		CHECK(Heights::sm_iDefaultNoOfRiverJoins == 2);
		CHECK(Heights::sm_iDefaultNoOfMountains == 6);
		Open();
		CHECK(Find<PGUISliderBar>("TerrainParam").GetCurrentValue() == 4.0f);
	}

	TEST_CASE_FIXTURE(DialogFixture, "another island and the game")
	{
		state->RemoveSelf();
		const unsigned int seed = Heights::sm_uiDefaultSeed;
		Open();
		Press("Generate");
		g_oStates.createDefault = [] { return new jpog::test::HudState(); };
		Press("Start");
		CHECK(Heights::sm_uiDefaultSeed != seed);
		CHECK(AParkManager::s_eIslandCreationType == AParkManager::ISLAND_CREATION{});
		CHECK(states->GetCurrentGameState().IsA(AGameState::m_sClass));
	}

	TEST_CASE_FIXTURE(DialogFixture, "the right stick turns the island")
	{
		constexpr int RIGHT_STICK = 0x1001A;
		ACamera& camera = *cameras->GetActiveCamera();
		TInputInterface::InputEvent event(nullptr, RIGHT_STICK, TInputInterface::EVENT_AXIS_ABSOLUTE, 0.5f, 0.0f);
		CHECK(state->ProcessInput(&event, &states.m_oKeys.m_oMap));
		const float rotation = camera.GetRotation();
		state->OnUpdate(0.02f);
		CHECK(camera.GetRotation() == rotation); // no longer by itself
		Press("Generate");
		state->OnUpdate(0.02f);
		CHECK(camera.GetRotation() != rotation);
	}
}
