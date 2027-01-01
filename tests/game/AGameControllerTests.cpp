#include "game/ACheatActivator.h"
#include "game/ADefaultState.h"
#include "game/AGameController.h"
#include "game/AOptionLogic.h"
#include "game/AParkManager.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/AUnitManager.h"
#include "game/Ground.h"
#include "game/GuiSystem.h"
#include "game/PopupGui.h"
#include "game/SwitchShaders.h"
#include "game/TestSoundManager.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"
#include "render/FakeRenderer.h"
#include "toshi/render/TSceneObject.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <vector>

using jpog::test::g_oStates;
using jpog::test::ParkManagerAccess;

namespace
{

AGameController& Create()
{
	return *static_cast<AGameController*>(
	    jpog::GetGameKernel()->GetScheduler()->CreateTask(AGameController::m_sClass, nullptr));
}

void Destroy(AGameController& controller)
{
	jpog::GetGameKernel()->GetScheduler()->DestroyTask(controller);
	jpog::GetGameKernel()->GetScheduler()->Update();
}

struct Game
{
	Game() : controller(&Create()) {}
	~Game() { Destroy(*controller); }

	TestGameKernel kernel;
	AGameController* controller;
};

} // namespace

TEST_SUITE("AGameController")
{
	TEST_CASE("has the park and its units as its tasks")
	{
		Game game;
		AGameController& controller = *game.controller;
		CHECK(controller.GetUnitManager() == AUnitManager::GetUnitManager());
		CHECK(controller.GetParkManager()->Parent() == &controller);
		CHECK(controller.GetParkManagerConst() == controller.GetParkManager());
		CHECK(controller.GetTarget()->IsExactly(ATarget::m_sClass));
		CHECK(controller.GetCheatActivator() != nullptr);
		CHECK_FALSE(controller.IsParkVisible());
		CHECK(controller.GetWaterHeight() == 0.0f);
		CHECK(controller.GetMaterial(0) == nullptr);
		CHECK(controller.GetMaterial(0x80000000u) == nullptr);
	}

	TEST_CASE("missions can switch parts of the game off")
	{
		Game game;
		AGameController& controller = *game.controller;
		controller.DisableGameSystems(AGameController::GAMESYSTEM_DNA | AGameController::GAMESYSTEM_MAIL);
		CHECK(controller.AreGameSystemsDisabled(AGameController::GAMESYSTEM_DNA));
		CHECK(controller.AreGameSystemsDisabled(AGameController::GAMESYSTEM_DNA | AGameController::GAMESYSTEM_ECONOMY));
		CHECK_FALSE(controller.AreGameSystemsDisabled(AGameController::GAMESYSTEM_ECONOMY));
		controller.EnableGameSystems(AGameController::GAMESYSTEM_DNA);
		CHECK_FALSE(controller.AreGameSystemsDisabled(AGameController::GAMESYSTEM_DNA));
		CHECK(controller.AreGameSystemsDisabled(AGameController::GAMESYSTEM_MAIL));
	}

	TEST_CASE("the end of a movie is an event, but movies can't be queued")
	{
		Game game;
		AGameController& controller = *game.controller;
		struct Receiver
		{
			static bool TSTDCALL OnMovie(Receiver* receiver, AGameController*,
			                             AGameController::MovieFinishedEvent* event)
			{
				receiver->movies.push_back(event->m_eMovie);
				return true;
			}
			std::vector<int> movies;
		} receiver;
		Toshi::TListener<Receiver, AGameController, AGameController::MovieFinishedEvent> listener;
		listener.Connect(&controller.GetMovieFinishedEmitter(), &receiver, Receiver::OnMovie, 0);
		controller.QueueMovie(AGameController::MOVIE{2}, 0.0f, false, 0.0f);
		CHECK_FALSE(controller.PlayMovie(AGameController::MOVIE{2}, nullptr));
		CHECK(receiver.movies.empty());
		controller.MovieFinished(AGameController::MOVIE{2});
		CHECK(receiver.movies == std::vector<int>{2});
		listener.Disconnect();
	}

	TEST_CASE("the head office's message waits until the player is back in the park")
	{
		TestGameKernel kernel;
		const jpog::test::TemporaryFolder folder("jpog_game_controller");
		jpog::test::SetGameFolder(folder.Get());
		ASoundManager sounds;
		ParkManagerAccess park;
		jpog::test::StateStack states;
		jpog::test::PopupGui gui(folder);
		auto* base = new jpog::test::HudState();
		states->TransferControl(base);
		jpog::test::g_aChannels.clear();
		AGameController& controller = Create();
		const auto isShown = [&] { return states->GetCurrentGameState().IsA(AMessagePopupState::m_sClass); };

		controller.OnUpdate(0.1f);
		CHECK_FALSE(isShown());
		controller.QueueGameEventPopup(AGameController::POPUP_PARK_OPENED, false);
		controller.OnUpdate(0.1f);
		CHECK_FALSE(isShown());
		controller.QueueGameEventPopup(AGameController::POPUP_FATALITY, true);
		CHECK(AParkManager::GetParkManager()->HasRecievedVisitorWarning());
		controller.OnUpdate(0.1f);
		CHECK(isShown());
		CHECK(jpog::test::g_aChannels.size() == 1);
		states->GetCurrentGameState().RemoveSelf();
		controller.OnUpdate(0.1f); // only once
		CHECK_FALSE(isShown());

		const int money = AParkManager::GetPlayerInfo()->GetPlayerMoney();
		controller.QueueGameEventPopup(AGameController::POPUP_MONEY_WARNING, true);
		CHECK(AParkManager::GetPlayerInfo()->GetPlayerMoney() ==
		      money + AConstants::GetIntConstant(AConstantTypes::ParkMoneyWarningGift));
		Destroy(controller);
	}

	TEST_CASE("has the lights and the pictures of the park while it runs")
	{
		jpog::test::FakeRenderer renderer;
		jpog::test::GuiSystem gui;
		jpog::test::UseSwitchShaders();
		REQUIRE(renderer.CreateSystemResources());
		g_oStates.renderer = &renderer;
		jpog::test::g_fLoadingProgress = 0.0f;
		AOptionLogic().SetOption(AOptionLogic::OPTION_TEXTUREQUALITY, AOptionLogic::LMH_LOW);
		std::filesystem::create_directories(gui.m_oFolder.Get() / "Data/Terrain/Textures");
		gui.m_oFolder.Write("Data/Terrain/Textures/path2.dds", jpog::test::Bytes{1, 2, 3});
		for (const char* unit : {"bpaleo.ini", "balebig.ini", "cow.ini"}) // which the units' manager loads at once
			jpog::test::WriteUnit(gui.m_oFolder, unit, "Unit { TClass = TestUnit; }\n");
		AGameController& controller = Create();
		REQUIRE(controller.Create());
		CHECK(jpog::test::g_fLoadingProgress == 4.0f);

		Toshi::TLightingNode* models = controller.GetSceneGraphGroup(jpog::LIGHTS_MODELS);
		CHECK(models->GetAmbientColour().x == 0.27f);
		CHECK(models->GetLightDirectionMatrix()(0, 1) < 0.0f);
		CHECK(models->GetLightColourMatrix()(0, 2) == 1.0f);
		CHECK((models->GetFlags() & Toshi::TSceneObject::FLAG_VISIBLE) == 0);
		CHECK(controller.GetShadowingSceneGraphGroup(jpog::LIGHTS_MODELS)->Parent() == models);
		const Toshi::TVector4& valid = controller.GetSceneGraphGroup(jpog::LIGHTS_VALID)->GetAmbientColour();
		CHECK(valid.z == ATerrainSelection::sm_vValidCol.z * 0.71f);
		controller.SetAlphaUnitAmbient(2.0f, -1.0f, 0.5f);
		const Toshi::TVector4& bright = controller.GetSceneGraphGroup(jpog::LIGHTS_BRIGHT)->GetAmbientColour();
		CHECK(bright.x == 1.0f);
		CHECK(bright.y == 0.0f);
		CHECK(bright.z == 0.5f);

		// The only file that is there, and the renderer's picture for the others.
		const auto* road = static_cast<jpog::test::FakeTexture*>(controller.GetTexture(0));
		CHECK(road->m_aData == jpog::test::Bytes{1, 2, 3});
		CHECK(controller.GetTexture(1) == renderer.GetInvalidTexture());
		const auto* clean = static_cast<Toshi::TSysMaterial*>(controller.GetMaterial(0));
		CHECK(clean->m_apTextures[0] == controller.GetTexture(0));
		const auto* invalid = static_cast<Toshi::TSysMaterial*>(controller.GetInvalidRoadMat());
		CHECK(invalid->m_apTextures[0] == controller.GetTexture(0));
		CHECK(invalid->m_afColour[0] == ATerrainSelection::sm_vInvalidCol.x * 0.71f);

		controller.SetParkVisible(true);
		CHECK(controller.IsParkVisible());
		CHECK((models->GetFlags() & Toshi::TSceneObject::FLAG_VISIBLE) != 0);
		Destroy(controller);
		renderer.FlushDyingResources();
		AOptionLogic().SetOption(AOptionLogic::OPTION_TEXTUREQUALITY, AOptionLogic::LMH_HIGH);
		g_oStates.renderer = nullptr;
	}
}
