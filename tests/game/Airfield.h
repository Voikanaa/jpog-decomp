#pragma once

// A flat island of 128x128 with helicopters. Their model "copter" has a rotor ("Bone03") one to the side.

#include "game/AConstants.h"
#include "game/AHelicopterSteer.h"
#include "game/AUnitHelicopterCommon.h"
#include "game/BuildingFixture.h"
#include "game/TestParkState.h"
#include "game/TestTerrain.h"

#include <string>

namespace jpog::test
{

constexpr float CRUISE = -26.0f; // 22 above the ground, and half of the band of 8

class TestHelicopter : public AUnitHelicopterCommon
{
public:
	TestHelicopter() { m_uiFlags |= FLAG_HELICOPTER; }

	Toshi::TClass& GetClass() const override;
	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}
	// Stays where the test puts it.
	void InitialiseUnit(const Toshi::TVector3& position, const Toshi::TVector3& facing) override
	{
		AUnit::InitialiseUnit(position, facing);
	}
	bool IsUserControlAllowed() const override
	{
		return Imp_IsOrderAllowed_FlyControlOrder();
	} // AUnitRanger has its own
	void SetState(int state) { m_eState = state; }
	int GetState() const { return m_eState; }
	void SetFuel(float fuel) { m_fFuelRemaining = fuel; }
	int GetOutsideSound() const { return m_iOutsideSound; }
	int GetInsideSound() const { return m_iInsideSound; }
	void SetVisitor() { m_uiFlags |= FLAG_VISITOR; }
	// The shooter of a game that was loaded without its other units is only a number.
	void ForgetShooter() { m_pShooter = nullptr; }
	int GetThought() const { return GetCurrentThought(); }

	using AUnitHelicopterCommon::AttachShooterUnit;
	using AUnitHelicopterCommon::ClearBusyFlag;
	using AUnitHelicopterCommon::DetachShooterUnit;
	using AUnitHelicopterCommon::GetCopterSteer;
	using AUnitHelicopterCommon::Imp_UpdateAesthetics;
	using AUnitHelicopterCommon::Imp_UpdateControl;
	using AUnitHelicopterCommon::IsBusy;
	using AUnitHelicopterCommon::m_oMiniGameEmitter;
	using AUnitHelicopterCommon::m_pServiceTarget;
	using AUnitHelicopterCommon::m_vNoisePosition;
	using AUnitHelicopterCommon::m_vSway;
	using AUnitHelicopterCommon::RefillTank;
	using AUnitHelicopterCommon::SetBusyFlag;
	using AUnitHelicopterCommon::TaskCompleted;
	using AUnitHelicopterCommon::TaskInvalid;
	using AUnitHelicopterCommon::UnclaimTask;

	static Toshi::TClass m_sClass;

protected:
	void LoadINX() override {}

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

class TestBalloon : public TestHelicopter
{
public:
	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

protected:
	Toshi::TClass& GetSteerClass() const override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

struct Airfield : BuildingFixture
{
	Airfield();
	~Airfield();

	TestHelicopter& Create(const Toshi::TVector3& position, const char* type = "rgrcopt",
	                       const Toshi::TVector3& facing = Toshi::TVector3(1.0f, 0.0f, 0.0f));
	static AHelicopterSteer& Steer(TestHelicopter& unit) { return static_cast<AHelicopterSteer&>(unit.GetSteer()); }

	TestTerrain terrain;
};

} // namespace jpog::test
