#pragma once

#include "game/AAirSteer.h"

namespace jpog
{
struct FlightControl;
} // namespace jpog

// Flies a helicopter (SimJP.exe): it takes off, flies above the terrain to a place, circles around a unit or lands on a
// building. Heights are negative y; the functions with "Height" in their names turn them around.
class AHelicopterSteer : public AAirSteer
{
public:
	// Our names; the values are those in saved games.
	enum State
	{
		STATE_USER_CONTROL,
		STATE_NEW_COMMAND,
		STATE_NO_TARGET, // it is gone
		STATE_HOVER,
		STATE_LANDING,
		STATE_LANDED,
		STATE_PRE_TAKEOFF, // the rotor gets faster
		STATE_FLY_TO_FLIGHT_HEIGHT,
		STATE_TAKEOFF,
		STATE_FLY_TO_WAYPOINT,
		STATE_FLY_TO_OFFSET_TARGET,
		STATE_FLY_TO_TARGET_STRAFE
	};

	AHelicopterSteer();
	AHelicopterSteer(const AHelicopterSteer&) = delete;
	AHelicopterSteer& operator=(const AHelicopterSteer&) = delete;
	~AHelicopterSteer() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Serialise(ASaveData& data, AUnit& unit, int lod) override;
	bool Deserialise(ASaveData& data, AUnit& unit, int lod) override;
	// For the next update, from -1 to 1. Translate is relative to where it looks, TranslateWorld isn't.
	void Command_Elevate(float amount) override;
	void Command_Rotate(float amount) override;
	void Command_Translate(const Toshi::TVector2& amount) override;
	void Command_TranslateWorld(const Toshi::TVector2& amount);
	void Command_RotateWorld(float amount);
	void Command_ElevateWorld(float amount);
	void Command_RotateTo(Toshi::TVector3& direction);
	void SetPosition(Toshi::TVector3& position) override; // on the map
	AUnit* GetTargetedUnit() const override;
	bool IsAvoidanceSteer() override;
	void StopMovement() override;

	// What to do next. With an angle it looks at the target from there, `distance` away.
	void Command_SetUserControl();
	void Command_Hover();
	void Command_FlyTo(const Toshi::TVector3& target, float distance);
	void Command_FlyTo(const Toshi::TVector3& target, float distance, float angle);
	void Command_FlyTo(AUnit& target, float distance);
	void Command_FlyTo(AUnit& target, float distance, float angle);
	// Circles around it while it is between the two limits away.
	void Command_FlyToStrafe(AUnit& target, float distance, float angle, float minDistance, float maxDistance);
	void Command_Land(const AUnitBuilding& building); // on its first helipad

	const State& GetSteerState();
	AUnit* TargettedUnit() const;
	bool IsTakingOff() const;
	bool IsLanding() const;
	bool IsFlying() const;
	float GetFlyingHeight(const Toshi::TVector3& position) const;
	float GetSwayModifier() const; // how much the wind moves it, less near the ground
	void GetAestheticData(float& yaw, float& pitch, float& roll, float& rotorSpeed) const; // for the model
	void ResetOrientationAesthetics();

protected:
	friend struct jpog::FlightControl;
	friend struct jpog::test::AirSteerAccess;

	enum CommandMode // our names
	{
		COMMAND_USER_CONTROL,
		COMMAND_HOVER,
		COMMAND_FLY_TO,
		COMMAND_STRAFE,
		COMMAND_LAND
	};
	enum TargetMode : int // our name
	{
		TARGET_POINT,
		TARGET_UNIT,
		TARGET_BUILDING
	};

	bool Imp_Update(float time) override;
	bool Imp_HasArrived() const override;
	bool Imp_Command_SetTargetPoint(const Toshi::TVector3& target, const Toshi::TVector3* facing) override;
	bool Imp_Command_SetTargetUnit(AUnit& unit, bool, bool, bool) override;
	bool Imp_Create(const ASteerTraits& traits, const Toshi::TVector3& position, int lod) override;
	float GetMinHeight() const override;
	float GetMaxHeight() const override;
	float GetRadius() const override;
	void UpdateForces(float time) override;

	void Command_Land(const Toshi::TVector3& position);
	void Command_Land(const Toshi::TVector3& position, const Toshi::TVector3& direction);

	void InitTargetData();
	void InitTargetData(const Toshi::TVector3& target, float distance);
	void InitTargetData(const AUnit& target, float distance);
	void InitTargetData(const AUnitBuilding& building);
	void SetCommandMode(CommandMode mode);
	void SetAvoidCollisions(bool isOn);

	float GetTerrainHeightAt(const Toshi::TVector3& position) const;
	float GetHeightFromCoord(const Toshi::TVector3& position) const; // above the terrain
	float GetDirToWaypoint2d(Toshi::TVector2& direction) const;      // returns the distance
	float GetDistToWaypoint2d() const;
	bool OverWaypoint() const;
	bool AtFlightHeight() const;
	float AngleBetween(const Toshi::TVector2& a, const Toshi::TVector2& b) const;

	void UpdateWaypoint(bool isForced, float time); // for a target that moves
	void UpdateStrafeWaypoint(const Toshi::TVector3& target, float time);
	void CalcOffsetTarget(Toshi::TVector3& result) const;
	void PredictTargetPosition(Toshi::TVector3& result, float time) const;
	void SetFacePosition(const Toshi::TVector3& position); // looks there when it arrives
	void UpdateAesthetics(float time);

	void ExecCurrState(float time);
	void SetNextState();
	void SetState_UserControl();
	void SetState_PreTakeoff();
	void SetState_Takeoff();
	void SetState_FlyToFlightHeight();
	void SetState_FlyToWaypoint();
	void SetState_FlyToOffsetTarget();
	void SetState_FlyToTarget_Strafe();
	void SetState_Landing();
	void SetState_Landed();
	// These return whether the state is finished.
	bool DoState_UserControl(float time);
	bool DoState_PreTakeoff(float time);
	bool DoState_Takeoff(float time);
	bool DoState_Flying(float time);
	bool DoState_FlyingToTarget_Strafe(float time);
	bool DoState_Landing(float time);
	bool DoState_Landed(float time);

	static const float m_cfNoLoopDist; // it only turns to where it flies if the way is longer
	static const float m_cfFlightBandHeight;
	static const float m_cfMaxFlightHeight;
	static const float m_cfMinFlightHeight;

	CommandMode m_eCommandMode;
	State m_eState;
	Toshi::TVector2 m_oOrientation; // follows the translate control
	bool m_bArrived;
	float m_fFlightHeight; // the lower end of the band
	TargetMode m_eTargetMode;
	Toshi::TVector3 m_oWaypoint;
	Toshi::TVector3 m_oWaypointDir;
	bool m_bWaypointDirValid;
	Toshi::TVector3 m_oTargetPos;
	Toshi::TVector3 m_oTargetDir;
	bool m_bTargetDirValid;
	Toshi::TManagedPtr<AUnitProxy> m_pTarget;
	bool m_bTargetAngleValid;
	float m_fTargetAngle;
	float m_fTargetDist;
	float m_fUnused2C8;
	float m_fStrafeAngle;
	float m_fMaxStrafeDist;
	float m_fMinStrafeDist;
	float m_fElevateControl;
	float m_fRotateControl;
	Toshi::TVector2 m_oTranslateControl;
	float m_fAestheticYaw;
	float m_fAestheticPitch;
	float m_fAestheticRoll;
	float m_fAestheticRotorSpeed;
	float m_fUnused2F8;
	float m_fUnused2FC;
	float m_fSwayModifier;
	bool m_bAvoidCollisions; // these three are only saved
	float m_fTimeSinceLastCollision;
	Toshi::TVector3 m_oLastCollisionSteerControl;
	bool m_bOnGround;
	int m_iLandingHelipad;
	bool m_bCheckLandingPad; // it doesn't sink below the pad
	Toshi::TVector3 m_oLastLandingPad;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AHelicopterSteer, 0x330);
