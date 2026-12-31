#pragma once

// A flat park of 128x128 with a safari's car, its depot at (64, 64) and dinosaurs.

#include "game/ACameraManager.h"
#include "game/ACollider2D.h"
#include "game/ADefaultState.h"
#include "game/AGameState.h"
#include "game/ASafariSteer.h"
#include "game/ASteerManager.h"
#include "game/ATerrainSelection.h"
#include "game/AUnitVehicle.h"
#include "game/AVisSafariComponent.h"
#include "game/BuildingFixture.h"
#include "game/StateFixture.h"
#include "game/TestDinosaur.h"
#include "game/TestTerrain.h"
#include "game/TestVibrations.h"

#include <vector>

class TestJeep : public AUnitVehicle
{
public:
	Toshi::TClass& GetClass() const override;
	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}
	ASafariSteer& Steer() { return static_cast<ASafariSteer&>(*m_pSteer); }

	using AUnitVehicle::Imp_UpdateAesthetics;

	static Toshi::TClass m_sClass;

protected:
	void LoadINX() override {}

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

namespace jpog::test
{

struct SafariSteerAccess
{
	using CollisionType = ASafariSteer::CollisionType;

	explicit SafariSteerAccess(ASafariSteer& steer) : m_oSteer(steer) {}

	void AdjustVelocity(bool isBraking, float time, bool isForwards, float throttle)
	{
		m_oSteer.AdjustVelocity(isBraking, time, isForwards, throttle);
	}
	void AdjustDirection(float amount, float time) { m_oSteer.AdjustDirection(amount, time); }
	void ApplyDirection(float time) { m_oSteer.ApplyDirection(time); }
	void AvoidUnits() { m_oSteer.AvoidUnits(); }
	void UpdateFuel(float time) { m_oSteer.UpdateFuel(time); }
	float GetAngle(Toshi::TVector3 target) { return m_oSteer.CalculateAngleToTarget2D(target); }
	bool IsAreaObstructed(Toshi::TVector3 position) { return m_oSteer.IsAreaObstructed(position); }
	// -1 if there is nothing.
	int DetectCollision(const Toshi::TVector2& position, const Toshi::TVector2& direction)
	{
		CollisionType type = CollisionType::COLLISION_WALL;
		return m_oSteer.DetectCollision(position, direction, 0.1f, type) ? static_cast<int>(type) : -1;
	}
	void SetState(int state) { m_oSteer.SetSteerState(state); }
	void SetAvoidState(int state) { m_oSteer.SetAvoidState(state); }
	float& Speed() { return m_oSteer.m_fSpeed; }
	float& AngularSpeed() { return m_oSteer.m_fAngularSpeed; }
	float& Fuel() { return m_oSteer.m_fFuelLeft; }
	float& DoorTime() { return m_oSteer.m_fGarageDoorTime; }
	ACollider2D& Wall(int index) { return m_oSteer.m_aoGarageWalls[index]; }
	ACollider2D& Garage() { return m_oSteer.m_oGarageArea; }
	ACollider2D& ParkingPlace() { return m_oSteer.m_oParkingPlace; }
	ACollider2D& DoorArea() { return m_oSteer.m_oDoorArea; }
	int GetWaypoint() const { return m_oSteer.m_iCurrentWaypoint; }

private:
	ASafariSteer& m_oSteer;
};

// Goes after the states, which still use what the game knows.
struct JeepCameras
{
	JeepCameras();
	~JeepCameras();
	ACameraManager* m_pCameras;
};

// Has the class of a state that only jpog.exe has.
class TestDefaultState : public AGameState
{
public:
	Toshi::TClass& GetClass() const override { return ADefaultState::m_sClass; }
};

struct JeepPark : DinosaurPark
{
	// `size` is that of the dinosaurs. Small ones are up to 5.
	explicit JeepPark(const char* size = "10.0", const char* sections = ""); // of the dinosaurs
	~JeepPark();

	TestJeep& CreateJeep(const Toshi::TVector3& position = Toshi::TVector3(30.0f, 0.0f, 30.0f),
	                     const Toshi::TVector3& facing = Toshi::TVector3(0.0f, 0.0f, 1.0f));
	void GiveControl(TestJeep& jeep); // to the player
	// Lets 0.01 s pass for what uses the time of the last frame.
	static void PassFrame();

	TestTerrain terrain;
	ASteerManager steers;
	TestVibrationManager vibrations;
	JeepCameras cameras;
	StateStack states;
	bool IsDoorOpen() const { return safari->IsGarageDoorOpen(); }

	AnimatedBuilding* depot;
	AVisSafariComponent* safari; // the depot's, without a car of its own
	TestJeep* jeep;
};

} // namespace jpog::test
