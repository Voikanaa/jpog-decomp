#include "game/JeepPark.h"

#include "game/APrim.h"
#include "game/AStationarySteer.h"
#include "game/ATarget.h"
#include "game/AWorldCamera.h"
#include "game/TestVisibleUnit.h"
#include "toshi/kernel/time/THPTimer.h"
#include "toshi/render/DefineClass.h"

#include <chrono>
#include <doctest/doctest.h>
#include <string>
#include <thread>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(TestJeep, AUnitVehicle)

namespace jpog::test
{

namespace
{

class TestSafariComponent : public AVisSafariComponent
{
public:
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override { return {}; }
	float GetServiceQuality() const override { return 0.75f; }
};

Toshi::TScheduler& GetScheduler()
{
	return *GetGameKernel()->GetScheduler();
}

} // namespace

JeepCameras::JeepCameras()
    : m_pCameras(static_cast<ACameraManager*>(GetScheduler().CreateTask(ACameraManager::m_sClass, nullptr)))
{
	REQUIRE(m_pCameras->Create());
	g_pCameraManager = m_pCameras;
}

JeepCameras::~JeepCameras()
{
	g_pCameraManager = nullptr;
	GetScheduler().DestroyTask(*m_pCameras);
	GetScheduler().Update();
	ParkManagerAccess::SetSteerManager(nullptr);
	ParkManagerAccess::SetTerrain(nullptr);
}

JeepPark::JeepPark(const char* size, const char* sections)
    : DinosaurPark(std::string(AUnitTraits::GetTraitString(TRAIT_SIZE)) + " = " + size + "; Radius = 2.0; ", sections),
      terrain(8)
{
	ParkManagerAccess::SetTerrain(&terrain.Get());
	REQUIRE(steers.OnCreate());
	ParkManagerAccess::SetSteerManager(&steers);
	REQUIRE(cameras.m_pCameras->SetCameraType(&AWorldCamera::m_sClass));
	GetScheduler().SetDebugSlowTime(true); // at most 0.01 s
	APrim::InitialiseAllPrimStatics();
	AddConstants("JeepFuelLimit = 240; JeepCollisionDamage = 5; JeepMaxAltitude = 8.5; JeepMinAltitude = 1.2; "
	             "SafariJeepDamageToSpeedRatio = .5; VehicleVisibility = .6; ",
	             "JeepBreakdownProbabilty = 0; ");
	g_aGarageDoors.clear();
	int photo = 0; // for the next safari to remove
	AParkManager::GetPhotoAlbum()->CreateNewPhoto(photo);
	AParkManager::GetPhotoAlbum()->SetEnablePhotoAlbumDialog(false);
	g_bMissionSafari = false;
	g_pSafariGameVehicle = nullptr;
	g_eWeather = AWeatherManager::WEATHER_NORMAL;

	SkeletonOptions options;
	options.boneNames[0] = "PointFL";
	options.boneNames[1] = "PointFR";
	options.boneNames[2] = "PointRR";
	options.moreBones = {"PointRL"};
	options.moreSequences = {"vhc_Drive_lp", "vhc_Dent_Lp", "vhc_Rock_Lp"};
	folder.Write("Data/Models/jeep.tmd", MakeModel(MakeSkeleton(options)));
	folder.Write("Data/Models/wheel.tmd", MakeModel(MakeSkeleton()));
	folder.Write("Data/Models/tower.tmd", MakeModel(MakeSkeleton()));
	WriteUnit(folder, "wheel.ini", "Unit { TClass = TestVisibleUnit; }\nAnimations { Model = wheel; }\n");
	WriteUnit(folder, "tower.ini",
	          "Unit { TClass = AnimatedBuilding; FootprintX = 1; FootprintY = 1; }\nAnimations { Model = tower; }\n");
	// The values of the game's car.
	WriteUnit(folder, "jeep.ini",
	          "Unit { TClass = TestJeep; }\nAnimations { Model = jeep; }\nFlags { UnitFlags = 147464; }\n"
	          "Traits { Mass = 3000.0; Radius = 2.0; Speed = 6.0; NHRate = 1.2; Arrival = 32.0; Acc = 10.0; Dec = 5.0; "
	          "}\nUnitSpecific { UserControlledNHRate = 0.9; StopAndWaitTime = 10; MinHornDelta = 3; "
	          "MinHornDeltaTolerance = 2.8; NumFireParticles = 20; NumSmokeParticles = 40; NumSmoulderParticles = 30; "
	          "UnitsAllowed = 20; }\n");
	AUnit* building = units->CreateUnit("tower", TVector3(64.0f, 0.0f, 64.0f), TVector3(1.0f, 0.0f, 0.0f));
	REQUIRE(building);
	depot = static_cast<AnimatedBuilding*>(building);
	REQUIRE(depot->GetSteer().GetFacingDir().z == 1.0f); // a quarter from the building
	depot->AddComponent(*new TestSafariComponent);
	states->TransferControl(new TestDefaultState);
	jeep = &CreateJeep();
	PassFrame();
	g_aChannels.clear();
	g_aEvents.clear();
}

JeepPark::~JeepPark()
{
	units->DestroyAllUnits();
	ParkManagerAccess::ForgetUnits();
	g_fnGroundHeight = nullptr;
}

TestJeep& JeepPark::CreateJeep(const TVector3& position, const TVector3& facing)
{
	AUnit* unit = units->CreateUnit("jeep", position, facing);
	REQUIRE(unit);
	auto& vehicle = static_cast<TestJeep&>(*unit);
	vehicle.SetDepot(depot);
	TVector3 rest(64.0f, 0.0f, 64.0f);
	vehicle.Steer().SetRestPoint(rest);
	vehicle.Steer().StartSteer();
	return vehicle;
}

void JeepPark::GiveControl(TestJeep& vehicle)
{
	vehicle.Steer().SetUserControlled(true);
	vehicle.CmdRequestUserControl();
}

void JeepPark::PassFrame()
{
	GetGameKernel()->GetSystemTimer()->Update();
	std::this_thread::sleep_for(std::chrono::milliseconds(12));
	GetGameKernel()->GetSystemTimer()->Update();
	GetScheduler().Update();
}

} // namespace jpog::test
