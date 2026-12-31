#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/ACollider2D.h"
#include "game/ASteer.h"
#include "toshi/kernel/containers/TNodeList.h"

class AActiveUnit;
class ASafariNetwork;
class ASafariPoint;
class ASteerTraits;
class AUnitDinosaur;
class AUnitVehicle;
class AVisitorInterface;

namespace jpog::test
{
struct SafariSteerAccess;
} // namespace jpog::test

// What a car tells about itself (our names).
struct ASteer::SteerEvent
{
	enum Type : int
	{
		BACK_AT_DEPOT,
		JEEP_DESTROYED
	};
	Type m_eType;
};

// Drives a car (SimJP.exe): along the points of a safari and back into the garage, or as the player steers it.
class ASafariSteer : public ASteer
{
public:
	enum JeepFlags : int // our names
	{
		FLAG_NEW = 0x3, // set at first and never used
		FLAG_FLEES = 0x4,
		FLAG_WANTS_USER_CONTROL = 0x8, // as soon as it has left its depot
		FLAG_USER_MAY_CONTROL = 0x20,
		FLAG_RETURN_TO_DEFAULT_STATE = 0x40, // at the end of the ride
		FLAG_HAS_COLLIDED = 0x80,            // not long ago, so it makes no noise again
		FLAG_HORN = 0x100,                   // that dinosaurs around hear
		FLAG_FUEL_WARNING = 0x200
	};

	enum SteerState : int // our names
	{
		STATE_TO_START = 1,
		STATE_TO_END = 2, // into the garage
		STATE_PARKED = 3,
		STATE_4 = 4, // drives slowly; nothing sets it
		STATE_RIDE = 5,
		STATE_USER_CONTROL = 6
	};

	enum AvoidState : int // our names
	{
		AVOID_STOP,
		AVOID_FLEE,
		AVOID_SLOW = 3,
		AVOID_NOTHING
	};

	ASafariSteer();
	~ASafariSteer() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Serialise(ASaveData& data, AUnit& unit, int lod) override;
	bool Deserialise(ASaveData& data, AUnit& unit, int lod) override;
	ASteerType GetVehicleType() override;
	void Command_Rotate(float amount) override;
	void Command_Translate(const Toshi::TVector2& amount) override; // y is forwards
	void SetPosition(Toshi::TVector3& position) override;
	void GetPosition(Toshi::TVector3& position) override;
	Toshi::TVector3 GetPosition() override;
	void GetFacingDir(Toshi::TVector3& direction) override;
	Toshi::TVector3 GetFacingDir() override;
	void GetVelocity(Toshi::TVector3& velocity) override;
	Toshi::TVector3 GetVelocity() override;
	void GetMovementDir(Toshi::TVector3& direction) override; // zero, as many others that nothing needs
	Toshi::TVector3 GetMovementDir() override;
	float GetSpeed() override; // negative if it drives backwards
	const ASteerTraits& GetTraits() override;
	float GetSpeedRatio() override;
	float GetAngularVelocity() override;
	bool SetSeekOffset(float offset) override;
	float GetSpeedFromModifier(float modifier) override;
	void SetSpeed(float speed) override;
	void SetDesiredSpeed(float speed) override;
	void SetFacingDir(Toshi::TVector3& direction) override;

	virtual Toshi::TVector3 GetDesiredPosition();
	virtual bool SeekConstant();
	virtual void SetDesiredPosition(Toshi::TVector3& position);
	virtual bool Command_SetTargetPoint(const Toshi::TVector3& target, const Toshi::TVector3* facing);
	virtual bool Command_SetUserControl(bool isAllowed);

	bool IsAvoidState(const int& state);
	bool IsSteerState(const int& state);
	float GetNormalisedFuelLeft();
	void ResetFuel();
	bool HasFuelLeft();
	void WantsUserControl(bool isWanted);
	const float& GetRPMs(); // always 0
	const float& GetCurrentTraction();
	void SetFleeState();
	bool IsFlagSet(JeepFlags flag);
	void RemoveFlag(JeepFlags flag);
	void SetFlag(JeepFlags flag);
	bool IsAtRestPoint();
	void StopSteeringEffect();
	bool IsRideComplete();

	void AssignSafariNetwork(ASafariNetwork* network);
	void PrepareRide();                             // it starts at the first point
	void SetCurrentGradient(const float& gradient); // uphill it has less traction
	void Brake();
	void SetUserControlled(bool isControlled);

	// Where a car can drive, as heights with y pointing down (JeepMinAltitude and JeepMaxAltitude).
	static JPOG_CONST_RESULT float TSTDCALL ImpassableWaterDepth();
	static JPOG_CONST_RESULT float TSTDCALL ImpassableMountainHeight();
	static bool TSTDCALL IsMountain(const unsigned int& x, const unsigned int& z, float& height);
	static bool TSTDCALL IsDeepWater(const unsigned int& x, const unsigned int& z, float& height);

	void ThrowEvent_JeepDestroyed();
	float GetNormalisedRPMs();
	void ReloadUnitSpecificData();                // for the developers
	void SetRestPoint(Toshi::TVector3& position); // the middle of the garage
	void StopSteer();
	void StartSteer();
	bool IsHeadingForEndPoint();
	bool IsHeadingForStartPoint();

	// How far to the side something can be that it stops for.
	static float m_fDinoFOVTolerance;
	static float m_fVisitorFOVTolerance;

protected:
	bool Imp_Update(float time) override;
	bool Imp_HasArrived() const override;
	bool Imp_Command_SetTargetPoint(const Toshi::TVector3& target, const Toshi::TVector3* facing) override;
	bool Imp_Command_WanderPathfindingSpecific() override;
	bool Imp_Command_WanderLines() override;
	bool Imp_Command_SeekRandomly() override;
	bool Imp_Command_StandStill() override;
	bool Imp_Command_None() override;
	bool Imp_Command_SetTargetUnit(AUnit& unit, bool, bool, bool) override;
	bool Imp_Command_SetAvoidUnit(AUnit& unit, float distance, bool) override;
	bool Imp_Command_MaintainDistance(AUnit& unit, float distance) override;
	bool Imp_Command_SeekActionPoint(const AUnit& unit, const AActionPoint& point, bool) override;
	bool Imp_Command_SeekDrive(unsigned char drive) override;
	bool Imp_Command_FaceDirection(const Toshi::TVector3& direction) override;
	bool Imp_Command_SetPushed(const Toshi::TVector3& direction, float) override;
	void Imp_Draw() override;
	void Imp_ChangedLOD(int lod) override;
	float Imp_GetCollisionRadius() override;
	void Imp_ClearTarget() override;
	bool Imp_SetPosition(const Toshi::TVector3& position) override; // stays where it is if that is outside of the map
	bool Imp_Create(ASteer& other, int lod) override;
	bool Imp_Create(const ASteerTraits& traits, const Toshi::TVector3& position, int lod) override;
	void Imp_SetFacing(const Toshi::TVector3& facing) override;
	int Imp_GetMaxLOD() const override;
	void Imp_StartSteeringEffect() override;
	void Imp_StopSteeringEffect() override;
	void Imp_SetLockToGround(bool isLocked) override;
	bool Imp_IsInBuilding(const AUnit& building) const override;
	bool Imp_IsOnRoadSegment(const ARoadSegment& segment) const override;
	void Imp_RoadSegmentInvalidated(const ARoadSegment* segment) override;
	void Imp_RoadPointInvalidated(const ARoadPoint* point) override;

private:
	friend struct jpog::test::SafariSteerAccess; // for the tests

	enum CollisionType : int // our names
	{
		COLLISION_WALL, // never reported, so the sounds and damage of ApplyVelocity never happen
		COLLISION_WATER,
		COLLISION_MOUNTAIN,
		COLLISION_OTHER
	};

	struct NearbyBuilding : public Toshi::TNodeList<NearbyBuilding>::TNode // our name
	{
		Toshi::TManagedPtr<AUnitProxy> m_pUnit;
	};

	const Toshi::TVector3& GetRestPoint();
	void SetAvoidState(const int& state);
	void SetSteerState(const int& state);

	void SteerVehicle(float time);
	void AutoSteer(float time);
	void ManualSteer(float time);
	void OnReturnToDepot();
	void AvoidUnits();
	void AvoidVisitor(AVisitorInterface* visitor);
	void AvoidDinosaur(AUnitDinosaur* dinosaur);
	void AvoidActiveUnit(AActiveUnit* unit);
	void AvoidOtherObject(AUnit* unit);
	void AvoidOtherVehicle(AUnit* unit);
	void ApplyVelocity(float time);
	void ApplyDirection(float time);
	void AdjustVelocity(bool isBraking, float time, bool isForwards, float throttle);
	void IncreaseVelocity(float speed, float time);
	void DecreaseVelocity(float speed, float time);
	void AdjustDirection(float amount, float time);
	float CalculateAngleToTarget2D(Toshi::TVector3& target); // from the vehicle
	void UpdateFuel(float time);
	bool IsAreaObstructed(Toshi::TVector3& position);
	void DoHardCollisions_Unit(AUnit* unit);
	void CreateGarageColliders();
	bool DetectCollision(const Toshi::TVector2& position, const Toshi::TVector2& direction, const float& time,
	                     CollisionType& type);
	void DoBuildingCollisionVoiceOver();
	void DoDinoCollisionVoiceOver();
	void DoVisitorCollisionVoiceOver();
	void LoadUnitSpecificData();
	Toshi::TVector3 CalculateVehicleMomentum(const float& time);
	void DetermineGearSpeeds(const float& speed);
	void UpdateRPM();
	void ClipToTerrain(Toshi::TVector3& position);
	float MaxTurnRate();
	float DistanceToTarget(Toshi::TVector3& target); // squared
	void StopAndWait();

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// Our names.
	AUnitVehicle& GetVehicle() const;
	bool IsUserControlled() const { return m_eSteerState == STATE_USER_CONTROL; }
	void EndCollisionSoundAfter(float seconds) { m_fCollisionTime = seconds; }
	bool StartCollisionEffects(float innerRadius); // false if there are some already
	bool HitSmallUnit(AActiveUnit& unit, const Toshi::TVector3& toUnit, float distanceSq);
	bool IsAnythingOnGroundHit(const Toshi::TVector2& position, bool isFence, bool isBuilding);
	void SlowTurn(float time);
	void SetDepotDoor(bool isOpen);
	void ReturnToDefaultState();

	static float m_fWheelTurnRate;
	static float m_fHashRadius;
	static float m_fDockingDistanceSq;
	static float sm_fImpassableMountainHeight;
	static float sm_fImpassableWaterDepth;
	static float sm_fStopAndWaitTime;
	static float sm_fMinimumHornWaitTime;
	static float sm_fMinimumHornWaitTimeTolerance;
	static float m_fFuelDrainRate_AmpPerSecond;
	static float m_fFuelIdleDecay;
	static float m_fDirectionTolerance;
	static float sm_fMinDockingAngle;
	static const float* const sm_afGearRatios;
	static const float sm_fGarageDoorOpenTime;
	static const float m_fRPM_AUTOSTEER_SOUNDPITCH_MODIFIER;
	static const float m_fRPM_MANUALSTEER_SOUNDPITCH_MODIFIER;

	// Our names. The original leaves the unnamed ones unset or never uses them.
	Toshi::TVector3 m_vPosition;
	Toshi::TVector3 m_vFacing;
	float m_fGradient;
	float m_fGrip;
	float m_fRPM;
	int m_aiUnused3C[5];
	float m_fGarageDoorTime; // since the door opened
	float m_fStopTime;       // since it stopped for something
	Toshi::TVector2 m_vSourceWaypoint;
	Toshi::TVector2 m_vDestWaypoint;
	Toshi::TVector3 m_vSteeringFacing;
	Toshi::TVector3 m_vUnused74;
	Toshi::TVector3 m_vDesiredFacing;
	Toshi::TVector3 m_vDesiredPosition;
	float m_fAngularSpeed;
	float m_fLastAngularSpeed;
	float m_fSpeed;
	float m_fUserTurnRate;
	const ASteerTraits* m_pTraits;
	bool m_bDoSteer;
	bool m_bReachedDestination;
	ASafariNetwork* m_pNetwork;
	ASafariPoint* m_pNextPoint;
	ASafariPoint* m_pPreviousPoint;
	bool m_bRideComplete;
	Toshi::TVector3 m_vRestPoint;
	int m_eSteerState;
	int m_eAvoidState;
	int m_eStateBeforeUser;
	unsigned int m_uiFlags; // JeepFlags
	int m_iCurrentWaypoint;
	float m_fFuelLeft;
	float m_fFuelSize;
	bool m_bUnusedE8;
	bool m_bUnusedE9;
	float m_fCollisionDamage;
	Toshi::TVector2 m_vUnusedF0;
	int m_aiUnusedF8[2];
	bool m_bUnused100;
	bool m_bDepotDoorOpen;
	ACollider2D m_oTerrainBlock;    // of the size of a terrain's cell, around 0
	ACollider2D m_aoGarageWalls[4]; // the first is the side with the door
	ACollider2D m_oGarageArea;
	ACollider2D m_oParkingPlace;
	ACollider2D m_oDoorArea;
	int m_iUnused324;
	float m_fCollisionTime;
	float m_fHornWaitTime;
	bool m_bHasTurned; // the player, since the last update
	bool m_bHasTranslated;
	float m_fRestTime; // of the last update, too short for a step
	Toshi::TNodeList<NearbyBuilding> m_oNearbyBuildings;
	Toshi::TNodeList<NearbyBuilding> m_oFreeNodes;
};

JPOG_ASSERT_SIZE(ASafariSteer, 0x358);
