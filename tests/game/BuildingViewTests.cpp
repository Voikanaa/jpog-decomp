// What the player sees from buildings: security cameras, turrets and viewing places. Expected values are worked out by
// hand.

#include "game/ABuildingCamState.h"
#include "game/ACameraManager.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AScopeCamera.h"
#include "game/ASecurityManager.h"
#include "game/ASelectState.h"
#include "game/ATurretComponent.h"
#include "game/ATurretControlState.h"
#include "game/MiniGamePark.h"
#include "game/TestVisibleUnit.h"
#include "toshi/kernel/math/TMath.h"

#include <doctest/doctest.h>
#include <string>

using Commands = AGUICommands;
using jpog::test::GamePark;
using Toshi::TInputInterface;
using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr int ARROW_KEYS = 0x20001; // our names
constexpr int MOUSE = 0x3000B;

class TestCameraView : public ASecurityCameraState
{
public:
	explicit TestCameraView(AUnit* unit) : ASecurityCameraState(unit) {}
	using AMiniGameState::GetScopeCamera;
	using AMiniGameState::GetState;
	using AMiniGameState::STATE_VIEW;
	using ASecurityCameraState::GetCameraComponent;
	using ASecurityCameraState::IsCameraViewState;
	using ASecurityCameraState::IsRecordIconOn;
	using ASecurityCameraState::SetCameraViewState;
	using ASecurityCameraState::VIEW_AUTOMATIC;
	using ASecurityCameraState::VIEW_PLAYER;
};

class TestTurretView : public ATurretControlState
{
public:
	explicit TestTurretView(AUnit* unit) : ATurretControlState(unit) {}
	using AMiniGameState::GetTimeLeftHud;
	using ASecurityCameraState::IsCameraViewState;
	using ASecurityCameraState::VIEW_PLAYER;
};

class TestBuildingView : public ABuildingCamState
{
public:
	explicit TestBuildingView(AUnit* unit) : ABuildingCamState(unit) {}
	using AMiniGameState::GetState;
	using AMiniGameState::STATE_CAMERA;
};

struct ViewPark : GamePark
{
	ViewPark()
	{
		AddConstants("TurretBaseFireBurstTime = 1; TurretBaseSilenceTime = 1; TurretTurnRate = 1; TurretRange = 20; "
		             "TurretMaxBullets = 2; TurretMagazineRefilTime = 5; TurretBasePitchLevel = 3; "
		             "TurretMinPitchLevel = 0.5; TurretMaxPitchLevel = 4; TurretScalePitch = 1; "
		             "VisNearCameraCheckPeriod = 5; VisSecBoostNearCamera = 0.125; ",
		             "MiniGameHuntStartTime = 60; ");
		TestVisibleUnit::m_sClass.InitialiseStatic();
		jpog::test::SkeletonOptions skeleton;
		skeleton.boneNames[1] = "D";
		skeleton.moreBones = {"bld_camera1", "bld_camera2", "bld_loc4"};
		skeleton.moreSequences = {"turret_up", "turret_dn", "turret_1", "turret_2"};
		folder.Write("Data/Models/lookout.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(skeleton)));
		for (const char* unit : {"camera", "turretg", "gunfire", "ainvbeac"})
			jpog::test::WriteUnit(folder, (std::string(unit) + ".ini").c_str(),
			                      "Unit { TClass = TestVisibleUnit; }\nAnimations { Model = lookout; }\n");
		jpog::test::ParkManagerAccess::SetSecurityManager(&security);
	}
	~ViewPark()
	{
		while (&GetState() != m_pState)
			GetState().RemoveSelf();
		units->DestroyAllUnits();
		jpog::test::ParkManagerAccess::SetSecurityManager(nullptr);
	}

	// At (90, 90).
	AnimatedBuilding& CreateBuilding(const std::string& component, const std::string& specific = "")
	{
		jpog::test::WriteUnit(folder, "lookout.ini",
		                      "Unit { TClass = AnimatedBuilding; FootprintX = 4; FootprintY = 2; }\n"
		                      "Animations { Model = lookout; }\nFlags { UnitFlags = 8232; }\n"
		                      "UnitSpecific { " +
		                          specific + "}\n" + component);
		auto* building = static_cast<AnimatedBuilding*>(
		    units->CreateUnit("lookout", TVector3(90.0f, 0.0f, 90.0f), TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(building != nullptr);
		building->SetVar(0, 1.0f); // health
		return *building;
	}
	static std::string GetComponent(const char* type)
	{
		return std::string("Building { NumComponents = 1; Component[0] { Type = ") + type +
		       "; LocatorName = D; FireFrameDelta = 2; GunDamage = 0.25; } }\n";
	}

	ASecurityManager security;
};

} // namespace

TEST_SUITE("ASecurityCameraState")
{
	TEST_CASE_FIXTURE(ViewPark, "looks where the camera does")
	{
		auto* view = new TestCameraView(&CreateBuilding(GetComponent("ASecurityCameraComponent")));
		REQUIRE(view->GetCameraComponent() != nullptr);
		GetState().TransferControl(view);
		CHECK(view->GetState() == TestCameraView::STATE_VIEW);
		CHECK(view->IsCameraViewState(TestCameraView::VIEW_AUTOMATIC));
		CHECK(GetCommand(0) == Commands::COMMAND_BACK);
		CHECK(GetCommand(2) == Commands::COMMAND_NONE);
		const Toshi::TVector2 wanted = view->GetCameraComponent()->CameraFacing();
		view->OnUpdate(0.1f);
		TVector3 facing;
		view->GetScopeCamera()->GetFacing(facing);
		CHECK(facing.x == doctest::Approx(wanted.x));
		CHECK(facing.z == doctest::Approx(wanted.y));
		CHECK_FALSE(view->IsRecordIconOn());

		// The filter is on each quarter of the screen.
		for (const char* quarter : {"0 0", "320 0", "0 240", "320 240"})
			CHECK(Paints("picture cfilter1 66ffffff " + std::string(quarter) + " 320 240 3 3 "));
		CHECK(Send(*view, ARROW_KEYS, TInputInterface::EVENT_AXIS_ABSOLUTE, 1.0f, 0.0f));
		CHECK(view->ProcessCommand(Commands::COMMAND_BACK, nullptr));
		CHECK(&GetState() != view);
	}
}

TEST_SUITE("ATurretControlState")
{
	TEST_CASE_FIXTURE(ViewPark, "the player has the gun")
	{
		AnimatedBuilding& building = CreateBuilding(GetComponent("ATurretComponent"));
		auto& turret = static_cast<ATurretComponent&>(*building.GetComponent(ATurretComponent::m_sClass));
		turret.SetState_UserControlled();
		auto* view = new TestTurretView(&building);
		GetState().TransferControl(view);
		CHECK(view->IsCameraViewState(TestTurretView::VIEW_PLAYER));
		CHECK(GetCommand(0) == Commands::COMMAND_BACK);
		CHECK(GetCommand(2) == Commands::COMMAND_SHOOT);
		CHECK(view->GetTimeLeftHud()->IsShown());
		CHECK_FALSE(turret.RaiseTurret()); // it already comes out
		CHECK(view->OnUpdate(0.5f));
		CHECK(Paints("fill 0 0 640 480 ff000000")); // not seen until it is out
		for (int i = 0; i < 10; ++i)
			view->OnUpdate(0.5f);
		CHECK(Paints("picture sniper_scope_zoom1 ffffffff 280 210 40 30 3 3 "));

		CHECK(Send(*view, MOUSE, TInputInterface::EVENT_AXIS_RELATIVE, 1.0f, 0.0f));
		CHECK(Send(*view, ARROW_KEYS, TInputInterface::EVENT_AXIS_ABSOLUTE, 1.0f, 0.0f));
		CHECK(view->ProcessCommand(Commands::COMMAND_TAC_MAP_ACTIVATE, nullptr)); // is ignored
		CHECK(&GetState() == view);
		CHECK(view->ProcessCommand(Commands::COMMAND_BACK, nullptr));
		CHECK(&GetState() != view);
	}
}

TEST_SUITE("ABuildingCamState")
{
	TEST_CASE_FIXTURE(ViewPark, "from one camera to the next")
	{
		AnimatedBuilding& building = CreateBuilding("", "NumCameraLocators = 2; CamAngleHoriz = 90; ");
		auto* view = new TestBuildingView(&building);
		GetState().TransferControl(view);
		CHECK(view->GetState() == TestBuildingView::STATE_CAMERA);
		CHECK(building.IsBuildingClosed());
		CHECK(GetCommand(0) == Commands::COMMAND_CLOSE);
		CHECK(GetCommand(2) == Commands::COMMAND_NEXT_CAMERA_ANGLE);
		const TVector3 first = ACameraManager::GetCameraManager()->GetActiveCamera()->GetPosition();
		CHECK(view->ProcessCommand(Commands::COMMAND_NEXT_CAMERA_ANGLE, nullptr));
		view->OnUpdate(0.1f);
		const TVector3 second = ACameraManager::GetCameraManager()->GetActiveCamera()->GetPosition();
		CHECK((second - first).Magnitude() == doctest::Approx(1.0f)); // the next bone
		CHECK(view->ProcessCommand(Commands::COMMAND_CLOSE, nullptr));
		CHECK_FALSE(building.IsBuildingClosed());
	}

	TEST_CASE_FIXTURE(ViewPark, "only one camera")
	{
		auto* view = new TestBuildingView(&CreateBuilding(""));
		GetState().TransferControl(view);
		CHECK(GetCommand(2) == Commands::COMMAND_NONE);
		CHECK(view->ProcessCommand(Commands::COMMAND_NEXT_CAMERA_ANGLE, nullptr));
		CHECK(&GetState() == view);
	}
}
