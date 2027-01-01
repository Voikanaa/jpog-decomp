// What the small games with the dinosaurs have in common. Expected values are worked out by hand.

#include "game/ACamera.h"
#include "game/ADinoAnalyserComponent.h"
#include "game/AFeatureInfo.h"
#include "game/AGUISystem.h"
#include "game/AGeom.h"
#include "game/ALocale.h"
#include "game/AMiniGameFollowCamera.h"
#include "game/AMiniGameState.h"
#include "game/AParam.h"
#include "game/APhotoAlbum.h"
#include "game/APlayerInfo.h"
#include "game/APrimShapes.h"
#include "game/AScopeCamera.h"
#include "game/ATarget.h"
#include "game/AUnitProxy.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTraits.h"
#include "game/AWallManager.h"
#include "game/JeepPark.h"
#include "game/ParkGui.h"
#include "game/WallPark.h"
#include "pguirenderer/PGUITRDisplayContext.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/TRenderInterface.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

using Commands = AGUICommands;
using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using jpog::test::JeepPark;
using jpog::test::Name;
using Toshi::TInputInterface;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;
using Unit = AShootingUnitComponent;

namespace
{

class TestMiniGame : public AMiniGameState
{
public:
	using AMiniGameState::AMiniGameState;

	using AMiniGameState::AddAllProxTargets;
	using AMiniGameState::AddProxUnitsToRadar;
	using AMiniGameState::AddTarget;
	using AMiniGameState::AddValidTargetsToRadar;
	using AMiniGameState::BonusScore;
	using AMiniGameState::BonusTime;
	using AMiniGameState::CanShootUnit;
	using AMiniGameState::ClearChamber;
	using AMiniGameState::EnableTargettingRectical;
	using AMiniGameState::FindNextNearestTarget;
	using AMiniGameState::FindNextTarget;
	using AMiniGameState::FindPrevNearestTarget;
	using AMiniGameState::FindPrevTarget;
	using AMiniGameState::GetBulletsLeftInMag;
	using AMiniGameState::GetBulletsPerMag;
	using AMiniGameState::GetCurrentTarget;
	using AMiniGameState::GetCurTime;
	using AMiniGameState::GetExtraBulletsLeft;
	using AMiniGameState::GetFollowCamera;
	using AMiniGameState::GetMessageHUD;
	using AMiniGameState::GetProxList;
	using AMiniGameState::GetRadarHud;
	using AMiniGameState::GetScopeCamera;
	using AMiniGameState::GetScopeZoomLevel;
	using AMiniGameState::GetScore;
	using AMiniGameState::GetShootAimUnit;
	using AMiniGameState::GetShotInfo;
	using AMiniGameState::GetState;
	using AMiniGameState::GetTimeLeft;
	using AMiniGameState::GetTotalBulletsLeft;
	using AMiniGameState::IsBulletLoaded;
	using AMiniGameState::IsCapturingPhoto;
	using AMiniGameState::IsHintMessageShowing;
	using AMiniGameState::IsScenario;
	using AMiniGameState::LoadNextRound;
	using AMiniGameState::NearestTarget;
	using AMiniGameState::NextVisibleTarget;
	using AMiniGameState::NumTargets;
	using AMiniGameState::PrevVisibleTarget;
	using AMiniGameState::RemoveTarget;
	using AMiniGameState::ScorePenalty;
	using AMiniGameState::SetCurrentTarget;
	using AMiniGameState::SetCurrTargetDrawDist;
	using AMiniGameState::SetExtraBulletsLeft;
	using AMiniGameState::SetProxRange;
	using AMiniGameState::SetScopeZoomLevel;
	using AMiniGameState::SetScopeZoomScale;
	using AMiniGameState::SetState;
	using AMiniGameState::SetTimeLeft;
	using AMiniGameState::SetWeapon;
	using AMiniGameState::ShootWeapon;
	using AMiniGameState::SHOT_BODY;
	using AMiniGameState::SHOT_HEAD;
	using AMiniGameState::SHOT_NOTHING;
	using AMiniGameState::ShotTarget;
	using AMiniGameState::ShowHintMessage;
	using AMiniGameState::STATE_CAMERA;
	using AMiniGameState::STATE_END_GAME;
	using AMiniGameState::STATE_NONE;
	using AMiniGameState::STATE_SHOOT;
	using AMiniGameState::STATE_TAKE_PHOTO;
	using AMiniGameState::STATE_USER_DRIVE_VEHICLE;
	using AMiniGameState::STATE_VIEW;
	using AMiniGameState::TakePhoto;
	using Target = AMiniGameState::Target;
	using AMiniGameState::TimePenalty;

	bool IsValidTarget(AUnit* unit) const override { return unit != m_pInvalid; }
	void Imp_UpdateTargets() override
	{
		if (m_bAddsAll)
			AddAllProxTargets();
	}

	AUnit* m_pInvalid = nullptr;
	bool m_bAddsAll = false;
};

std::string Picture(const char* name, int width, int height)
{
	return std::string(name) + "\tPictures\t0\t0\t" + std::to_string(width) + "\t" + std::to_string(height) +
	       "\t0\tfalse\tfalse\tfalse;\n";
}

std::string GetDialogs()
{
	const auto widget = [](const char* name) { return GuiSystem::Widget("PGUIDialog", name, "Label"); };
	std::string text = "[texturesections]\n" + Picture("blob_red", 8, 8) + Picture("blob_blue", 8, 8) +
	                   Picture("radar_north", 6, 6) + Picture("hunt_target", 10, 10) + Picture("Scope", 20, 10);
	for (const char* side : {"Left", "Right", "Up", "Down"})
	{
		text += Picture(("ScopeMarkerBig_" + std::string(side)).c_str(), 12, 8);
		text += Picture(("ScopeMarkerSmall_" + std::string(side)).c_str(), 6, 4);
	}
	for (const char* side : {"up", "right", "down", "left"})
		text += Picture(("target_arrow_" + std::string(side)).c_str(), 16, 8);
	for (const char* number : {"1", "2", "3", "4"})
	{
		text += Picture(("sniper_scope_zoom" + std::string(number)).c_str(), 40, 30);
		text += Picture(("sniper_scope_blackout_corner" + std::string(number)).c_str(), 20, 10);
		text += Picture(("CMask_Center" + std::string(number)).c_str(), 50, 50);
		text += Picture(("CMask_Corner" + std::string(number)).c_str(), 40, 24);
	}
	for (const char* number : {"1", "2"})
	{
		text += Picture(("CMask_VerticalEdge" + std::string(number)).c_str(), 5, 30);
		text += Picture(("CMask_HorizontalEdge" + std::string(number)).c_str(), 30, 7);
	}
	text += "\n[font]\ntype = TGUIFont;\nname = Jungle14;\nheight = 12;\nspacing = 1;\n\n" +
	        GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Dialog("ScoreHUD") + widget("Score") +
	        GuiSystem::Dialog("RadarHUD") + widget("PreRadarImg") + widget("Radar") + widget("PostRadarImg") +
	        GuiSystem::Dialog("TimeLeftHUD") + widget("TimeLeft") + GuiSystem::Dialog("MiniGameMouseContextHUD") +
	        widget("LeftButtonContext") + widget("RightButtonContext") + GuiSystem::Dialog("MiniGameMsgHUD") +
	        widget("MessageLine1") + widget("MessageLine2") + widget("MessageLine3") + widget("MessageLine4") +
	        GuiSystem::Dialog("MiniGameStatsHUD");
	for (const char* name :
	     {"FuelIcon", "HealthIcon", "TargetPanel", "TargetCountIcon", "TargetCount", "VisitorPanel", "VisitorCountIcon",
	      "VisitorCount", "ItemCountPanel", "ItemCountIcon", "ItemCount", "ItemMaxCount"})
		text += widget(name);
	return text + GuiSystem::Widget("PGUISliderBar", "FuelSlider", "Slider") +
	       GuiSystem::Widget("PGUISliderBar", "HealthSlider", "Slider");
}

// The player is in the car at (30, 0, 30).
struct Fixture : jpog::test::ParkGui<JeepPark>
{
	Fixture() : ParkGui(GetDialogs(), {})
	{
		REQUIRE(m_oGui.m_oLastError == "");
		AddConstants("MiniGameScopeMouseXMult = 2; MiniGameScopeMouseYMult = 3; MiniGameScopeStickXMult = 4; "
		             "MiniGameScopeStickYMult = 5; MiniGameScopeZoomedXMult = .5; MiniGameScopeZoomedYMult = .25; "
		             "MiniGameMaxReticalTime = 2; TargetRecticalZoomTime = 1; MiniGameShotMissedFreqVO = 1000; ",
		             "MiniGameMinReticalPtDistX = 60; MiniGameMaxReticalPtDistX = 100; "
		             "MiniGameMinReticalPtDistY = 40; MiniGameMaxReticalPtDistY = 80; "
		             "MiniGameMinReticalPtDistX_Zoomed = 100; MiniGameMaxReticalPtDistX_Zoomed = 200; "
		             "MiniGameMinReticalPtDistY_Zoomed = 100; MiniGameMaxReticalPtDistY_Zoomed = 200; ");
		g_oStates.renderer = Toshi::TRenderInterface::GetRenderer(); // for the arrow
		game = new TestMiniGame(jeep);
		// Dinosaurs are hit around this bone.
		jpog::test::SkeletonOptions options;
		options.boneNames[1] = "Center";
		options.sequenceNames[0] = "idle_brth_lp";
		options.sequenceNames[1] = "walk_lp";
		folder.Write("Data/Models/raptor.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(options)));
		jpog::test::WriteWallUnits(folder);
		for (const Toshi::TCString& name : AWallManager::sm_aszWallNames)
			folder.Write(("Data/Models/" + std::string(name.GetString(0)) + ".tmd").c_str(),
			             jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		walls = std::make_unique<AWallManager>();
		jpog::test::ParkManagerAccess::SetWallManager(walls.get());
		REQUIRE(walls->Create());
		jpog::test::g_pTarget = &aim;
		aim.SetTargetPoint(TVector3(100.0f, 0.0f, 100.0f));
	}
	~Fixture()
	{
		if (!isStarted)
			delete game;
		while (&GetState() != m_pState)
			GetState().RemoveSelf();
		jpog::test::g_pTarget = nullptr;
		units->DestroyAllUnits();
		walls->Destroy();
		jpog::test::ParkManagerAccess::SetWallManager(nullptr);
	}

	TestMiniGame& Start()
	{
		isStarted = true;
		GetState().TransferControl(game);
		return *game;
	}
	static TManagedPtr<AUnitProxy> Proxy(AUnit& unit) { return jpog::GetUnitProxy(unit); }
	bool Send(int doodad, TInputInterface::EventType type, float x = 0.0f, float y = 0.0f)
	{
		const TInputInterface::InputEvent event(&device, doodad, type, x, y);
		return game->ProcessInput(&event, &m_pStates->m_oKeys.m_oMap);
	}
	bool Paints(const std::string& line)
	{
		const std::string log = m_oGui.Paint(0.0f);
		const bool isThere = log.find(" " + line) != std::string::npos;
		if (!isThere)
			MESSAGE(log);
		return isThere;
	}

	TestMiniGame* game;
	bool isStarted = false;
	jpog::test::TestController device;
	ATarget aim;
	std::unique_ptr<AWallManager> walls; // without any walls
};

} // namespace

TEST_SUITE("AMiniGameState")
{
	TEST_CASE_FIXTURE(Fixture, "the vehicle is the one of the player")
	{
		CHECK(game->GetOwner() == jeep);
		CHECK(game->GetVehicle() == jeep);
		CHECK_FALSE(game->IsShooting());
		CHECK_FALSE(game->IsTakingPhoto());
		const TestMiniGame other(nullptr);
		CHECK(other.GetOwner() == nullptr);
	}

	TEST_CASE_FIXTURE(Fixture, "a mission can make it a scenario")
	{
		AParams arguments(2);
		AParams variables(0);
		arguments.SetParam(1, AParam(true));
		CHECK_FALSE(game->IsScenario());
		CHECK_FALSE(game->SetMiniGameParam(Toshi::TCString("Other"), arguments, variables).GetBool());
		CHECK_FALSE(game->IsScenario());
		CHECK(game->SetMiniGameParam(Toshi::TCString("isscenario"), arguments, variables).GetBool());
		CHECK(game->IsScenario());
	}

	TEST_CASE_FIXTURE(Fixture, "score and time")
	{
		game->BonusScore(50);
		game->ScorePenalty(80);
		CHECK(game->GetScore() == -30);
		CHECK(game->GetTimeLeft() == 0.0f);
		game->SetTimeLeft(20.0f);
		CHECK(game->GetTimeLeft() == doctest::Approx(20.0f));
		game->BonusTime(5.0f);
		CHECK(game->GetTimeLeft() == doctest::Approx(25.0f));
		game->TimePenalty(40.0f);
		CHECK(game->GetTimeLeft() == 0.0f);
	}

	TEST_CASE_FIXTURE(Fixture, "the bullets of a weapon")
	{
		game->SetWeapon(Unit::WEAPON_HUNTING_RIFLE);
		CHECK(game->GetBulletsPerMag() == 7);
		CHECK_FALSE(game->IsBulletLoaded());
		CHECK_FALSE(game->ShootWeapon());

		// One goes directly into the rifle.
		game->SetExtraBulletsLeft(10);
		game->LoadNextRound();
		CHECK(game->IsBulletLoaded());
		CHECK(game->GetBulletsLeftInMag() == 7);
		CHECK(game->GetExtraBulletsLeft() == 2);
		CHECK(game->GetTotalBulletsLeft() == 10);
		game->LoadNextRound();
		CHECK(game->GetTotalBulletsLeft() == 10);

		for (int i = 0; i < 8; ++i)
		{
			CHECK(game->ShootWeapon());
			CHECK_FALSE(game->IsBulletLoaded());
			game->LoadNextRound();
			CHECK(game->IsBulletLoaded());
		}
		CHECK(game->GetBulletsLeftInMag() == 1);
		CHECK(game->GetExtraBulletsLeft() == 0);
		game->ClearChamber(Unit::WEAPON_HUNTING_RIFLE);
		CHECK_FALSE(game->IsBulletLoaded());
		CHECK(game->GetExtraBulletsLeft() == 1);

		// Without an end
		game->SetWeapon(Unit::WEAPON_TAZER);
		game->LoadNextRound();
		CHECK(game->IsBulletLoaded());
		CHECK(game->GetBulletsLeftInMag() == 0);
		CHECK(game->GetExtraBulletsLeft() == -1);
		CHECK(game->GetTotalBulletsLeft(Unit::WEAPON_HUNTING_RIFLE) == 2);
	}

	TEST_CASE_FIXTURE(Fixture, "only dinosaurs can be hurt")
	{
		TestDinosaur& steg = Create("steg", TVector3(40.0f, 0.0f, 30.0f));
		CHECK_FALSE(game->ShotTarget(jeep, TVector3::VEC_ZERO, TestMiniGame::SHOT_BODY));
		CHECK(game->ShotTarget(&steg, TVector3::VEC_ZERO, TestMiniGame::SHOT_BODY));
		CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) < 1.0f);
	}

	TEST_CASE_FIXTURE(Fixture, "shooting at what the player aims at")
	{
		TestDinosaur& steg = Create("steg", TVector3(50.0f, 0.0f, 30.0f));
		const APrimSphere ball(1.0f);
		AGeom head(&ball, ATransform());
		head.SetTranslate(TVector3(50.0f, -1.0f, 30.0f));
		head.SetName(Name("Head"));
		steg.m_pShape = &head;
		steg.m_afTraits[TRAIT_COLLISION_RADIUS] = 3.0f;
		Start();
		game->SetWeapon(Unit::WEAPON_HUNTING_RIFLE);
		game->SetState(TestMiniGame::STATE_SHOOT);
		game->OnUpdate(0.1f);
		CHECK(game->GetShootAimUnit() == nullptr);
		aim.SetTargetRay(TVector3(20.0f, -1.0f, 30.0f), TVector3(1.0f, 0.0f, 0.0f));
		game->OnUpdate(0.1f);
		CHECK(game->GetShootAimUnit() == &steg); // not the car
		CHECK(AParkManager::GetUnitSelection()->GetSelectedUnit() == &steg);
		TVector3 position;
		CHECK(game->GetShotInfo(position) == TestMiniGame::SHOT_HEAD);
		CHECK(position.x == doctest::Approx(49.0f));
		head.SetName(Name("Tail2"));
		game->OnUpdate(0.1f);
		CHECK(game->GetShotInfo(position) == TestMiniGame::SHOT_BODY);
		const float health = steg.GetVar(AActiveUnit::VAR_HEALTH);
		CHECK(game->ShootWeapon());
		CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) < health);
		aim.SetTargetRay(TVector3(20.0f, -50.0f, 30.0f), TVector3(1.0f, 0.0f, 0.0f));
		game->OnUpdate(0.1f);
		CHECK(game->GetShootAimUnit() == nullptr);
		CHECK(AParkManager::GetUnitSelection()->GetSelectedUnit() == nullptr);
	}

	TEST_CASE_FIXTURE(Fixture, "targets by their distance")
	{
		TestDinosaur& steg = Create("steg", TVector3(50.0f, 0.0f, 30.0f));
		TestDinosaur& trex = Create("trex", TVector3(30.0f, 0.0f, 40.0f));
		TestDinosaur& raptor = Create("raptor", TVector3(70.0f, 0.0f, 30.0f));
		CHECK(game->NumTargets() == 0);
		CHECK(game->NearestTarget() == nullptr);
		CHECK(game->FindNextTarget(nullptr) == nullptr);
		CHECK(game->FindNextNearestTarget(nullptr) == nullptr);
		auto* first = game->AddTarget(&steg);
		auto* second = game->AddTarget(&trex);
		auto* third = game->AddTarget(Proxy(raptor));
		REQUIRE(third != nullptr);
		CHECK(game->AddTarget(&steg) == first);
		CHECK(game->NumTargets() == 3);
		CHECK(first->m_eColour == TestMiniGame::Target::COLOUR_HERBIVORE);
		CHECK(second->m_eColour == TestMiniGame::Target::COLOUR_CARNIVORE);

		CHECK(game->FindNextTarget(nullptr) == first);
		CHECK(game->FindNextTarget(first) == second);
		CHECK(game->FindNextTarget(third) == first);
		CHECK(game->FindPrevTarget(nullptr) == third);
		CHECK(game->FindPrevTarget(first) == third);
		CHECK(game->FindPrevTarget(third) == second);

		CHECK(game->NearestTarget() == second);
		CHECK(game->FindNextNearestTarget(nullptr) == second);
		CHECK(game->FindNextNearestTarget(third) == first);
		CHECK(game->FindNextNearestTarget(second) == third);
		CHECK(game->FindPrevNearestTarget(second) == first);
		CHECK(game->FindPrevNearestTarget(first) == third);
		CHECK(game->FindPrevNearestTarget(third) == second);

		// By what is marked on the screen
		CHECK(game->NextVisibleTarget(first) == first);
		third->m_eMark = TestMiniGame::Target::MARK_SHOWN;
		second->m_eMark = TestMiniGame::Target::MARK_FADES_OUT;
		CHECK(game->NextVisibleTarget(first) == third);
		CHECK(game->PrevVisibleTarget(third) == second);

		game->m_pInvalid = &trex;
		CHECK(game->AddTarget(&trex) == nullptr);
		CHECK_FALSE(game->CanShootUnit(&trex));
	}

	TEST_CASE_FIXTURE(Fixture, "a target stays as long as it is added")
	{
		TestDinosaur& steg = Create("steg", TVector3(50.0f, 0.0f, 30.0f));
		TestDinosaur& trex = Create("trex", TVector3(30.0f, 0.0f, 40.0f));
		Create("raptor", TVector3(120.0f, 0.0f, 120.0f));
		game->SetProxRange(40.0f);
		game->m_bAddsAll = true;
		Start();
		game->OnUpdate(0.1f);
		const int count = game->NumTargets();
		CHECK(count >= 3); // and the car, but not the raptor
		game->SetCurrentTarget(Proxy(steg));
		REQUIRE(game->GetCurrentTarget() != nullptr);
		CHECK(game->GetCurrentTarget()->m_pUnit->GetUnit() == &steg);
		CHECK(game->GetCurrentTarget()->m_bCurrent);

		game->m_bAddsAll = false;
		game->OnUpdate(0.1f);
		CHECK(game->NumTargets() == 1); // the current one is added each time
		game->SetCurrentTarget(game->AddTarget(&trex));
		CHECK(game->GetCurrentTarget()->m_pUnit->GetUnit() == &trex);
		game->OnUpdate(0.1f);
		CHECK(game->NumTargets() == 1);
		game->SetCurrentTarget(static_cast<TestMiniGame::Target*>(nullptr));
		CHECK(game->GetCurrentTarget() == nullptr);
		game->OnUpdate(0.1f);
		CHECK(game->NumTargets() == 0);

		game->AddProxUnitsToRadar();
		CHECK(game->GetRadarHud()->FindTarget(static_cast<int>(steg.GetUID())) != nullptr);
		CHECK(game->GetRadarHud()->FindTarget(static_cast<int>(jeep->GetUID())) == nullptr);
		game->SetCurrentTarget(Proxy(steg));
		game->AddValidTargetsToRadar();
		CHECK(game->GetRadarHud()
		          ->FindTarget(static_cast<int>(steg.GetUID()))
		          ->HasFlags(ARadarHudElement::Target::FLAG_SELECTED));
		game->RemoveTarget(Proxy(steg));
		game->SetCurrentTarget(static_cast<TestMiniGame::Target*>(nullptr));
		CHECK(game->NumTargets() == 1);
		game->OnUpdate(0.1f);
		CHECK(game->NumTargets() == 0);
	}

	TEST_CASE_FIXTURE(Fixture, "the player can't open some dialogs and save the game")
	{
		AFeatureInfo& features = jpog::test::g_oFeatures;
		features.SetFeatureAllowed(Name("SaveGame"), true);
		features.SetFeatureAllowed(Name("Mail"), false);
		features.SetFeatureAllowed(Name("Build"), true);
		Start();
		CHECK_FALSE(features.IsFeatureAllowed(Name("SaveGame")));
		CHECK_FALSE(features.IsFeatureAllowed(Name("Build")));
		CHECK_FALSE(g_oStates.isPointerVisible);
		CHECK(g_oStates.renderObjects.size() == 1); // the arrow
		CHECK(GetButton(AGUIGameHUD::CONTEXT_BUTTON_1) == Commands::COMMAND_BACK);
		CHECK(GetState().ProcessCommand(Commands::COMMAND_OK, nullptr));
		CHECK(&GetState() == game);
		Do(Commands::COMMAND_BACK);
		CHECK(&GetState() == m_pState);
		CHECK(features.IsFeatureAllowed(Name("SaveGame")));
		CHECK(features.IsFeatureAllowed(Name("Build")));
		CHECK_FALSE(features.IsFeatureAllowed(Name("Mail")));
		CHECK(g_oStates.isPointerVisible);
		CHECK(g_oStates.renderObjects.empty());
		features.SetFeatureAllowed(Name("Mail"), true);
	}

	TEST_CASE_FIXTURE(Fixture, "each thing the player does has a camera")
	{
		Start();
		game->SetWeapon(Unit::WEAPON_SNIPER_RIFLE);
		game->SetState(TestMiniGame::STATE_SHOOT);
		CHECK(game->IsShooting());
		CHECK(g_oStates.isAimingWithCamera);
		CHECK(game->GetScopeCamera() != nullptr);
		jeep->Steer().SetUserControlled(true);
		game->SetState(TestMiniGame::STATE_USER_DRIVE_VEHICLE);
		CHECK_FALSE(g_oStates.isAimingWithCamera);
		CHECK(game->GetScopeCamera() == nullptr);
		CHECK(game->GetFollowCamera() != nullptr);
		CHECK(jeep->UserHasControl());
		game->SetState(TestMiniGame::STATE_TAKE_PHOTO);
		CHECK_FALSE(jeep->Steer().IsFlagSet(ASafariSteer::FLAG_USER_MAY_CONTROL));
		CHECK(game->IsTakingPhoto());
		CHECK(game->GetScopeCamera() != nullptr);
		game->SetState(TestMiniGame::STATE_END_GAME);
		CHECK(game->GetFollowCamera() != nullptr);
		game->SetState(TestMiniGame::STATE_VIEW);
		CHECK(game->GetState() == TestMiniGame::STATE_NONE);
	}

	TEST_CASE_FIXTURE(Fixture, "the zoom of the scope")
	{
		Start();
		game->SetState(TestMiniGame::STATE_CAMERA);
		AScopeCamera& camera = *game->GetScopeCamera();
		CHECK(camera.GetFieldOfView() == ACamera::DEFAULT_FIELDOFVIEW);
		Do(Commands::COMMAND_ZOOM_OUT);
		game->OnUpdate(0.125f);
		CHECK(game->GetScopeZoomLevel() == 0.0f);
		Do(Commands::COMMAND_ZOOM_IN); // four times as fast as the time
		game->OnUpdate(0.125f);
		CHECK(game->GetScopeZoomLevel() == 0.5f);
		CHECK(camera.GetFieldOfView() == ACamera::DEFAULT_FIELDOFVIEW / 1.5f);
		game->OnUpdate(0.125f);
		CHECK(game->GetScopeZoomLevel() == 1.0f);
		CHECK(camera.GetFieldOfView() == ACamera::DEFAULT_FIELDOFVIEW / 2.0f);
		game->SetScopeZoomScale(0.5f);
		game->SetScopeZoomLevel(0.0f, false, false);
		CHECK(camera.GetFieldOfView() == ACamera::DEFAULT_FIELDOFVIEW / 2.0f);
		Do(Commands::COMMAND_ZOOM_TOGGLE);
		game->OnUpdate(1.0f);
		CHECK(game->GetScopeZoomLevel() == 1.0f);
	}

	TEST_CASE_FIXTURE(Fixture, "the input depends on what the player does")
	{
		constexpr auto DOWN = TInputInterface::EVENT_BUTTON_DOWN;
		constexpr auto UP = TInputInterface::EVENT_BUTTON_UP;
		constexpr auto REPEAT = TInputInterface::EVENT_BUTTON_REPEAT;
		constexpr auto ABSOLUTE = TInputInterface::EVENT_AXIS_ABSOLUTE;
		constexpr int BUTTON_A = 0x1000D;
		constexpr int BUTTON_B = 0x1000E;
		constexpr int LEFT_STICK = 0x10019;
		constexpr int RIGHT_STICK = 0x1001A;
		constexpr int WHEEL_FORWARD = 0x30009;
		constexpr int MOUSE_MOVE = 0x3000B;
		Start();
		CHECK_FALSE(Send(BUTTON_A, DOWN));
		game->SetState(TestMiniGame::STATE_SHOOT);
		CHECK(Send(BUTTON_A, DOWN));
		CHECK(Send(BUTTON_B, REPEAT));
		CHECK(Send(LEFT_STICK, ABSOLUTE, 0.5f, 0.5f));
		CHECK(Send(MOUSE_MOVE, TInputInterface::EVENT_AXIS_RELATIVE, 5.0f, 5.0f));
		CHECK_FALSE(Send(WHEEL_FORWARD, DOWN));
		PassFrame();
		game->SetState(TestMiniGame::STATE_CAMERA);
		CHECK(Send(WHEEL_FORWARD, DOWN));
		CHECK(game->GetScopeZoomLevel() > 0.0f);
		CHECK_FALSE(Send(WHEEL_FORWARD, REPEAT));
		const float level = game->GetScopeZoomLevel();
		CHECK(Send(RIGHT_STICK, ABSOLUTE, 0.0f, 0.5f)); // back
		CHECK(game->GetScopeZoomLevel() < level);
		game->SetState(TestMiniGame::STATE_TAKE_PHOTO);
		CHECK(Send(0x10010, DOWN)); // more info
		CHECK(Send(0x10010, UP));
		game->SetState(TestMiniGame::STATE_USER_DRIVE_VEHICLE);
		CHECK(Send(LEFT_STICK, ABSOLUTE, 0.5f, 0.5f));
		CHECK(Send(BUTTON_B, DOWN));
		CHECK_FALSE(Send(MOUSE_MOVE, TInputInterface::EVENT_AXIS_RELATIVE, 5.0f, 5.0f));
	}

	TEST_CASE_FIXTURE(Fixture, "a hint stays for a while")
	{
		Start();
		game->ShowHintMessage(ALocale::FormatTags(0), -1.0f);
		CHECK(game->IsHintMessageShowing());
		game->OnUpdate(3.0f);
		CHECK(game->IsHintMessageShowing());
		game->OnUpdate(1.5f);
		CHECK_FALSE(game->IsHintMessageShowing());
	}

	TEST_CASE_FIXTURE(Fixture, "a photo")
	{
		APhotoAlbum& album = *AParkManager::GetPhotoAlbum();
		album.SetMaxPhotoCount(3);
		album.SetEnablePhotoAlbumDialog(true);
		const int count = album.PhotoCount();
		Create("steg", TVector3(30.0f, 0.0f, 45.0f));
		Start();
		game->SetState(TestMiniGame::STATE_TAKE_PHOTO);
		CHECK_FALSE(game->IsCapturingPhoto());
		const int money = AParkManager::GetPlayerInfo()->GetPlayerMoney();
		game->TakePhoto();
		CHECK(game->IsCapturingPhoto());
		CHECK(album.PhotoCount() == count + 1);
		CHECK(g_oStates.captureRequests == 1);
		int photo = album.PhotoCount();
		CHECK(AParkManager::GetPlayerInfo()->GetPlayerMoney() - money == static_cast<int>(album.GetPhotoCost(photo)));
		game->TakePhoto(); // not during the flash
		CHECK(album.PhotoCount() == count + 1);

		// The picture can't be taken.
		game->OnUpdate(0.25f);
		CHECK(album.IsPhotoAlbumDialogEnabled());
		g_oStates.captureState = 2;
		game->OnUpdate(0.25f);
		CHECK_FALSE(album.IsPhotoAlbumDialogEnabled());
		CHECK(g_oStates.captureFrees == 1);
		CHECK(game->IsCapturingPhoto());
		game->OnUpdate(0.75f);
		CHECK_FALSE(game->IsCapturingPhoto());

		// The text goes away to the right.
		game->TakePhoto();
		CHECK(g_oStates.captureRequests == 1);
	}

	TEST_CASE_FIXTURE(Fixture, "the scope")
	{
		Start();
		game->EnableTargettingRectical(false);
		game->SetWeapon(Unit::WEAPON_SNIPER_RIFLE);
		game->SetState(TestMiniGame::STATE_SHOOT);
		PGUITRDisplayContext& context = *GetSystem().GetDisplayContext();
		context.SetScaleX(2.0f);
		context.SetScaleY(0.5f);
		// The cursor is in the middle of 800x600.
		CHECK(game->GetScopeCamera()->GetAimCursorInScreenCoords().IsEqual(TVector2(400.0f, 300.0f)));
		CHECK(Paints("picture Scope ffffffff 390 295 20 10 1 1 "));
		CHECK(Paints("picture ScopeMarkerSmall_Left ffffffff 370 298 6 4 1 1 "));
		CHECK(Paints("picture ScopeMarkerSmall_Right ffffffff 424 298 6 4 1 1 "));
		CHECK(Paints("picture ScopeMarkerSmall_Up ffffffff 397 270 6 4 1 1 "));
		CHECK(Paints("picture ScopeMarkerSmall_Down ffffffff 397 306 6 4 1 1 "));

		game->SetScopeZoomLevel(1.0f, false, false);
		CHECK(Paints("picture sniper_scope_zoom1 c3ffffff 320 285 80 15 3 3 "));
		CHECK(Paints("picture sniper_scope_zoom4 c3ffffff 400 300 80 15 3 3 "));
		CHECK(Paints("picture sniper_scope_blackout_corner1 c3ffffff 260 283 140 17 3 3 "));
		CHECK(Paints("picture sniper_scope_blackout_corner4 c3ffffff 400 300 140 17 3 3 "));
		CHECK(Paints("fill 0 0 180 480 c3000000"));
		CHECK(Paints("fill 460 0 640 480 c3000000"));
		CHECK(Paints("fill 180 0 460 223 c3000000"));
		CHECK(Paints("fill 180 257 460 480 c3000000"));
		CHECK(Paints("picture ScopeMarkerBig_Left ffffffff 350 296 12 8 1 1 "));
		CHECK(Paints("picture ScopeMarkerBig_Down ffffffff 394 342 12 8 1 1 "));
	}

	TEST_CASE_FIXTURE(Fixture, "the frame of a photo")
	{
		Start();
		game->EnableTargettingRectical(false);
		game->SetState(TestMiniGame::STATE_TAKE_PHOTO);
		CHECK(Paints("picture CMask_Center1 ffffffff 280 222 40 18 3 3 "));
		CHECK(Paints("picture CMask_Center2 ffffffff 320 222 40 18 3 3 "));
		CHECK(Paints("picture CMask_Center3 ffffffff 320 240 40 18 3 3 "));
		CHECK(Paints("picture CMask_Center4 ffffffff 280 240 40 18 3 3 "));
		CHECK(Paints("picture CMask_Corner1 ffffffff 0 0 40 24 3 3 "));
		CHECK(Paints("picture CMask_Corner4 ffffffff 600 456 40 24 3 3 "));
		CHECK(Paints("picture CMask_VerticalEdge1 ffffffff 0 24 5 432 3 3 "));
		CHECK(Paints("picture CMask_VerticalEdge2 ffffffff 635 24 5 432 3 3 "));
		CHECK(Paints("picture CMask_HorizontalEdge1 ffffffff 40 0 560 7 3 3 "));
		CHECK(Paints("picture CMask_HorizontalEdge2 ffffffff 40 473 560 7 3 3 "));
		CHECK(Paints("fill 0 0 640 480 00ffffff"));
	}

	TEST_CASE_FIXTURE(Fixture, "marks around the targets")
	{
		TestDinosaur& steg = Create("steg", TVector3(50.0f, 20.0f, 30.0f)); // at (500, 200)
		Start();
		auto* target = game->AddTarget(&steg);
		m_oGui.Paint(0.0f);
		CHECK(target->m_eMark == TestMiniGame::Target::MARK_FADES_IN);
		target->m_eMark = TestMiniGame::Target::MARK_SHOWN;
		CHECK(Paints("picture hunt_target c887f162 480 180 40 40 3 3 "));
		game->SetCurrentTarget(target);
		CHECK(Paints("picture hunt_target ffff0000 460 160 80 80 3 3 "));
		game->SetCurrTargetDrawDist(10.0f); // too far
		m_oGui.Paint(0.0f);
		CHECK(target->m_eMark == TestMiniGame::Target::MARK_FADES_OUT);
	}

	TEST_CASE_FIXTURE(Fixture, "the game fades in")
	{
		game->EnableFadeIn();
		Start();
		CHECK(Paints("fill 0 0 640 480 ff000000"));
	}
}
