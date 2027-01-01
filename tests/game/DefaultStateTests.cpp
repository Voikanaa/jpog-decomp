// The state in which the player looks around the park and selects units.

#include "game/ACamera.h"
#include "game/ADefaultState.h"
#include "game/AMoviePlayer.h"
#include "game/AMusicManager.h"
#include "game/APointerController.h"
#include "game/AStartMenuState.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitSelectionHudElement.h"
#include "game/MiniGamePark.h"
#include "toshi/gui/TGUIScreen.h"

#include <doctest/doctest.h>
#include <string>

using Commands = AGUICommands;
using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using Toshi::TInputInterface;
using Toshi::TVector3;

namespace
{

const TVector3 JEEP(30.0f, 0.0f, 30.0f);
const TVector3 NOTHING(100.0f, 0.0f, 100.0f);
const char* const TARGETED = "ffa8e2ff"; // light blue
const char* const SELECTED = "ffeeff90"; // yellow

std::string GetPictures()
{
	std::string text = "\n[texturesections]\n";
	for (const char* corner : {"tl", "tr", "bl", "br"})
		text += std::string("UnitSelBracket_") + corner + "\tPictures\t0\t0\t8\t8\t0\tfalse\tfalse\tfalse;\n";
	return text;
}

struct DefaultPark : jpog::test::MiniGamePark
{
	DefaultPark() : MiniGamePark(GetPictures())
	{
		ADefaultState::ChangeCameraOnActivate(true);
		selection.SetSelectedUnit(nullptr);
		element.Init();
		GetSystem().AddHudElement(&element);
		state = new ADefaultState;
		GetState().TransferControl(state);
	}
	~DefaultPark()
	{
		while (&GetState() != m_pState) // before the music goes
			GetState().RemoveSelf();
		GetSystem().RemoveHudElement(&element);
		selection.SetSelectedUnit(nullptr);
		cameras.m_pCameras->SetDefaultCamera(); // an AWorldCamera looks for fences until the end
		ADefaultState::ChangeCameraOnActivate(true);
	}

	void PointAt(const TVector3& place)
	{
		aim.SetTargetPoint(place);
		state->OnUpdate(0.2f);
	}
	bool Do(Commands::eSimJPCommandEnum command) { return state->ProcessCommand(command, nullptr); }
	unsigned int GetHUD() { return state->GetHUDState().GetHUD(); }
	std::string GetCamera() { return cameras.m_pCameras->GetActiveCamera()->GetClass().GetName(); }
	// Whether a unit has brackets of the colour.
	bool HasBox(const char* colour)
	{
		return m_oGui.Paint(0.0f).find(std::string("picture UnitSelBracket_tl ") + colour) != std::string::npos;
	}

	AMusicManager music;
	AUnitSelection& selection = *AParkManager::GetUnitSelection();
	AUnitSelectionHudElement element;
	ADefaultState* state;
};

// Writes down how it is stopped.
class StoppedPlayer : public Toshi::AMoviePlayer
{
public:
	bool StopMovie() override
	{
		log += "stop ";
		return true;
	}
	bool ShutdownMoviePlayer() override
	{
		log += "shutdown ";
		return true;
	}

	std::string log;
};

} // namespace

TEST_SUITE("ADefaultState")
{
	TEST_CASE_FIXTURE(DefaultPark, "the unit at the pointer")
	{
		CHECK(GetCamera() == "AWorldCamera");
		CHECK(GetButton(3) == Commands::COMMAND_PARK_MANAGER);
		PointAt(JEEP);
		CHECK(GetHUD() == 0x59F4B);
		CHECK(HasBox(TARGETED));
		CHECK_FALSE(HasBox(SELECTED));
		PointAt(NOTHING);
		CHECK(GetHUD() == 0x5B24B);
		CHECK_FALSE(HasBox(TARGETED));

		// Ten times a second.
		aim.SetTargetPoint(JEEP);
		state->OnUpdate(0.06f);
		CHECK(GetHUD() == 0x5B24B);
		state->OnUpdate(0.06f);
		CHECK(GetHUD() == 0x59F4B);
	}

	TEST_CASE_FIXTURE(DefaultPark, "selecting a unit")
	{
		jeep->GetTypeInfo()->ClearSelectedFlag();
		PointAt(JEEP);
		CHECK(Do(Commands::COMMAND_SELECT));
		CHECK(selection.GetSelectedUnit() == jeep);
		CHECK(jeep->GetTypeInfo()->BeenSelected());
		CHECK(GetCamera() == "AFollowCamera");
		PointAt(NOTHING);
		CHECK(GetHUD() == 0x59F4B); // as long as there is one
		CHECK(HasBox(SELECTED));

		// Nothing there.
		Do(Commands::COMMAND_SELECT);
		CHECK(selection.GetSelectedUnit() == nullptr);
		CHECK(GetCamera() == "AWorldCamera");
		CHECK(GetHUD() == 0x5B24B);
		CHECK_FALSE(HasBox(SELECTED));
	}

	TEST_CASE_FIXTURE(DefaultPark, "the next unit of the type")
	{
		AUnit* other = &CreateJeep(TVector3(50.0f, 0.0f, 80.0f));
		selection.SetSelectedUnit(jeep);
		CHECK(Do(Commands::COMMAND_NEXT_SELECTION));
		CHECK(selection.GetSelectedUnit() == other);
		CHECK(Do(Commands::COMMAND_PREV_SELECTION));
		CHECK(selection.GetSelectedUnit() == jeep);
	}

	TEST_CASE_FIXTURE(DefaultPark, "buildings show their dialog instead")
	{
		WriteUnit(folder, "hut.ini",
		          "Unit { TClass = AnimatedBuilding; FootprintX = 2; FootprintY = 2; }\nAnimations { Model = tower; }\n"
		          "Flags { UnitFlags = 8232; }\nBuilding { MaxHealth = 100; }\n");
		const TVector3 place(96.0f, 0.0f, 32.0f);
		AUnit* hut = units->CreateUnit("hut", place, TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(hut != nullptr);
		selection.SetSelectedUnit(hut);
		PointAt(place);
		CHECK(selection.GetSelectedUnit() == nullptr);
		CHECK(HasBox(TARGETED));
		CHECK(Do(Commands::COMMAND_SELECT));
		CHECK(GetState().IsA(AUnitInfoState::m_sClass));
	}

	TEST_CASE_FIXTURE(DefaultPark, "going back")
	{
		selection.SetSelectedUnit(jeep);
		GetSystem().SetHUDVisible(false);
		CHECK(Do(Commands::COMMAND_BACK)); // first only deselects
		CHECK(GetSystem().IsHUDVisible());
		CHECK(selection.GetSelectedUnit() == nullptr);
		CHECK(&GetState() == state);
		CHECK(Do(Commands::COMMAND_CLOSE));
		CHECK(GetState().IsA(AStartMenuState::m_sClass));
	}

	TEST_CASE_FIXTURE(DefaultPark, "the HUD stays hidden")
	{
		CHECK(GetSystem().IsHUDVisible());
		CHECK(Do(Commands::COMMAND_TOGGLE_HUD));
		CHECK_FALSE(GetSystem().IsHUDVisible());
		// Another state has it.
		GetState().TransferControl(new jpog::test::TestDefaultState);
		CHECK(GetSystem().IsHUDVisible());
		GetState().RemoveSelf();
		CHECK(&GetState() == state);
		CHECK_FALSE(GetSystem().IsHUDVisible());
		CHECK(Do(Commands::COMMAND_TOGGLE_HUD));
		CHECK(GetSystem().IsHUDVisible());
	}

	TEST_CASE_FIXTURE(DefaultPark, "the camera when the state comes back")
	{
		const auto comeBack = [&]
		{
			GetState().TransferControl(new jpog::test::TestDefaultState);
			selection.SetSelectedUnit(jeep);
			GetState().RemoveSelf();
		};
		ADefaultState::ChangeCameraOnActivate(false);
		CHECK_FALSE(ADefaultState::GetChangeCameraOnActivate());
		comeBack();
		CHECK(GetCamera() == "AWorldCamera");
		ADefaultState::ChangeCameraOnActivate(true);
		comeBack();
		CHECK(GetCamera() == "AFollowCamera");
	}

	TEST_CASE_FIXTURE(DefaultPark, "cheat codes")
	{
		CHECK(g_oStates.cheatKeys == 0);
		CHECK_FALSE(Send(*state, 0x20010, TInputInterface::EVENT_BUTTON_DOWN));
		CHECK(g_oStates.cheatKeys == 1);
		g_oStates.isCheatComplete = true;
		CHECK(Send(*state, 0x20010, TInputInterface::EVENT_BUTTON_DOWN));
		GetState().TransferControl(new jpog::test::TestDefaultState);
		GetState().RemoveSelf();
		CHECK(g_oStates.cheatKeys == 0); // forgotten
	}

	TEST_CASE_FIXTURE(DefaultPark, "stops the movie")
	{
		StoppedPlayer player;
		g_oStates.moviePlayer = &player;
		const ADefaultState other;
		CHECK(player.log == "stop shutdown ");
		g_oStates.moviePlayer = nullptr;
	}
}

TEST_SUITE("APointerController")
{
	TEST_CASE_FIXTURE(DefaultPark, "aims below the pointer")
	{
		const APointerController controller;
		ACamera& camera = *cameras.m_pCameras->GetActiveCamera();
		camera.SetPitch(0.0f, false); // level
		camera.SetFocalPoint(TVector3(60.0f, -10.0f, 60.0f), false);
		camera.StopAllInterpolations();
		const TVector3 eye = camera.GetPosition();
		const auto check = [&](int x, int y, float right, float down)
		{
			CAPTURE(x);
			CAPTURE(y);
			m_oGui.m_pScreen->SetPointerPosition(x, y);
			controller.RequestTargetPosition(aim);
			CHECK(aim.GetTargetType() == ATarget::TARGET_RAY);
			TVector3 ray;
			Toshi::TQuaternion::RotateVector(ray, camera.GetOrientation(), TVector3(right, down, 1.0f));
			REQUIRE(ray.y > 0.0f);
			const TVector3 ground = eye + ray * (-eye.y / ray.y);
			CHECK(aim.GetTargettedTerrain().x == doctest::Approx(ground.x).epsilon(0.01));
			CHECK(aim.GetTargettedTerrain().z == doctest::Approx(ground.z).epsilon(0.01));
		};
		check(400, 450, 0.0f, 0.5f); // the GUI has 800x600 here
		check(0, 450, -1.0f, 0.5f);
		check(600, 450, 0.5f, 0.5f);
	}
}
