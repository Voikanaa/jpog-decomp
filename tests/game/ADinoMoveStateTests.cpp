#include "game/ACameraManager.h"
#include "game/ADinoMoveState.h"
#include "game/AFeatureInfo.h"
#include "game/AParticleSystem.h"
#include "game/ASteerManager.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/AWorldCamera.h"
#include "game/ParkState.h"
#include "game/StateFixture.h"
#include "game/TestDinosaur.h"
#include "game/TestTerrain.h"
#include "gui/TestGui.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using jpog::test::g_aChannels;
using Toshi::TVector3;

namespace
{

// Goes after the states, which still use what the game knows.
struct Camera
{
	Camera() : m_pCameras(static_cast<ACameraManager*>(GetScheduler().CreateTask(ACameraManager::m_sClass, nullptr)))
	{
		REQUIRE(m_pCameras->Create());
		jpog::test::g_pCameraManager = m_pCameras;
	}
	~Camera()
	{
		jpog::test::g_pTarget = nullptr;
		jpog::test::g_pGuiScreen = nullptr;
		jpog::test::g_pCameraManager = nullptr;
		GetScheduler().DestroyTask(*m_pCameras);
		GetScheduler().Update();
		jpog::test::ParkManagerAccess::SetSteerManager(nullptr);
		jpog::test::ParkManagerAccess::SetTerrain(nullptr);
	}
	static Toshi::TScheduler& GetScheduler() { return *jpog::GetGameKernel()->GetScheduler(); }
	ACamera& Get() const { return *m_pCameras->GetActiveCamera(); }

	ACameraManager* m_pCameras;
};

// Park of 128x128 with a dinosaur. The small and the large cage have a hook for it, 1 beside their base, the medium one
// has none. The door goes down in 2 seconds.
struct MovePark : jpog::test::DinosaurPark
{
	explicit MovePark(const char* size = "4.0")
	    : DinosaurPark(std::string(AUnitTraits::GetTraitString(TRAIT_SIZE)) + " = " + size + "; "), terrain(8),
	      gui(folder)
	{
		jpog::test::ParkManagerAccess::SetTerrain(&terrain.Get());
		REQUIRE(steers.OnCreate());
		jpog::test::ParkManagerAccess::SetSteerManager(&steers);
		REQUIRE(camera.m_pCameras->SetCameraType(&AWorldCamera::m_sClass));
		for (const char* name : {"Cage_Sm", "Cage_Md", "Cage_Lg"})
		{
			jpog::test::SkeletonOptions options;
			options.boneNames[0] = "bld_loc1";
			options.boneNames[1] = std::string(name) == "Cage_Md" ? "Cage_steg" : "Cage_raptor";
			options.boneNames[2] = "bld_loc2";
			options.sequenceNames[1] = "vhc_door_dn";
			folder.Write((std::string("Data/Models/") + name + ".tmd").c_str(),
			             jpog::test::MakeModel(jpog::test::MakeSkeleton(options)));
		}
		jpog::test::g_oStates.renderer = Toshi::TRenderInterface::GetRenderer();
		jpog::test::g_pGuiScreen = gui.m_pScreen;
		jpog::test::g_pTarget = &target;
		jpog::test::g_iPauses = 0;
		Toshi::TSystem::GetLocale()->Insert(0x2C2B, Toshi::TSystem::GetWStringPool()->Get(Toshi::TWString("Carrying")));
		dinosaur = &Create("raptor", TVector3(40.0f, 0.0f, 48.0f));
		dinosaur->SetAnimatableTranslateDirect(TVector3(40.0f, 0.0f, 48.0f)); // as after the first frame
		g_aChannels.clear();                                                  // the sound of its birth
		target.SetTargetPoint(TVector3(80.0f, 0.0f, 64.0f));
	}
	~MovePark()
	{
		while (IsMoving())
			states->GetCurrentGameState().RemoveSelf();
		units->DestroyAllUnits();
	}

	ADinoMoveState& Start()
	{
		states->TransferControl(new AScrollingState);
		auto* state = new ADinoMoveState(dinosaur);
		states->TransferControl(state);
		return *state;
	}
	bool IsMoving() { return states->GetCurrentGameState().IsA(ADinoMoveState::m_sClass); }
	void Update(ADinoMoveState& state, float time)
	{
		renderer.BeginScene();
		state.OnUpdate(time);
		renderer.EndScene();
	}
	// Until the player can choose the place.
	void Lift(ADinoMoveState& state)
	{
		for (int i = 0; i < 400 && GetHint() != "Carrying"; ++i)
			Update(state, 0.1f);
		REQUIRE(GetHint() == "Carrying");
	}
	std::string GetHint() const
	{
		return Toshi::TCString(states->GetCurrentHUDState().GetHintMessage().GetLocalisedString()).GetString(0);
	}
	TVector3 GetModelPosition() const { return dinosaur->GetAnimatableObject()->GetModelInstancePos(); }
	static float GetVolume() { return g_aChannels.empty() ? -1.0f : g_aChannels.begin()->second.volume; }

	jpog::test::TestTerrain terrain;
	ASteerManager steers;
	jpog::test::TestGui gui;
	Camera camera;
	ATarget target;
	jpog::test::StateStack states;
	TestDinosaur* dinosaur;
	AParticleSystem particles; // without any effects
};

bool IsAllowed(const char* feature)
{
	return jpog::GetFeatureInfo().IsFeatureAllowed(jpog::test::Name(feature));
}

constexpr auto PLACE = AGUICommands::COMMAND_PLACE;
constexpr auto CANCEL = AGUICommands::COMMAND_CANCEL;

} // namespace

TEST_SUITE("ADinoMoveState")
{
#if JPOG_TEST_TERRAIN
	TEST_CASE_FIXTURE(MovePark, "the park waits while a dinosaur is moved")
	{
		jpog::GetFeatureInfo().SetFeatureAllowed(jpog::test::Name("LoadGame"), false);
		ADinoMoveState& state = Start();
		CHECK(jpog::test::g_iPauses == 1);
		for (const char* feature : {"SaveGame", "LoadGame", "Path", "Mail"})
			CHECK_FALSE(IsAllowed(feature));
		REQUIRE(g_aChannels.size() == 1);
		CHECK(g_aChannels.begin()->second.sound == 0x2DA);
		CHECK(g_aChannels.begin()->second.pitch == 0.75f);
		CHECK_FALSE(g_aChannels.begin()->second.isPaused);
		CHECK(GetVolume() == 0.0f);

		CHECK(state.ProcessCommand(CANCEL, nullptr));
		CHECK_FALSE(IsMoving());
		CHECK(jpog::test::g_iPauses == 0);
		CHECK(IsAllowed("SaveGame"));
		CHECK_FALSE(IsAllowed("LoadGame"));
		CHECK(IsAllowed("Path"));
		CHECK(g_aChannels.empty());
		jpog::GetFeatureInfo().SetFeatureAllowed(jpog::test::Name("LoadGame"), true);
	}

	TEST_CASE_FIXTURE(MovePark, "the cage comes down and gets louder")
	{
		ADinoMoveState& state = Start();
		// It starts 20 above the dinosaur and moves by 5 each second.
		Update(state, 0.5f);
		REQUIRE_FALSE(g_aChannels.empty());
		CHECK(g_aChannels.begin()->second.position.y == -17.5f);
		CHECK(g_aChannels.begin()->second.position.z == 47.0f); // so that its hook is above the dinosaur
		CHECK(GetVolume() == 1.0f);                             // the ground is 30 below its limit
		CHECK(GetModelPosition().y == 0.0f);
	}

	TEST_CASE_FIXTURE(MovePark, "a dinosaur is carried and put down")
	{
		ADinoMoveState& state = Start();
		Lift(state);
		CHECK(camera.Get().IsA(AWorldCamera::m_sClass));
		Update(state, 0.1f);
		Update(state, 0.1f);
		// The hook is above the dinosaur's bone, in the middle between the ground and the cage.
		const TVector3 carried = GetModelPosition();
		CHECK(carried.x == 80.0f);
		CHECK(carried.y == -20.0f);
		CHECK(carried.z == 65.0f);                                // on the hook
		CHECK(dinosaur->GetSteer().GetPosition().y == carried.y); // it is really there

		CHECK(state.ProcessCommand(PLACE, nullptr));
		CHECK(GetHint().empty());
		CHECK(state.ProcessCommand(CANCEL, nullptr)); // too late
		REQUIRE(IsMoving());
		for (int i = 0; i < 400 && IsMoving(); ++i)
			Update(state, 0.1f);
		CHECK_FALSE(IsMoving());
		const TVector3 place = dinosaur->GetSteer().GetPosition();
		CHECK(place.x == 80.0f);
		CHECK(place.y == doctest::Approx(0.3f)); // the cage stands that deep in the ground
		CHECK(place.z == 65.0f);
	}

	TEST_CASE_FIXTURE(MovePark, "the place must be free")
	{
		const auto getPrint = []
		{ return jpog::test::TerrainSelectionAccess::GetFootPrints(*AParkManager::GetTerrainSelection()).back(); };
		terrain.SetCliff(96, -10.0f);
		terrain.Get().SetUIFlags(100, 65, ASimJPTerrain::s_uiWater);
		ADinoMoveState& state = Start();
		Lift(state);
		target.SetTargetPoint(TVector3(100.0f, 0.0f, 64.0f));
		Update(state, 0.1f);
		CHECK(getPrint().x == 100.0f);
		CHECK(GetModelPosition().y == -20.0f); // above the water's height, not the ground
		CHECK(state.ProcessCommand(PLACE, nullptr));
		CHECK(GetHint() == "Carrying");
		REQUIRE(g_aChannels.size() == 2);
		CHECK(g_aChannels.rbegin()->second.sound == 0xB);

		// It stays inside the park, and what shows its place even farther.
		target.SetTargetPoint(TVector3(0.0f, 0.0f, 0.0f));
		Update(state, 0.1f);
		CHECK(GetModelPosition().x == 1.0f);
		CHECK(GetModelPosition().z == 1.0f);
		CHECK(getPrint().x == 4.0f);
		CHECK(getPrint().y == 4.0f);
		CHECK(state.ProcessCommand(PLACE, nullptr));
		CHECK(GetHint().empty());
	}

	TEST_CASE("cages by the size of the dinosaur")
	{
		// The cage's own place, which its hook moves.
		const auto getCagePlace = [](const char* size)
		{
			MovePark park(size);
			park.Update(park.Start(), 0.5f);
			return g_aChannels.begin()->second.position.z;
		};
		CHECK(getCagePlace("4.9") == 47.0f);
		CHECK(getCagePlace("5.0") == 48.0f);
		CHECK(getCagePlace("9.4") == 48.0f);
		CHECK(getCagePlace("9.5") == 47.0f);
	}

	TEST_CASE("a cage without a hook for the dinosaur")
	{
		MovePark park("6.0");
		ADinoMoveState& state = park.Start();
		park.Lift(state);
		park.Update(state, 0.1f);
		// It hangs at the cage's base.
		CHECK(park.GetModelPosition().x == 80.0f);
		CHECK(park.GetModelPosition().z == 64.0f);
		CHECK(park.GetModelPosition().y == doctest::Approx(-20.0f).epsilon(0.05));
	}

	TEST_CASE_FIXTURE(MovePark, "a dinosaur goes back if the player stops")
	{
		ADinoMoveState& state = Start();
		Lift(state);
		Update(state, 0.1f);
		CHECK(state.ProcessCommand(AGUICommands::COMMAND_BACK, nullptr));
		CHECK_FALSE(IsMoving());
		const TVector3 position = dinosaur->GetSteer().GetPosition();
		CHECK(position.x == 40.0f);
		CHECK(position.z == 48.0f);
	}
#endif
}
