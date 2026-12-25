#pragma once

#include "common/layout.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"

namespace jpog::test
{
struct CreatureSteerAccess;
}

// Another unit that is in the way (SimJP.exe). Our names.
struct ACreatureSteerInfluence
{
	ASteer* m_pSteer; // null if it isn't in the way
	float m_fTurn;    // to avoid it, from -1 to 1 for half a turn
	float m_fWeight;
	float m_fShare; // of all weights
};

// Moves dinosaurs and people over open land (SimJP.exe). It asks ASteerManager for the next part of the way, turns and
// accelerates as the unit's traits allow and keeps away from obstacles, trees and other units.
class ACreatureSteer : public ASteer, public Toshi::TNodeList<ACreatureSteer>::TNode
{
public:
	ACreatureSteer();
	ACreatureSteer(const ACreatureSteer&) = delete;
	ACreatureSteer& operator=(const ACreatureSteer&) = delete;
	~ACreatureSteer() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Serialise(ASaveData& data, AUnit& unit, int lod) override; // only the position and the direction
	bool Deserialise(ASaveData& data, AUnit& unit, int lod) override;
	void PostDeserialiseLink() override;
	ASteerType GetVehicleType() override;
	void SetVehicleType(ASteerType type) override;
	void SetPosition(Toshi::TVector3& position) override;
	void GetPosition(Toshi::TVector3& position) override;
	Toshi::TVector3 GetPosition() override;
	void GetFacingDir(Toshi::TVector3& direction) override;
	Toshi::TVector3 GetFacingDir() override;
	void GetVelocity(Toshi::TVector3& velocity) override;
	Toshi::TVector3 GetVelocity() override;
	void GetMovementDir(Toshi::TVector3& direction) override; // always where it faces
	Toshi::TVector3 GetMovementDir() override;
	float GetSpeed() override;
	const ASteerTraits& GetTraits() override;
	float GetSpeedRatio() override;
	float GetAngularVelocity() override;
	float GetSpeedFromModifier(float modifier) override;
	void SetSpeed(float speed) override;
	void SetDesiredSpeed(float speed) override;
	void SetFacingDir(Toshi::TVector3& direction) override;
	unsigned char GetObstructFlags() override;

	virtual void ValidatePosition(const Toshi::TVector3&, const Toshi::TVector3&); // does nothing

	static void TSTDCALL ToggleSteerLOG(); // does nothing
	// Units in the range look for another way.
	static void TSTDCALL ClearCreaturePaths(const Toshi::TVector3& centre, float range);

	void SetSteerProcessing(bool isOn);
	// The turn rate while it stands, or 0 for that of the traits at every speed.
	float GetNHRMin() const;
	void SetNHRMin(float rate);
	float GetTurnSpeedDampener() const; // how much slower it is in a curve, from 0 to 1
	void SetTurnSpeedDampener(float dampener);
	float GetFieldWeight() const; // how much its ways avoid land that isn't good
	void SetFieldWeight(float weight);
	float GetPlanStaightening() const; // not used
	void SetPlanStaightening(float straightening);
	float GetPathStraightening() const; // how much its ways avoid turning
	void SetPathStraightening(float straightening);
	void SetNoAvoidanceWorld(bool isOff); // of the ground
	void SetNoAvoidanceSteer(bool isOff); // of other units
	unsigned int GetLevel() const;        // where it can go; see ASteerManager
	void SetLevel(unsigned int level);

	float GetRadius();
	float GetEffectiveSpeed(); // that of the last movement
	float GetMaxSpeed();
	Toshi::TVector3& GetTargetPosition();
	void SetAngularSpeed(float); // always 0, as in the original
	void PredictFuturePosition(float time, Toshi::TVector3& position);
	void AvoidOtherObject(ASteerManager* manager, ASteer* other, float time, ACreatureSteerInfluence& influence);
	// Something that is blocked on a side can't be pushed there.
	void ObjectObstructedPush(unsigned char& obstructFlags, unsigned char otherFlags, Toshi::TVector2& push);
	bool CollisionOccured(AUnit&, Toshi::TVector3&, bool&); // always true
	void DiscardCurrentPath();
	bool GetSteerStuck() const; // whether it is in a place that it can't leave
	void ClearSteerStuck();

protected:
	bool IsAvoidanceSteer() override;
	bool Imp_Update(float time) override;
	bool Imp_HasArrived() const override;
	bool Imp_Command_SetTargetPoint(const Toshi::TVector3& target, const Toshi::TVector3* facing) override;
	bool Imp_Command_WanderPathfindingSpecific() override;
	bool Imp_Command_WanderLines() override;
	bool Imp_Command_SeekRandomly() override;
	bool Imp_Command_StandStill() override;
	bool Imp_Command_None() override;
	bool Imp_Command_SetTargetUnit(AUnit& unit, bool hasFacing, bool isFollowing, bool isExact) override;
	bool Imp_Command_SetAvoidUnit(AUnit& unit, float distance, bool isFollowing) override;
	bool Imp_Command_MaintainDistance(AUnit& unit, float distance) override;
	bool Imp_Command_SeekActionPoint(const AUnit& unit, const AActionPoint& point, bool) override;
	bool Imp_Command_SeekDrive(unsigned char drive) override;
	bool Imp_Command_FaceDirection(const Toshi::TVector3& direction) override;
	bool Imp_Command_SetPushed(const Toshi::TVector3& velocity, float acceleration) override;
	void Imp_Draw() override;
	void Imp_ChangedLOD(int lod) override;
	float Imp_GetCollisionRadius() override;
	void Imp_ClearTarget() override;
	bool Imp_SetPosition(const Toshi::TVector3& position) override;
	bool Imp_Create(ASteer& other, int lod) override;
	bool Imp_Create(const ASteerTraits& traits, const Toshi::TVector3& position, int lod) override;
	void Imp_SetFacing(const Toshi::TVector3& facing) override;
	int Imp_GetMaxLOD() const override;
	void Imp_StartSteeringEffect() override; // the unit decides how it moves
	void Imp_StopSteeringEffect() override;
	void Imp_SetLockToGround(bool isLocked) override;

	virtual void ResetCommandFlags();
	virtual bool SetSeekPoint(const Toshi::TVector3& target, const Toshi::TVector3*); // false if it can't go there

	// Takes the next step of the simulation from `time`; false if nothing is left.
	bool SetTimeQuantum(float& time, float& step);
	bool SetSpeedStates(bool isFollowing, bool isSlowing); // whether it has arrived; slows down before that
	// The direction to the next cell of the way; false if there is none left. `isChecking` skips cells behind the unit.
	bool ComputeTarget(Toshi::TVector2& direction, Toshi::TVector2& position, bool isChecking);

	static const float scm_fAngleTollerance;
	static const float scm_fDefaultTargetRange;
	static const float scm_fSlowCosAngle;
	static const float scm_fStopSlowCosAngle;
	static const int scm_iMaxLOD;
	static const float scm_fConsistantTimeDelta;
	static const float scm_fSplitTimeDelta;
	static const float scm_fMinTimeDelta;

private:
	friend struct jpog::test::CreatureSteerAccess;

	enum Command : int // our names
	{
		COMMAND_NONE,
		COMMAND_SEEK_POINT,
		COMMAND_STAND = 3,
		COMMAND_SEEK_UNIT,
		COMMAND_AVOID_UNIT,
		COMMAND_SEEK_ACTION_POINT,
		COMMAND_FACE = 8,
		COMMAND_PUSHED,
		COMMAND_WANDER,
		COMMAND_WANDER_LINES
	};
	enum Flags : unsigned int // our names
	{
		FLAG_CREATED = 0x1,
		FLAG_ARRIVED = 0x4,
		FLAG_HAS_FACING = 0x8,
		FLAG_FOLLOWING = 0x10, // goes on when it has arrived
		FLAG_TURNING = 0x40,
		FLAG_SPEED_LIMIT = 0x80,
		FLAG_EXACT = 0x800,
		FLAG_STEERING_EFFECT = 0x1000,
		FLAG_NO_AVOIDANCE_STEER = 0x2000,
		FLAG_NO_AVOIDANCE_WORLD = 0x4000,
		FLAG_NOT_ON_GROUND = 0x10000,
		FLAG_STUCK = 0x20000,
		FLAG_NO_PROCESSING = 0x40000
	};
	enum Detail : int // our names
	{
		DETAIL_LOW, // while it isn't visible: turns at once and goes through others
		DETAIL_HIGH = 2
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetFlagsConditionally(unsigned int flags, bool isSet);
	bool IsFlags(unsigned int flags) const; // any of them
	void ClearFlags(unsigned int flags);
	void SetFlags(unsigned int flags);
	void SetSteerStuck();

	// The movement. These give the direction where the unit should turn.
	void ProcessTick(float time);
	void GetCommandDir(Toshi::TVector3& direction, float time);
	bool ProcessSeekPoint(Toshi::TVector2& target, Toshi::TVector3& direction, float time);
	bool ProcessSeekUnit(Toshi::TVector3& direction, float time);
	bool ProcessStationary(Toshi::TVector3& direction);
	bool ProcessAvoidUnit(Toshi::TVector3& direction, float time);
	bool ProcessFaceDirection(Toshi::TVector3& direction);
	bool ProcessPushed(Toshi::TVector3& direction, float time);
	// How good a place is to flee to: up to 1.
	float WeighAvoidPosition(Toshi::TVector2& position, Toshi::TVector2& enemy, Toshi::TVector2&);
	float ModifyTurningForSpeed(float turn); // returns the new limit of the speed
	bool GetFlockImpulses(Toshi::TVector3& direction);
	void InterpolateDir(Toshi::TVector2& result, const Toshi::TVector2& from, const Toshi::TVector2& to, float part);

	// The way.
	bool BresCheckConnected(int startX, int startZ, int endX, int endZ); // whether nothing is between two cells
	bool GetTargetCoordinates(unsigned short& x, unsigned short& z);     // the last cell of the way
	// Whether something is on the line; (x, z) is the last cell before it.
	bool IsPathObstructed(ASteerManager& manager, unsigned int startX, unsigned int startZ, unsigned int endX,
	                      unsigned int endZ, int& x, int& z);

	// "Hard": moves the unit out of what it has run into.
	void HardAvoidWorld(ASteerManager& manager, float time);
	void HardAvoidWorldAsSphere(ASteerManager& manager, float radius);
	void HardAvoidObject(ASteerManager& manager, ASteer& other, float time);
	void HardAvoidSphereSphere(float radius, ASteer& other, float otherRadius);
	void HardAvoidSphereCapsule(float radius, ASteer& other, float otherRadius, float halfLength);
	void DynamicObjectCollision(float time, unsigned int max);
	// How to turn (from -1 to 1 for half a turn) and how important that is.
	void SoftAvoidAsSphere(ASteerManager& manager, float, float time, float& turn, float& weight);
	void ComputeFieldImpulses(float& turn, float& weight, float defaultTurn);
	void ComputeTreeImpulses(float& turn, float& weight, float);

	ASteerType m_eVehicleType; // 0 for a circle, 1 for a long unit
	float m_fPathStraightening;
	float m_fPlanStraightening;
	float m_fFieldWeight;
	float m_fTurnSpeedDampener;
	float m_fMinTurnRate;
	float m_fPushAcceleration = 0.0f;
	Toshi::TNodeList<APathElement> m_oPath; // the elements belong to ASteerManager
	unsigned int m_uiLevel;
	int m_eDetail;
	// The original leaves the ones with a value here unset.
	Toshi::TVector3 m_oLastPosition = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	Toshi::TVector3 m_oPosition = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	Toshi::TVector2 m_oFacing = Toshi::TVector2(0.0f, 1.0f);
	Toshi::TVector2 m_oDesiredFacing = Toshi::TVector2(0.0f, 1.0f);
	float m_fSpeed = 0.0f;
	float m_fTurnSpeed = 0.0f;
	float m_fDesiredSpeed = 0.0f;
	float m_fMaxTurnRate = 0.0f;
	float m_fTimeLeft = 0.0f; // for the next step
	Toshi::TVector2 m_oLastTarget = Toshi::TVector2(0.0f, 0.0f);
	const ASteerTraits* m_pTraits;
	Toshi::TVector3 m_oVelocity;
	float m_fSpeedLimit = 0.0f;
	Toshi::TVector3 m_oTarget = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	Toshi::TVector3 m_oTargetFacing = Toshi::TVector3(0.0f, 0.0f, 1.0f);
	unsigned int m_uiFlags;
	int m_eCommand = COMMAND_NONE;
	float m_fAvoidDistance = 0.0f;
	unsigned char m_uiObstructFlags; // the sides where something is
	Toshi::TManagedPtr<AUnitProxy> m_pTarget;
	const AActionPoint* m_pActionPoint = nullptr;
};

JPOG_ASSERT_SIZE(ACreatureSteer, 0xE0);
