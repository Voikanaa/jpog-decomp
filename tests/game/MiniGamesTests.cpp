// The small games with the dinosaurs: the safari, the balloon and the hunt that was never finished. Expected values are
// worked out by hand.

#include "game/ABalloonSteer.h"
#include "game/ACamera.h"
#include "game/AGUISystem.h"
#include "game/AGeom.h"
#include "game/AMessagePopupState.h"
#include "game/AMiniBalloonState.h"
#include "game/AMiniGameFollowCamera.h"
#include "game/AMiniHuntingState.h"
#include "game/AMiniSafariState.h"
#include "game/AMusicManager.h"
#include "game/AParam.h"
#include "game/APhotoAlbum.h"
#include "game/APrimShapes.h"
#include "game/AScopeCamera.h"
#include "game/ASelectState.h"
#include "game/AStartMenuState.h"
#include "game/AUnitNNPerception.h"
#include "game/AUnitSelection.h"
#include "game/AVisSafariComponent.h"
#include "game/Airfield.h"
#include "game/MiniGamePark.h"
#include "game/TestVisitors.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <string>

using Commands = AGUICommands;
using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using jpog::test::MiniGamePark;
using jpog::test::SafariSteerAccess;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TInputInterface;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

// A visitor who counts as rescued without the states of the real ones.
class Castaway : public TestVisitor
{
public:
	Toshi::TClass& GetClass() const override;
	void InitialiseUnit(const TVector3& position, const TVector3& facing) override
	{
		AUnit::InitialiseUnit(position, facing);
	}
	bool SetBeingRescued() override
	{
		++m_iRescueCount;
		return true;
	}
	void SetState(AVisitorData::VisitorStates state) { m_iState = static_cast<signed char>(state); }

	static Toshi::TClass m_sClass;

	int m_iRescueCount = 0;

protected:
	void LoadINX() override {}
	bool OnCreate() override { return AVisibleUnit::OnCreate(); }
	void OnPostCreate() override {}
	void OnDestroy() override { AVisibleUnit::OnDestroy(); }

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
JPOG_DEFINE_CLASS(Castaway, AVisitorInterface)

namespace
{

// Keys; our names.
constexpr int BUTTON_A = 0x1000D;
constexpr int BUTTON_B = 0x1000E;
constexpr int BUTTON_X = 0x1000F;
constexpr int ARROW_KEYS = 0x20001;

class TestSafari : public AMiniSafariState
{
public:
	using AMiniGameState::GetExtraBulletsLeft;
	using AMiniGameState::GetFollowCamera;
	using AMiniGameState::GetMessageHUD;
	using AMiniGameState::GetMiniGameStatsHud;
	using AMiniGameState::GetProxList;
	using AMiniGameState::GetRadarHud;
	using AMiniGameState::GetScopeCamera;
	using AMiniGameState::GetState;
	using AMiniGameState::GetWeapon;
	using AMiniGameState::m_bMessageShown;
	using AMiniGameState::SetState;
	using AMiniGameState::STATE_END_GAME;
	using AMiniGameState::STATE_SHOOT;
	using AMiniGameState::STATE_TAKE_PHOTO;
	using AMiniGameState::STATE_USER_DRIVE_VEHICLE;
	using AMiniSafariState::AMiniSafariState;
	using AMiniSafariState::IsValidTarget;
};

class TestBalloonGame : public AMiniBalloonState
{
public:
	using AMiniBalloonState::AMiniBalloonState;
	using AMiniGameState::GetMessageHUD;
	using AMiniGameState::GetScopeCamera;
	using AMiniGameState::GetState;
	using AMiniGameState::STATE_TAKE_PHOTO;
};

class TestHunt : public AMiniHuntingState
{
public:
	using AMiniHuntingState::AMiniHuntingState;
	using AMiniHuntingState::SHOT_HEAD;
	using AMiniHuntingState::ShotTarget;
	using AMiniHuntingState::ShowActualWeapons;
};

// The depot of the car, without its model.
class TestDepot : public AVisSafariComponent
{
	void AttachRescuedVisitorToRide(AVisibleUnit*) override {}
};

struct GamePark : MiniGamePark
{
	GamePark()
	{
		jpog::test::g_bMissionRunning = false;
		jpog::test::g_bMissionAction = false;
		LoadTexts({{"5141", "Left %1"}, {"5143", "Photos %1"}, {"5144", "Penalty %1"}, {"5145", "Needed %1"}});
		GetState().TransferControl(new jpog::test::TestDefaultState());
		// The button in front of the HUD's others.
		AParkManager::GetUnitSelection()->SetSelectedUnit(nullptr);
	}
	~GamePark()
	{
		while (&GetState() != m_pState) // before the music goes
			GetState().RemoveSelf();
		jpog::test::g_bMissionRunning = false;
		jpog::test::g_bMissionAction = false;
		jpog::test::g_bMissionSafari = false;
	}

	static int GetSound()
	{
		return jpog::test::g_aChannels.empty() ? -1 : jpog::test::g_aChannels.rbegin()->second.sound;
	}
	Commands::eSimJPCommandEnum GetCommand(int button)
	{
		return jpog::HudView{GetState().GetHUDState()}.GetCommand(button);
	}

	AMusicManager music;
};

struct SafariGame : GamePark
{
	SafariGame() : game(new TestSafari(jeep)) {}
	~SafariGame()
	{
		if (!isStarted)
			delete game;
	}

	TestSafari& Start()
	{
		isStarted = true;
		GetState().TransferControl(game);
		return *game;
	}
	void Set(const char* name, const AParam& value)
	{
		AParams arguments(2);
		AParams variables(0);
		arguments.SetParam(1, value);
		CHECK(game->SetMiniGameParam(TCString(name), arguments, variables).GetType() == PARAM_NONE);
	}
	bool Do(Commands::eSimJPCommandEnum command) { return game->ProcessCommand(command, nullptr); }
	bool Send(int doodad, TInputInterface::EventType type, float x = 0.0f, float y = 0.0f)
	{
		return MiniGamePark::Send(*game, doodad, type, x, y);
	}

	TestSafari* game;
	bool isStarted = false;
};

} // namespace

TEST_SUITE("AMiniSafariState")
{
	TEST_CASE_FIXTURE(SafariGame, "the player drives the car")
	{
		Start();
		CHECK(game->GetState() == TestSafari::STATE_USER_DRIVE_VEHICLE);
		CHECK(jeep->SoundState_IsEngineRunning());
		CHECK(game->GetWeapon() == AShootingUnitComponent::WEAPON_HUNTING_RIFLE);
		CHECK(game->GetExtraBulletsLeft() == -1);
		CHECK(GetCommand(0) == Commands::COMMAND_BACK);
		CHECK(GetCommand(1) == Commands::COMMAND_NONE);
		CHECK(GetCommand(2) == Commands::COMMAND_TAKE_PHOTO);
		CHECK(GetCommand(3) == Commands::COMMAND_BEEP_HORN);
		CHECK(game->GetMiniGameStatsHud()->IsShown());
		CHECK(game->GetRadarHud()->IsShown());
		CHECK_FALSE(game->GetMessageHUD()->IsShown());
		CHECK(game->OnUpdate(0.1f));
		CHECK(game->GetRadarHud()->FindTarget(static_cast<int>(depot->GetUID())) != nullptr);
		CHECK(game->IsValidTarget(depot) == depot->IsSelectable());
	}

	TEST_CASE_FIXTURE(SafariGame, "the keys")
	{
		Start();
		SafariSteerAccess steer(jeep->Steer());
		CHECK(Send(BUTTON_X, TInputInterface::EVENT_BUTTON_DOWN));
		jeep->Steer().Update(0.1f);
		CHECK(steer.Speed() > 0.0f);
		CHECK(Send(BUTTON_X, TInputInterface::EVENT_BUTTON_UP));
		CHECK(Send(BUTTON_A, TInputInterface::EVENT_BUTTON_UP));
		CHECK(Send(BUTTON_A, TInputInterface::EVENT_BUTTON_REPEAT));
		CHECK(Send(ARROW_KEYS, TInputInterface::EVENT_AXIS_ABSOLUTE, 1.0f, -1.0f));
		CHECK(Send(BUTTON_B, TInputInterface::EVENT_BUTTON_DOWN));
		CHECK(Send(BUTTON_B, TInputInterface::EVENT_BUTTON_UP));
	}

	TEST_CASE_FIXTURE(SafariGame, "what a mission allows")
	{
		Set("SafariFlag", AParam(TestSafari::FLAG_NO_PHOTOS | TestSafari::FLAG_CANNOT_LEAVE));
		Set("safariflag", AParam(static_cast<float>(TestSafari::FLAG_CAN_RESCUE | TestSafari::FLAG_JEEPS_LEFT)));
		Set("JeepsMax", AParam(4));
		Set("JeepsRemaining", AParam(2));
		Set("IsScenario", AParam(true));
		Start();
		CHECK(GetCommand(0) == Commands::COMMAND_NONE);
		CHECK(GetCommand(1) == Commands::COMMAND_RGR_MODE_RESCUE_VISITOR);
		CHECK(GetCommand(2) == Commands::COMMAND_NONE);
		game->OnUpdate(0.1f);
		game->CheatEnableShootMode(true);
		game->SetState(TestSafari::STATE_USER_DRIVE_VEHICLE);
		CHECK(GetCommand(2) == Commands::COMMAND_SHOOT);
		CHECK(Do(Commands::COMMAND_BACK));
		CHECK(GetState().IsA(AStartMenuState::m_sClass));
	}

	TEST_CASE_FIXTURE(SafariGame, "dinosaurs that don't fear the car")
	{
		const float* inputs = jeep->GetNNPerception() ? jeep->GetNNPerception()->GetInputs() : nullptr;
		if (!inputs)
			return;
		Set("JeepNotThreat", AParam(true));
		CHECK(inputs[1] == 0.0f);
		Set("JeepNotThreat", AParam(false));
		CHECK(inputs[1] == 1.0f);
	}

	TEST_CASE_FIXTURE(SafariGame, "leaving the car")
	{
		Start();
		CHECK(Do(Commands::COMMAND_BACK));
		REQUIRE(GetState().IsA(AMessagePopupState::m_sClass));
		static_cast<AMessagePopupState&>(GetState()).OnSelection(Commands::COMMAND_NO);
		CHECK(&GetState() == game);
		CHECK(game->GetState() == TestSafari::STATE_USER_DRIVE_VEHICLE);

		CHECK(Do(Commands::COMMAND_CLOSE));
		static_cast<AMessagePopupState&>(GetState()).OnSelection(Commands::COMMAND_YES);
		CHECK(GetState().IsA(ASelectState::m_sClass));
		CHECK(AParkManager::GetUnitSelection()->GetSelectedUnit() == jeep);
	}

	TEST_CASE_FIXTURE(SafariGame, "photos")
	{
		AParkManager::GetPhotoAlbum()->SetMaxPhotoCount(20);
		Start();
		SafariSteerAccess(jeep->Steer()).Speed() = 3.0f;
		CHECK(Do(Commands::COMMAND_TAKE_PHOTO)); // not while it moves
		CHECK(game->GetState() == TestSafari::STATE_USER_DRIVE_VEHICLE);
		CHECK(GetSound() == 0xB);
		SafariSteerAccess(jeep->Steer()).Speed() = 0.0f;
		CHECK(Do(Commands::COMMAND_TAKE_PHOTO));
		CHECK(game->GetState() == TestSafari::STATE_TAKE_PHOTO);
		CHECK_FALSE(jeep->SoundState_IsEngineRunning());
		CHECK_FALSE(game->GetRadarHud()->IsShown());
		const int count = AParkManager::GetPhotoAlbum()->PhotoCount();
		CHECK(Do(Commands::COMMAND_TAKE_PHOTO));
		CHECK(AParkManager::GetPhotoAlbum()->PhotoCount() == count + 1);
		game->OnUpdate(0.1f);
		CHECK(GetCommand(2) == Commands::COMMAND_TAKE_PHOTO);
		AParkManager::GetPhotoAlbum()->SetMaxPhotoCount(count + 1);
		game->OnUpdate(0.1f);
		CHECK(GetCommand(2) == Commands::COMMAND_NONE);
		CHECK(Do(Commands::COMMAND_BACK));
		CHECK(game->GetState() == TestSafari::STATE_USER_DRIVE_VEHICLE);
	}

	TEST_CASE_FIXTURE(SafariGame, "shooting")
	{
		Start();
		CHECK(Do(Commands::COMMAND_SHOOT));
		CHECK(game->GetState() == TestSafari::STATE_SHOOT);
		CHECK(GetCommand(3) == Commands::COMMAND_ZOOM_IN);
		CHECK(Do(Commands::COMMAND_ZOOM_IN));
		for (int i = 0; i < 10; ++i)
			game->OnUpdate(0.1f);
		CHECK(GetCommand(3) == Commands::COMMAND_ZOOM_OUT);
		CHECK(Do(Commands::COMMAND_CANCEL));
		CHECK(game->GetState() == TestSafari::STATE_USER_DRIVE_VEHICLE);
	}

	TEST_CASE_FIXTURE(SafariGame, "rescuing visitors")
	{
		jpog::test::WriteUnit(folder, "castaway.ini",
		                      "Unit { TClass = Castaway; }\nAnimations { Model = tower; }\n"
		                      "Flags { UnitFlags = 32808; }\nTraits { Mass = 1.0; Radius = 0.5; Speed = 8.0; }\n");
		const auto add = [this](float x, AVisitorData::VisitorStates state) -> Castaway&
		{
			AUnit* unit = units->CreateUnit("castaway", TVector3(x, 0.0f, 30.0f), TVector3(1.0f, 0.0f, 0.0f));
			REQUIRE(unit);
			static_cast<Castaway*>(unit)->SetState(state);
			return static_cast<Castaway&>(*unit);
		};
		depot->DeleteComponents();
		safari = new TestDepot;
		safari->AUnitComponent::Initialise(*depot, depot->GetTypeInfo()->GetProperties());
		depot->AddComponent(*safari);
		Castaway& stranded = add(32.0f, AVisitorData::VSTATE_OFFROAD_WAITING);
		Castaway& dead = add(33.0f, AVisitorData::VSTATE_OFFROAD_WAITING);
		dead.m_bIsDead = true;
		Castaway& onRoad = add(28.0f, AVisitorData::VSTATE_DEAD); // any that is not off the road
		Castaway& far = add(50.0f, AVisitorData::VSTATE_OFFROAD_WAITING);
		Start();

		SafariSteerAccess steer(jeep->Steer());
		steer.Speed() = 3.0f;
		CHECK(Do(Commands::COMMAND_RGR_MODE_RESCUE_VISITOR)); // not while it moves
		CHECK(GetSound() == 0xB);
		CHECK(stranded.m_iRescueCount == 0);

		steer.Speed() = 0.0f;
		CHECK(Do(Commands::COMMAND_RGR_MODE_RESCUE_VISITOR));
		CHECK(safari->IsUnitRescued(&stranded));
		CHECK(stranded.m_iRescueCount == 1);
		CHECK(dead.m_iRescueCount == 0);
		CHECK(onRoad.m_iRescueCount == 0);
		CHECK(far.m_iRescueCount == 0);

		// A mission also takes those on the road; nobody is rescued twice.
		Set("IsScenario", AParam(true));
		CHECK(Do(Commands::COMMAND_RGR_MODE_RESCUE_VISITOR));
		CHECK(stranded.m_iRescueCount == 1);
		CHECK(onRoad.m_iRescueCount == 1);
		CHECK(safari->GetTotalVisitorsInRideCount() == 2);

		// There are three seats.
		Castaway& third = add(31.0f, AVisitorData::VSTATE_OFFROAD_WAITING);
		Castaway& fourth = add(29.0f, AVisitorData::VSTATE_OFFROAD_WAITING);
		CHECK(Do(Commands::COMMAND_RGR_MODE_RESCUE_VISITOR));
		CHECK(third.m_iRescueCount + fourth.m_iRescueCount == 1);
	}

	TEST_CASE_FIXTURE(SafariGame, "the battery")
	{
		Start();
		SafariSteerAccess steer(jeep->Steer());
		steer.Fuel() = 24.0f; // of 240
		game->OnUpdate(0.1f);
		CHECK(GetSound() == 0x265);
		CHECK(jeep->Steer().IsFlagSet(ASafariSteer::FLAG_FUEL_WARNING));
		Set("SafariFlag", AParam(TestSafari::FLAG_ENDLESS));
		game->OnUpdate(0.1f);
		CHECK(steer.Fuel() == 240.0f);
		CHECK_FALSE(jeep->Steer().IsFlagSet(ASafariSteer::FLAG_FUEL_WARNING));

		game->SetState(TestSafari::STATE_USER_DRIVE_VEHICLE);
		jeep->BreakDown(); // doesn't end the game
		game->OnUpdate(0.1f);
		CHECK(game->GetState() == TestSafari::STATE_USER_DRIVE_VEHICLE);
	}

	TEST_CASE_FIXTURE(SafariGame, "an empty battery ends the game")
	{
		Start();
		SafariSteerAccess(jeep->Steer()).Fuel() = 0.0f;
		game->OnUpdate(0.1f);
		CHECK(game->GetState() == TestSafari::STATE_END_GAME);
		CHECK(GetCommand(2) == Commands::COMMAND_NONE);
	}

	TEST_CASE_FIXTURE(SafariGame, "the scores of a mission")
	{
		APhotoAlbum& album = *AParkManager::GetPhotoAlbum();
		album.SetObjectiveScore(700);
		album.SetMaxPhotoCount(9);
		album.AdjustPenalty(25.5f, false);
		const int count = album.PhotoCount();
		Set("IsScenario", AParam(true));
		Set("SafariFlag", AParam(TestSafari::FLAG_PHOTO_SCORES));
		Start();
		const auto text = [this](const char* line)
		{ return std::string(GuiSystem::GetText(*game->GetMessageHUD()->GetWidget()->FindNamedChild(line))); };
		CHECK(game->GetMessageHUD()->IsShown());
		CHECK(text("MessageLine4") == "Left " + std::to_string(count));
		game->OnUpdate(0.1f);
		CHECK(text("MessageLine1") == "Photos " + std::to_string(album.GetAccumulatedPhotoScores()));
		CHECK(text("MessageLine2") == "Penalty " + std::to_string(static_cast<int>(album.GetPenalty())));
		CHECK(text("MessageLine3") == "Needed " + std::to_string(700 - album.GetAccumulatedPhotoScores()));
		CHECK(text("MessageLine4") == "Left " + std::to_string(9 - count));
	}

	TEST_CASE_FIXTURE(SafariGame, "the camera looks down behind buildings")
	{
		Start();
		const float before = game->GetFollowCamera()->GetVertMaxLockAngle();
		game->OnUpdate(0.1f);
		const float after = game->GetFollowCamera()->GetVertMaxLockAngle();
		CHECK(after == doctest::Approx(before + (-0.4f - before) * 0.1f));
	}

	TEST_CASE_FIXTURE(SafariGame, "a car in a building is put next to it")
	{
		const APrimSphere ball(4.0f);
		AGeom shape(&ball, ATransform());
		shape.SetTranslate(TVector3(100.0f, 0.0f, 100.0f));
		jpog::test::WriteUnit(folder, "house.ini",
		                      "Unit { TClass = AnimatedBuilding; FootprintX = 1; FootprintY = 1; }\n"
		                      "Animations { Model = tower; }\nFlags { UnitFlags = 8232; }\n");
		AUnit* unit = units->CreateUnit("house", TVector3(100.0f, 0.0f, 100.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(unit);
		auto& building = static_cast<AnimatedBuilding&>(*unit);
		building.m_pShape = &shape;
		TVector3 position(100.0f, 0.0f, 100.0f);
		jeep->GetSteer().SetPosition(position);
		Start();
		// The first of the places nearest to it that are more than 12 away.
		CHECK(jeep->GetSteer().GetPosition().x == 88.0f);
		CHECK(jeep->GetSteer().GetPosition().z == 99.0f);

		// Quirk: nothing near the first edges of the map.
		position = TVector3(70.0f, 0.0f, 100.0f);
		shape.SetTranslate(position);
		building.GetSteer().SetPosition(position);
		jeep->GetSteer().SetPosition(position);
		game->OnDeactivate();
		game->OnActivate();
		CHECK(jeep->GetSteer().GetPosition().x == 70.0f);
	}
}

TEST_SUITE("AMiniBalloonState")
{
	TEST_CASE_FIXTURE(GamePark, "photos from above")
	{
		jpog::test::TestBalloon::m_sClass.InitialiseStatic();
		jpog::test::SkeletonOptions options;
		options.boneNames[1] = "Bone03";
		folder.Write("Data/Models/balloon.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(options)));
		jpog::test::WriteUnit(folder, "balloon.ini",
		                      "Unit { TClass = TestBalloon; }\nAnimations { Model = balloon; }\n"
		                      "Flags { UnitFlags = 134234120; }\n");
		AUnit* balloon = units->CreateUnit("balloon", TVector3(40.0f, -20.0f, 40.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(balloon);
		AParkManager::GetPhotoAlbum()->SetMaxPhotoCount(20);

		auto* game = new TestBalloonGame(balloon);
		GetState().TransferControl(game);
		CHECK(game->GetState() == TestBalloonGame::STATE_TAKE_PHOTO);
		CHECK_FALSE(game->GetMessageHUD()->IsShown());
		CHECK(GetCommand(2) == Commands::COMMAND_TAKE_PHOTO);
		const int count = AParkManager::GetPhotoAlbum()->PhotoCount();
		CHECK(game->ProcessCommand(Commands::COMMAND_TAKE_PHOTO, nullptr));
		CHECK(AParkManager::GetPhotoAlbum()->PhotoCount() == count + 1);

		// It hovers, so the ride is over.
		CHECK(static_cast<ABalloonSteer&>(balloon->GetSteer()).GetSteerState() !=
		      AHelicopterSteer::STATE_FLY_TO_WAYPOINT);
		CHECK(game->OnUpdate(0.1f));
		CHECK(GetState().IsA(ASelectState::m_sClass));
	}
}

TEST_SUITE("AMiniHuntingState")
{
	TEST_CASE_FIXTURE(GamePark, "nothing can be shot")
	{
		auto* game = new TestHunt(jeep);
		GetState().TransferControl(game);
		CHECK(game->OnUpdate(0.1f));
		CHECK_FALSE(
		    game->ShotTarget(&Create("steg", TVector3(50.0f, 0.0f, 30.0f)), TVector3::VEC_ZERO, TestHunt::SHOT_HEAD));
		game->ShowActualWeapons(true);
		CHECK(&GetState() == game);
	}
}
