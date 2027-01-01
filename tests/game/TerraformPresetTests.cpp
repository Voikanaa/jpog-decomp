// ATerraformPreset: the state in which the player makes lakes and mountains.

#include "game/AConstants.h"
#include "game/AParticleSystem.h"
#include "game/ASoundManager.h"
#include "game/ASplashParticles.h"
#include "game/ATerraformPreset.h"
#include "game/ATerrainSelection.h"
#include "game/ParticlePark.h"
#include "game/PlacementPark.h"
#include "game/TestSoundManager.h"
#include "render/FakeRenderer.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/terrain/THeightField.h"

#include <cmath>

using jpog::test::FakeSysMesh;
using jpog::test::PlacementPark;
using Toshi::TVector3;

#if JPOG_TEST_TERRAIN
namespace
{

using Commands = AGUICommands;

// Terrain of 32, 48 and 64 cells, for 5 per cube of 8.
struct TerraformPark : PlacementPark
{
	explicit TerraformPark(const char* folderName)
	    : PlacementPark(folderName),
	      selection(static_cast<ATerrainSelection*>(
	          jpog::GetGameKernel()->GetScheduler()->CreateTask(ATerrainSelection::m_sClass, nullptr)))
	{
		std::string text = "FloatConstants {";
		for (const char* type : {"Mountain", "Lake", "Flat", "Hill"})
		{
			const std::string name = std::string("TerraForm") + type;
			text += name + "Level0Width = 32; " + name + "Level1Width = 48; " + name + "Level2Width = 64; " + name +
			        "DeformRatio = " + (std::string(type) == "Lake" ? "3" : "0.5") + "; ";
		}
		SetConstants(text + "}\nIntConstants { TerraformCost = 5; }\n");
		REQUIRE(selection->Create());
		jpog::test::WriteParticleFiles(folder);
		jpog::test::UseSwitchShaders();
		jpog::test::g_oStates.renderer = &renderer;
		particles = static_cast<AParticleSystem*>(
		    jpog::GetGameKernel()->GetScheduler()->CreateTask(AParticleSystem::m_sClass, nullptr));
		REQUIRE(particles->Create());
		jpog::test::ParkManagerAccess::SetTerrainSelection(selection);
		park.player.SetInitialMoney(100000);
		listener.Connect(&park.player.GetMoneyPreviewEmitter(), this, OnPreview, 0);
	}
	~TerraformPark()
	{
		listener.Disconnect();
		while (&m_oStates->GetCurrentGameState() != m_pState)
			m_oStates->GetCurrentGameState().RemoveSelf();
		jpog::test::ParkManagerAccess::SetTerrainSelection(nullptr);
		selection->Activate(false);
		jpog::GetGameKernel()->GetScheduler()->DestroyTask(*selection);
		jpog::GetGameKernel()->GetScheduler()->DestroyTask(*particles);
		jpog::GetGameKernel()->GetScheduler()->Update();
		SetConstants("FloatConstants { }\nIntConstants { TerraformCost = 0; }\n");
	}
	static bool TSTDCALL OnPreview(TerraformPark* park, APlayerInfo*, APlayerInfo::MoneyPreviewEvent* event)
	{
		park->preview = event->GetPreviewValue();
		return false;
	}
	void SetConstants(const std::string& text)
	{
		folder.Write("Data/Constant.ini", jpog::test::Bytes(text.begin(), text.end()));
		AConstants::Initialise();
	}
	float GetHeight(int x, int z)
	{
		return terrain->Get().GetHeightField()->GetHeight(static_cast<unsigned int>(x), static_cast<unsigned int>(z));
	}
	int GetMoney() { return park.player.GetPlayerMoney(); }

	// The only effect, or null.
	const ASplashParticles* GetEffect() const
	{
		const ASplashParticles* found = nullptr;
		for (const auto& effect : jpog::test::ParticleSystemAccess::GetAll(*particles))
		{
			const auto* splash = dynamic_cast<const ASplashParticles*>(effect.get());
			if (splash == nullptr || splash->GetNumParticles() == 0) // those that wait
				continue;
			CHECK(found == nullptr);
			found = splash;
		}
		return found;
	}

	ATerrainSelection* selection;
	AParticleSystem* particles = nullptr;
	int preview = -1;
	Toshi::TListener<TerraformPark, APlayerInfo, APlayerInfo::MoneyPreviewEvent> listener;
};

} // namespace

TEST_SUITE("ATerraformPreset")
{
	TEST_CASE("terrain costs as much as it moves")
	{
		struct Expected
		{
			ATerraformPreset::TERRAFORM_TYPE type;
			float middle;
			float tolerance;
		};
		for (const Expected& expected : {Expected{ATerraformPreset::TERRAFORM_MOUNTAIN, 13.0f, 4.0f},
		                                 Expected{ATerraformPreset::TERRAFORM_HILL, 12.0f, 3.0f},
		                                 Expected{ATerraformPreset::TERRAFORM_FLATTEN, 5.0f, 1.0f}})
		{
			CAPTURE(static_cast<int>(expected.type));
			TerraformPark park("jpog_terraform_cost");
			park.park.SetFlattenHeight(5.0f);
			auto& state = park.Start(new ATerraformPreset(expected.type));
			park.Point(state, 64.0f, 64.0f);
			const int cost = park.preview;
			CHECK(park.Do(state, Commands::COMMAND_PLACE));
			CHECK(park.GetMoney() == 100000 - cost);
			REQUIRE(park.GetEffect() != nullptr);
			CHECK(park.GetEffect()->GetMaterial() == AParticleSystem::MATERIAL_SMOKE);
			CHECK(park.GetEffect()->GetNumParticles() == 100);
			CHECK_FALSE(park.GetEffect()->IsLooping());
			CHECK(std::fabs(park.GetHeight(64, 64) - expected.middle) < expected.tolerance);
			CHECK(park.GetHeight(48, 48) == 0.0f);
			CHECK(park.GetHeight(47, 64) == 0.0f);

			float sum = 0.0f;
			int count = 0;
			for (int z = 48; z <= 80; z += 2)
				for (int x = 48; x < 80; x += 2, ++count)
					sum += park.GetHeight(x, z);
			const float volume = (sum / static_cast<float>(count) - 0.1f) * 16.0f; // in cubes of 8, of which 4 x 4 fit
			CHECK(static_cast<float>(cost) == doctest::Approx(volume * 5.0f).epsilon(0.03));
			CHECK(park.park.vibrations.GetInnerRadii() == std::vector<float>{32.0f});
		}
	}

	TEST_CASE("a lake")
	{
		TerraformPark park("jpog_terraform_lake");
		auto& state = park.Start(new ATerraformPreset(ATerraformPreset::TERRAFORM_LAKE));
		park.Point(state, 64.0f, 64.0f);
		const int cost = park.preview;
		CHECK(cost > 0);
		CHECK(cost < 72); // the ground is lowered by 1 at most, without the 10 cm that are free
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.GetMoney() == 100000 - cost);
		REQUIRE(park.GetEffect() != nullptr);
		CHECK(park.GetEffect()->GetMaterial() == AParticleSystem::MATERIAL_SPLASH);
		CHECK(park.GetEffect()->GetPosition() == TVector3(64.0f, -1.0f, 64.0f));
		CHECK(park.GetHeight(64, 64) < 0.0f);
		CHECK(park.GetHeight(44, 64) == 0.0f);

		// In the middle of it there is nothing more to dig.
		park.SetConstants("FloatConstants { TerraFormLakeLevel0Width = 8; TerraFormLakeLevel2Width = 8; "
		                  "TerraFormLakeDeformRatio = 3; }\nIntConstants { TerraformCost = 5; }\n");
		auto& small = park.Start(new ATerraformPreset(ATerraformPreset::TERRAFORM_LAKE));
		park.Point(small, 64.0f, 64.0f);
		CHECK(park.preview == 0);
		CHECK(park.Do(small, Commands::COMMAND_PLACE));
		CHECK(park.GetMoney() == 100000 - cost);
	}

	TEST_CASE("three sizes")
	{
		TerraformPark park("jpog_terraform_sizes");
		auto& state = park.Start(new ATerraformPreset(ATerraformPreset::TERRAFORM_HILL));
		const auto getCost = [&]
		{
			park.Point(state, 64.0f, 64.0f);
			return park.preview;
		};
		const int small = getCost();
		CHECK(park.Do(state, Commands::COMMAND_PREV_SELECTION)); // it is the smallest
		CHECK(getCost() == small);
		CHECK(park.Do(state, Commands::COMMAND_NEXT_SELECTION));
		const int medium = getCost();
		CHECK(medium > small);
		CHECK(park.Do(state, Commands::COMMAND_SIZE));
		const int large = getCost();
		CHECK(large > medium);
		CHECK(park.Do(state, Commands::COMMAND_NEXT_SELECTION)); // it is the largest
		CHECK(getCost() == large);
		CHECK(park.Do(state, Commands::COMMAND_PREV_SELECTION));
		CHECK(getCost() == medium);
		CHECK(park.Do(state, Commands::COMMAND_SIZE));
		CHECK(park.Do(state, Commands::COMMAND_SIZE));
		CHECK(getCost() == small);

		CHECK(park.Do(state, Commands::COMMAND_BACK));
		CHECK(park.IsCurrent(*park.m_pState));
	}

	TEST_CASE("what can't be reshaped")
	{
		using Preset = ATerraformPreset;
		TerraformPark park("jpog_terraform_blocked");
		park.park.SetFlattenHeight(5.0f);
		ASimJPTerrain& terrain = park.terrain->Get();
		const auto changes = [&](Preset::TERRAFORM_TYPE type)
		{
			auto& state = park.Start(new Preset(type));
			park.Point(state, 64.0f, 64.0f);
			REQUIRE(park.preview > 0);
			const int money = park.GetMoney();
			park.Do(state, Commands::COMMAND_PLACE);
			const bool isDone = park.GetMoney() != money;
			CHECK(isDone == (park.GetHeight(64, 64) != 0.0f));
			state.RemoveSelf();
			return isDone;
		};
		terrain.SetUIFlags(48, 48, ASimJPTerrain::s_uiRoad);
		CHECK_FALSE(changes(Preset::TERRAFORM_LAKE));
		CHECK_FALSE(changes(Preset::TERRAFORM_HILL));
		CHECK_FALSE(changes(Preset::TERRAFORM_MOUNTAIN));
		terrain.SetUIFlags(48, 48, ASimJPTerrain::s_uiSafariPoint);
		CHECK_FALSE(changes(Preset::TERRAFORM_HILL));
		terrain.SetUIFlags(48, 48, ASimJPTerrain::s_uiBuilding);
		CHECK_FALSE(changes(Preset::TERRAFORM_FLATTEN));
		CHECK_FALSE(changes(Preset::TERRAFORM_LAKE));
		terrain.SetUIFlags(48, 48, ASimJPTerrain::s_uiFence);
		terrain.SetUIFlags(80, 80, ASimJPTerrain::s_uiRoad);
		CHECK(changes(Preset::TERRAFORM_FLATTEN));
	}

	TEST_CASE("units and money")
	{
		TerraformPark park("jpog_terraform_units");
		jpog::test::WriteUnit(park.folder, "walker.ini", "Unit { TClass = TestUnit; }\nFlags { UnitFlags = 32; }\n");
		AUnit* walker = park.manager->CreateUnit("walker", TVector3(50.0f, 0.0f, 70.0f), TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(walker != nullptr);
		auto& state = park.Start(new ATerraformPreset(ATerraformPreset::TERRAFORM_HILL));
		park.Point(state, 64.0f, 64.0f);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.GetMoney() == 100000);

		walker->GetSteer().SetPosition(TVector3(46.0f, 0.0f, 70.0f)); // beside it
		park.park.player.SetInitialMoney(park.preview - 1);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.GetMoney() == park.preview - 1);
		park.park.player.SetInitialMoney(park.preview);
		CHECK(park.Do(state, Commands::COMMAND_PLACE));
		CHECK(park.GetMoney() == 0);
		CHECK(park.GetHeight(64, 64) > 5.0f);
	}
}
#endif
