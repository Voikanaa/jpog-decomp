// The ranger's helicopter game. Expected values are worked out by hand.

#include "game/ACameraManager.h"
#include "game/ACommonBuildingComponent.h"
#include "game/ADiseaseManager.h"
#include "game/AMiniGameFollowCamera.h"
#include "game/AMiniRgrAttackState.h"
#include "game/AParam.h"
#include "game/APlayerInfo.h"
#include "game/AScopeCamera.h"
#include "game/AStartMenuState.h"
#include "game/Airfield.h"
#include "game/MiniGamePark.h"
#include "game/TestGameKernel.h"
#include "toshi/kernel/math/TMath.h"

#include <doctest/doctest.h>
#include <string>

using Commands = AGUICommands;
using Copter = AUnitHelicopterCommon;
using jpog::test::GamePark;
using jpog::test::GuiSystem;
using jpog::test::TestHelicopter;
using Toshi::TCString;
using Toshi::TInputInterface;
using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr int BUTTON_X = 0x1000F; // our names
constexpr int BUTTON_Y = 0x10010;
constexpr int ARROW_KEYS = 0x20001;
constexpr int SOUND_NOT_POSSIBLE = 0xB;

class TestRanger : public AMiniRgrAttackState
{
public:
	using AMiniGameState::GetMiniGameStatsHud;
	using AMiniGameState::GetRadarHud;
	using AMiniGameState::GetState;
	using AMiniGameState::GetTimeLeftHud;
	using AMiniGameState::GetWeapon;
	using AMiniGameState::SHOT_BODY;
	using AMiniGameState::SHOT_HEAD;
	using AMiniGameState::STATE_NONE;
	using AMiniGameState::STATE_SHOOT;
	using AMiniGameState::STATE_USER_DRIVE_VEHICLE;
	explicit TestRanger(AUnit* unit) : AMiniRgrAttackState(unit) {}
	using AMiniRgrAttackState::CalcTerrainIntersectDist;
	using AMiniRgrAttackState::CanShootUnit;
	using AMiniRgrAttackState::IsPossibleTarget;
	using AMiniRgrAttackState::IsValidTarget;
	using AMiniRgrAttackState::m_abEnabled;
	using AMiniRgrAttackState::m_eCameraPosition;
	using AMiniRgrAttackState::m_eMode;
	using AMiniRgrAttackState::m_oCameraPlayer;
	using AMiniRgrAttackState::SetMiniGameParam;
	using AMiniRgrAttackState::SetMode;
	using AMiniRgrAttackState::ShotTarget;
	using Mode = AMiniRgrAttackState::Mode;
	using enum AMiniRgrAttackState::Mode;
	using enum AMiniRgrAttackState::CameraPosition;
	using enum AMiniRgrAttackState::TargetFlags;

	bool IsCameraMoving() const { return m_oCameraPlayer.IsPlaying() || m_eCameraPosition == CAMERA_POS_MOVING; }
};

struct RangerGame : GamePark
{
	RangerGame()
	{
		LoadTexts({{"5153", "nobody"},
		           {"5201", "cannot land"},
		           {"5205", "blocked"},
		           {"5208", "too expensive"},
		           {"5214", "no lures"},
		           {"5217", "left"}});
		AddConstants("HelicopterTimeLandToIdle = 4; HelicopterTimeIdleToTakeoff = 2; HelicopterPitchAtIdle = 0.5; "
		             "HelicopterVolumeAtIdle = 0.25; RangerHeavyDutyBatteryMultiplier = 1.5; "
		             "HelicopterBadWeatherSpeedMultiplier = 0.5; HelicopterHotWeatherFuelUsageMultiplier = 2; "
		             "TimeForPassengerToDisembarkCopter = 1; MiniGameRangerPulseWait = 2; "
		             "MiniGameRangerPulseAngle = 60; MiniGameRangerPulseDist = 50; MiniGameFlyMouseSensitivity = .5; "
		             "RangerSubdueDinoTime = 30; RangerDecreaseRampageTime = 10; ",
		             "RangerDefaultItemCountLureHerb = 1; RangerDefaultItemCountLureCarn = 4; HerbDinoLureCost = 300; "
		             "CarnDinoLureCost = 400; ");
		TestHelicopter::m_sClass.InitialiseStatic();
		jpog::test::SkeletonOptions options;
		options.boneNames[0] = "h";
		options.boneNames[1] = "Bone03";
		options.moreBones = {"Point11", "point09", "Point20", "bld_camera1"};
		options.sequenceNames[0] = "rotor_lp";
		options.moreSequences = {"spcl_zoom", "spcl_zoom2", "spcl_zoom3"};
		const jpog::test::Bytes model = jpog::test::MakeModel(jpog::test::MakeSkeleton(options));
		folder.Write("Data/Models/copter.tmd", model);
		folder.Write("Data/Models/ring.tmd", model);
		jpog::test::WriteUnit(folder, "rgrcopt.ini",
		                      "Unit { TClass = TestHelicopter; }\nAnimations { Model = copter; }\n"
		                      "Flags { UnitFlags = 134234120; }\nTraits { Radius = 12.0; Speed = 30.0; }\n"
		                      "UnitSpecific { FuelTankSize = 180; MaxPassengers = 2; }\n");
		AUnit* unit = units->CreateUnit("rgrcopt", TVector3(100.0f, -20.0f, 100.0f), TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(unit);
		copter = static_cast<TestHelicopter*>(unit);
		copter->SetFuel(180.0f);
		game = new TestRanger(copter);
	}
	~RangerGame()
	{
		if (!isStarted)
			delete game;
	}

	void Start()
	{
		isStarted = true;
		GetState().TransferControl(game);
		Settle();
	}
	void Update(float time)
	{
		game->OnUpdate(time);
		jpog::test::DrawPicture(time);
	}
	// Until the camera is where the mode wants it.
	void Settle()
	{
		for (int i = 0; i < 100 && game->IsCameraMoving(); ++i)
			Update(0.1f);
		REQUIRE_FALSE(game->IsCameraMoving());
		Update(0.01f);
	}
	void Set(const char* name, const AParam& value, const AParam& second = AParam(0))
	{
		AParams arguments(3);
		AParams variables(0);
		arguments.SetParam(1, value);
		arguments.SetParam(2, second);
		game->SetMiniGameParam(TCString(name), arguments, variables);
	}
	void SetMode(TestRanger::Mode mode)
	{
		game->SetMode(mode, TestRanger::STATE_USER_DRIVE_VEHICLE, TestRanger::CAMERA_POS_OF_MODE);
		Settle();
		REQUIRE(game->m_eMode == mode);
	}
	bool Do(Commands::eSimJPCommandEnum command) { return game->ProcessCommand(command, nullptr); }
	static bool IsRefused() { return GetSound() == SOUND_NOT_POSSIBLE; }

	TestHelicopter* copter;
	TestRanger* game;
	bool isStarted = false;
};

} // namespace

TEST_SUITE("AMiniRgrAttackState")
{
	TEST_CASE_FIXTURE(RangerGame, "begins in flight")
	{
		Start();
		CHECK(game->m_eMode == TestRanger::MODE_FLY);
		CHECK(game->GetState() == TestRanger::STATE_USER_DRIVE_VEHICLE);
		CHECK(game->m_eCameraPosition == TestRanger::CAMERA_POS_BEHIND);
		CHECK(ACameraManager::GetCameraManager()->GetActiveCamera()->IsExactly(AMiniGameFollowCamera::m_sClass));
		CHECK(GetCommand(0) == Commands::COMMAND_BACK);
		CHECK(GetCommand(1) == Commands::COMMAND_LAND);
		CHECK_FALSE(game->m_abEnabled[TestRanger::MODE_RETIRE]);    // without the upgrade
		CHECK_FALSE(game->m_abEnabled[TestRanger::MODE_VACCINATE]); // without a vaccine
		CHECK(game->GetMiniGameStatsHud()->IsShown());
		CHECK(game->GetRadarHud()->IsShown());
	}

	TEST_CASE_FIXTURE(RangerGame, "what a mission allows")
	{
		Set("IsScenario", AParam(true));
		Set("SetModeEnable", AParam(static_cast<int>(TestRanger::MODE_MUSTER)), AParam(true));
		Set("SetModeEnable", AParam(99), AParam(true));
		Set("SetMiniGameExitEnable", AParam(false));
		Set("InitBulletLimit", AParam(7));
		Start();
		CHECK(copter->IsInfiniteFuel());
		CHECK(copter->GetDefaultItemCount(Copter::ITEM_SEDATIVE) == 7);
		CHECK(copter->GetDefaultItemCount(Copter::ITEM_HEALING) == 7);
		for (int mode = 0; mode < TestRanger::MODE_COUNT; ++mode)
			CHECK(game->m_abEnabled[mode] ==
			      (mode == TestRanger::MODE_BUSY || mode == TestRanger::MODE_FLY || mode == TestRanger::MODE_MUSTER));
		CHECK(GetCommand(0) == Commands::COMMAND_NONE);

		CHECK(Do(Commands::COMMAND_SHOOT_MODE)); // there is none
		CHECK(game->m_eMode == TestRanger::MODE_FLY);
		CHECK(Do(Commands::COMMAND_UTIL_MODE));
		CHECK(game->m_eMode == TestRanger::MODE_MUSTER);
		Settle();
		CHECK(Do(Commands::COMMAND_BACK));
		CHECK(game->m_eMode == TestRanger::MODE_FLY);
		Settle();
		CHECK(Do(Commands::COMMAND_CLOSE));
		CHECK(GetState().IsA(AStartMenuState::m_sClass));
	}

	TEST_CASE_FIXTURE(RangerGame, "from one mode to the next")
	{
		Start();
		CHECK(Do(Commands::COMMAND_UTIL_MODE));
		CHECK(game->IsCameraMoving());
		CHECK(game->GetState() == TestRanger::STATE_NONE); // until the camera is there
		CHECK(game->m_eMode == TestRanger::MODE_RESCUE);
		Settle();
		CHECK(game->GetState() == TestRanger::STATE_USER_DRIVE_VEHICLE);
		CHECK(game->m_eCameraPosition == TestRanger::CAMERA_POS_ABOVE);
		CHECK(GetCommand(0) == Commands::COMMAND_FLY_MODE);
		CHECK(GetCommand(2) == Commands::COMMAND_RESCUE_VISITOR);

		CHECK(Do(Commands::COMMAND_RGR_MODE_NEXT));
		CHECK(game->m_eMode == TestRanger::MODE_MUSTER);
		Update(0.01f);
		CHECK(GetCommand(2) == Commands::COMMAND_USE_MUSTER_AVOID_BEACON);
		CHECK(Do(Commands::COMMAND_RGR_MODE_PREV));
		CHECK(Send(*game, BUTTON_Y, TInputInterface::EVENT_BUTTON_DOWN));
		CHECK(Do(Commands::COMMAND_RGR_MODE_PREV));
		CHECK(Do(Commands::COMMAND_RGR_MODE_PREV));
		CHECK(game->m_eMode == TestRanger::MODE_LURE_CARNIVORE);
		CHECK(Do(Commands::COMMAND_RGR_MODE_DINO_LURE_HERB));
		CHECK(game->m_eMode == TestRanger::MODE_LURE_HERBIVORE);
		Do(Commands::COMMAND_RGR_MODE_SEDATE); // is of the other kind
		CHECK(game->m_eMode == TestRanger::MODE_LURE_HERBIVORE);
	}

	TEST_CASE_FIXTURE(RangerGame, "the keys")
	{
		Start();
		CHECK(Send(*game, ARROW_KEYS, TInputInterface::EVENT_AXIS_ABSOLUTE, 0.0f, 1.0f));
		SetMode(TestRanger::MODE_SEDATE);
		CHECK(Send(*game, ARROW_KEYS, TInputInterface::EVENT_AXIS_ABSOLUTE, 1.0f, 0.0f));
		CHECK(Send(*game, 0x3000B, TInputInterface::EVENT_AXIS_RELATIVE, 1.0f, 0.0f));
	}

	TEST_CASE_FIXTURE(RangerGame, "the scope")
	{
		Set("SetSedateFlags", AParam(static_cast<int>(TestRanger::TARGET_CARNIVORES)));
		Start();
		SetMode(TestRanger::MODE_SEDATE);
		CHECK(game->GetState() == TestRanger::STATE_SHOOT);
		CHECK(game->m_eCameraPosition == TestRanger::CAMERA_POS_SHOOTER);
		CHECK(ACameraManager::GetCameraManager()->GetActiveCamera()->IsExactly(AScopeCamera::m_sClass));
		CHECK(game->GetWeapon() == AShootingUnitComponent::WEAPON_TRANQUILISER);
		CHECK(copter->UserHasControl());
		CHECK(GetCommand(2) == Commands::COMMAND_SHOOT);
		CHECK(GetCommand(3) == Commands::COMMAND_ZOOM_IN);

		TestDinosaur& raptor = Create("raptor", TVector3(60.0f, 0.0f, 60.0f));
		TestDinosaur& steg = Create("steg", TVector3(70.0f, 0.0f, 60.0f));
		CHECK(game->IsValidTarget(&raptor));
		CHECK_FALSE(game->IsValidTarget(&steg));
		CHECK_FALSE(game->IsValidTarget(copter));
		CHECK_FALSE(game->IsValidTarget(nullptr));
		CHECK(game->IsPossibleTarget(&steg, TestRanger::MODE_COUNT)); // for another mode
		Update(0.01f);
		auto* target = game->GetRadarHud()->FindTarget(static_cast<int>(raptor.GetUID()));
		REQUIRE(target);
		CHECK(target->m_iOrder == 99);
		target = game->GetRadarHud()->FindTarget(static_cast<int>(steg.GetUID()));
		REQUIRE(target);
		CHECK(target->m_iOrder == 50);
		CHECK(game->ShotTarget(&raptor, TVector3::VEC_ZERO, TestRanger::SHOT_BODY));
		CHECK_FALSE(game->ShotTarget(copter, TVector3::VEC_ZERO, TestRanger::SHOT_BODY));
		raptor.HurtUnit(-1.0f, AUnit::UnitHurtType{}, nullptr);
		CHECK_FALSE(game->IsValidTarget(&raptor));
	}

	TEST_CASE_FIXTURE(RangerGame, "retiring dinosaurs")
	{
		Set("IsScenario", AParam(true));
		Set("SetModeEnable", AParam(static_cast<int>(TestRanger::MODE_RETIRE)), AParam(true));
		Set("SetRetireFlags",
		    AParam(static_cast<int>(TestRanger::TARGET_CARNIVORES | TestRanger::TARGET_HERBIVORES_TOO)));
		Start();
		SetMode(TestRanger::MODE_RETIRE);
		CHECK(game->GetWeapon() == AShootingUnitComponent::WEAPON_SNIPER_RIFLE);
		TestDinosaur& raptor = Create("raptor", TVector3(60.0f, 0.0f, 60.0f));
		TestDinosaur& steg = Create("steg", TVector3(70.0f, 0.0f, 60.0f));
		CHECK(game->IsValidTarget(&raptor));
		CHECK_FALSE(game->IsValidTarget(&steg));
		CHECK(game->CanShootUnit(&steg)); // but it isn't what the mission wants
		CHECK(game->ShotTarget(&raptor, TVector3::VEC_ZERO, TestRanger::SHOT_HEAD));
		CHECK(raptor.IsUnitDead());
	}

	TEST_CASE_FIXTURE(RangerGame, "lures")
	{
		Start();
		SetMode(TestRanger::MODE_LURE_HERBIVORE);
		copter->SetItemCount(Copter::ITEM_LURE_HERBIVORE, 0);
		CHECK(Do(Commands::COMMAND_DROP_LURE));
		CHECK(IsRefused());
		CHECK(copter->GetItemCount(Copter::ITEM_LURE_HERBIVORE) == 0);
		CHECK(game->m_eMode == TestRanger::MODE_LURE_HERBIVORE);

		copter->SetItemCount(Copter::ITEM_LURE_HERBIVORE, 1);
		CHECK(Do(Commands::COMMAND_DROP_LURE));
		if (game->m_eMode == TestRanger::MODE_BUSY) // the place is free
			CHECK(copter->GetItemCount(Copter::ITEM_LURE_HERBIVORE) == 0);
		else
			CHECK(copter->GetItemCount(Copter::ITEM_LURE_HERBIVORE) == 1);
	}

	TEST_CASE_FIXTURE(RangerGame, "nobody to rescue")
	{
		Start();
		SetMode(TestRanger::MODE_RESCUE);
		CHECK(Do(Commands::COMMAND_RESCUE_VISITOR));
		CHECK(IsRefused());
		CHECK(game->m_eMode == TestRanger::MODE_RESCUE);
	}

	TEST_CASE_FIXTURE(RangerGame, "landing")
	{
		Start();
		CHECK(Do(Commands::COMMAND_LAND)); // without a depot
		CHECK(IsRefused());
		CHECK(game->m_eMode == TestRanger::MODE_FLY);

		copter->SetDepot(depot);
		TVector3 pad;
		TVector3 facing;
		depot->GetHelipadPosition(pad, facing, 0);
		copter->GetSteer().SetPosition(TVector3(pad.x + 32.0f, pad.y, pad.z));
		CHECK(Do(Commands::COMMAND_LAND));
		CHECK(game->m_eMode == TestRanger::MODE_BUSY);
		Settle();
		CHECK(GetCommand(2) == Commands::COMMAND_TAKE_OFF);
		CHECK(game->GetRadarHud()->FindTarget(-2) != nullptr); // the depot
		Do(Commands::COMMAND_TAKE_OFF);
		CHECK(game->m_eMode == TestRanger::MODE_FLY);

		copter->GetSteer().SetPosition(TVector3(pad.x + 34.0f, pad.y, pad.z));
		CHECK(Do(Commands::COMMAND_LAND)); // too far
		CHECK(game->m_eMode == TestRanger::MODE_FLY);
	}

	TEST_CASE_FIXTURE(RangerGame, "the helicopter reports")
	{
		Start();
		SetMode(TestRanger::MODE_MUSTER);
		Copter::MiniGameEvent event{Copter::MINIGAME_CONTROL_LOST};
		copter->m_oMiniGameEmitter.Throw(&event);
		CHECK(game->m_eMode == TestRanger::MODE_BUSY);
		Settle();
		CHECK(game->m_eCameraPosition == TestRanger::CAMERA_POS_BEHIND);
	}

	TEST_CASE_FIXTURE(RangerGame, "driving dinosaurs away")
	{
		AParticleSystem particles; // without any effects
		Start();
		SetMode(TestRanger::MODE_MUSTER);
		const TVector3 place = copter->GetSteer().GetPosition();
		// The locator of the test's model looks along -x.
		TestDinosaur& ahead = Create("raptor", TVector3(place.x - 20.0f, 0.0f, place.z));
		TestDinosaur& behind = Create("steg", TVector3(place.x + 20.0f, 0.0f, place.z));
		copter->UpdateAesthetics(0.1f); // also puts the model there
		Update(0.5f);
		CHECK(Send(*game, BUTTON_X, TInputInterface::EVENT_BUTTON_DOWN));
		CHECK(ahead.HasMusterTarget());
		CHECK_FALSE(behind.HasMusterTarget());
	}

	TEST_CASE_FIXTURE(RangerGame, "the ground that the player aims at")
	{
		Start();
		// 20 above the ground and down at 45 degrees: it goes back and halves its steps when it is too far.
		const float half = std::sqrt(0.5f);
		const float distance =
		    game->CalcTerrainIntersectDist(TVector3(60.0f, -20.0f, 60.0f), TVector3(half, half, 0.0f), 50.0f, 0.0f);
		CHECK(distance == 28.125f); // 28.28 would be right
		CHECK(game->CalcTerrainIntersectDist(TVector3(60.0f, -20.0f, 60.0f), TVector3(1.0f, 0.0f, 0.0f), 20.0f, 0.0f) ==
		      -1.0f);
	}
}
