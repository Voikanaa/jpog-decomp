#include "game/Airfield.h"

#include "game/ABalloonSteer.h"
#include "game/UnitFiles.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

namespace jpog::test
{

JPOG_DEFINE_CLASS(TestHelicopter, AUnitHelicopterCommon)
JPOG_DEFINE_CLASS(TestBalloon, TestHelicopter)

TClass& TestBalloon::GetSteerClass() const
{
	return ABalloonSteer::m_sClass;
}

// The values are those of the ranger helicopter.
Airfield::Airfield() : BuildingFixture("jpog_helicopter_tests"), terrain(8)
{
	ParkManagerAccess::SetTerrain(&terrain.Get());
	const std::string constants =
	    "FloatConstants { HelicopterTimeLandToIdle = 4; HelicopterTimeIdleToTakeoff = 2; HelicopterPitchAtIdle = 0.5; "
	    "HelicopterVolumeAtIdle = 0.25; RangerHeavyDutyBatteryMultiplier = 1.5; "
	    "HelicopterBadWeatherSpeedMultiplier = 0.5; HelicopterHotWeatherFuelUsageMultiplier = 2; "
	    "TimeForPassengerToDisembarkCopter = 1; }\n"
	    "IntConstants { RangerDefaultItemCountLureHerb = 5; RangerDefaultItemCountLureCarn = 4; }\n";
	folder.Write("Data/Constant.ini", Bytes(constants.begin(), constants.end()));
	AConstants::Initialise();
	SkeletonOptions options;
	options.boneNames[0] = "h";
	options.boneNames[1] = "Bone03";
	options.sequenceNames[0] = "rotor_lp";
	folder.Write("Data/Models/copter.tmd", MakeModel(MakeSkeleton(options)));
	for (const std::string name : {"rgrcopt.ini", "viscopt.ini", "other.ini", "balloon.ini"})
		WriteUnit(folder, name.c_str(),
		          std::string("Unit { TClass = ") + (name == "balloon.ini" ? "TestBalloon" : "TestHelicopter") +
		              "; }\nAnimations { Model = copter; }\nFlags { UnitFlags = 134234120; }\n"
		              "Traits { Mass = 6000.0; Radius = 12.0; Speed = 30.0; NHRate = 1.5; Arrival = 32.0; }\n"
		              "UnitSpecific { UnitsAllowed = 20; FuelTankSize = 180; MaxPassengers = 2; "
		              "MaxForceForwards = 300000; MaxForceRight = 300000; "
		              "MaxForceUp = 50000; MaxForceDown = 50000; MaxAccelPosRot = 5; MaxAccelNegRot = 5; "
		              "RotationalDamping = 5; ElevateArrivalDistUp = 5; ElevateArrivalDistDown = 6; MaxSpeedUp = 15; "
		              "MaxSpeedDown = 15; CrossSectionalArea_Side = 800; CrossSectionalArea_Front = 150; "
		              "CrossSectionalArea_Top = 500; DragCoeff_Side = 1.2; DragCoeff_Front = 0.2; DragCoeff_Top = 0.9; "
		              "}\n");
}

Airfield::~Airfield()
{
	manager->DestroyAllUnits();
	g_fnGroundHeight = nullptr;
	ParkManagerAccess::SetTerrain(nullptr);
}

TestHelicopter& Airfield::Create(const TVector3& position, const char* type, const TVector3& facing)
{
	AUnit* unit = manager->CreateUnit(type, position, facing);
	REQUIRE(unit);
	return static_cast<TestHelicopter&>(*unit);
}

} // namespace jpog::test
