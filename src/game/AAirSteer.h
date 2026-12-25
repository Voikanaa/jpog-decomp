#pragma once

#include "common/layout.h"
#include "game/ASteer.h"
#include "game/ASteerTraits.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

namespace jpog
{

// Something else in the air near a steer. Our name.
struct NearAirUnit
{
	void* m_pUnused = nullptr;
	bool m_bUnused = false;
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
	float m_fReach = 0.0f;
};

namespace test
{
struct AirSteerAccess;
}

} // namespace jpog

// Moves a unit through the air with forces (SimJP.exe): the drag of the air slows it down, and at the end of its way it
// brakes. Up is negative, as everywhere in the park.
class AAirSteer : public ASteer
{
public:
	AAirSteer();
	AAirSteer(const AAirSteer&) = delete;
	AAirSteer& operator=(const AAirSteer&) = delete;
	~AAirSteer() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Serialise(ASaveData& data, AUnit& unit, int lod) override;
	bool Deserialise(ASaveData& data, AUnit& unit, int lod) override;
	void SetPosition(Toshi::TVector3& position) override;
	void GetPosition(Toshi::TVector3& position) override;
	Toshi::TVector3 GetPosition() override;
	void GetFacingDir(Toshi::TVector3& direction) override;
	Toshi::TVector3 GetFacingDir() override;
	void GetVelocity(Toshi::TVector3& velocity) override;
	Toshi::TVector3 GetVelocity() override;
	void GetMovementDir(Toshi::TVector3& direction) override; // never set
	Toshi::TVector3 GetMovementDir() override;
	float GetSpeed() override;
	const ASteerTraits& GetTraits() override;
	float GetSpeedRatio() override;      // always 1
	float GetAngularVelocity() override; // always 0
	bool SetSeekOffset(float offset) override;
	float GetSpeedFromModifier(float modifier) override; // always the speed
	void SetSpeed(float speed) override;                 // these two do nothing
	void SetDesiredSpeed(float speed) override;
	void SetFacingDir(Toshi::TVector3& direction) override;
	virtual bool SeekConstant();

protected:
	friend struct jpog::test::AirSteerAccess;

	virtual void StopMovement();

	bool Imp_Update(float time) override; // subclasses do the work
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
	void Imp_Draw() override;
	void Imp_ChangedLOD(int lod) override;
	float Imp_GetCollisionRadius() override;
	void Imp_ClearTarget() override;
	bool Imp_SetPosition(const Toshi::TVector3& position) override;
	bool Imp_Create(ASteer& other, int lod) override; // not possible
	bool Imp_Create(const ASteerTraits& traits, const Toshi::TVector3& position, int lod) override;
	void Imp_SetFacing(const Toshi::TVector3& facing) override;
	int Imp_GetMaxLOD() const override;
	void Imp_StartSteeringEffect() override;
	void Imp_StopSteeringEffect() override;
	virtual bool Imp_SetSpeedModifier(float modifier);

	// The space that the unit takes: from its position to these heights (negative ones are above it).
	virtual float GetMinHeight() const = 0;
	virtual float GetMaxHeight() const = 0;
	virtual float GetRadius() const = 0;
	virtual void UpdateForces(float time); // the movement

	float GetMaxSpeed();
	void SetHardCollisions(bool isOn); // whether others in the air can push it away
	bool ArrivalComplete();

	// Brakes from `distance` on and stops at the target.
	void AttachArrival(const Toshi::TVector3& target, float distance);
	void RemoveArrival();
	// Turns more slowly the closer it is to the direction.
	void AttachRotationArrival(const Toshi::TVector3& direction, float distance);
	void DetachRotationArrival(float speed); // also stops turning if it is slower than this

	void ApplyForce(const Toshi::TVector3& force);
	void ApplyRotation(float yaw, float pitch, float roll);
	void UpdateVelocity(float time);
	bool UpdatePosition(float time); // whether it has hit something
	Toshi::TVector3 GetRelativeToVehicle(const Toshi::TVector3& vector) const;
	Toshi::TVector3 GetRelativeToWorld(const Toshi::TVector3& vector) const;
	void ClipCoordsToMap(float& x, float& z) const;
	float CalcAirResistance(float speed, float drag, float area);
	Toshi::TVector3 CalcAirResistance(const Toshi::TVector3& velocity, float drag, float area);

	void UpdateProxUnits(float radius, bool isForced); // once for each update, unless it is forced
	int GetCollisionPriority(AUnit* unit);             // units with a higher number make way
	// The direction away from the next collision in the next 3 seconds, and the time until then; -1 without one.
	float CalcCollisionAvoid(Toshi::TVector3& direction);
	// When two spheres hit each other: 0 if they do now, and -1 if they don't.
	float FindCollision(const Toshi::TVector3& position, const Toshi::TVector3& velocity, float radius,
	                    const Toshi::TVector3& otherPosition, const Toshi::TVector3& otherVelocity,
	                    float otherRadius) const;
	bool HardAvoidSphere(float radius, const Toshi::TVector3& centre, float otherRadius); // whether it was inside

	Toshi::TVector3 m_oForce;
	Toshi::TVector3 m_oRotationForce; // yaw, pitch and roll
	Toshi::TVector3 m_oRotationVelocity;
	Toshi::TVector3 m_oPosition;
	Toshi::TVector3 m_oFacing;
	Toshi::TVector3 m_oVelocity;
	Toshi::TVector3 m_oMovementDir;
	Toshi::TVector2 m_oActualTranslateControl; // how strongly it moves to the side and forwards, up to 1
	// From the unit's file.
	float m_fMaxForceForwards;
	float m_fMaxForceRight;
	float m_fMaxForceUp;
	float m_fMaxForceDown;
	float m_fMaxAccelPosRot;
	float m_fMaxAccelNegRot;
	float m_fRotationalDamping;
	float m_fElevateArrivalUp; // the distance from which it brakes
	float m_fElevateArrivalDown;
	float m_fMaxSpeedUp;
	float m_fMaxSpeedDown;
	float m_fAreaSide;
	float m_fAreaFront;
	float m_fAreaTop;
	float m_fDragSide;
	float m_fDragFront;
	float m_fDragTop;

	static constexpr int MAX_NEAR_UNITS = 20;
	int m_iNumNearUnits;
	jpog::NearAirUnit m_aNearUnits[MAX_NEAR_UNITS];

	ASteerTraits m_oTraits;
	float m_fHashRadius; // in which it looks for others
	bool m_bHandleArrival;
	Toshi::TVector3 m_oArrivalTarget;
	float m_fArrivalDist;
	bool m_bArrivalComplete;
	bool m_bHandleRotationArrival;
	Toshi::TVector2 m_oRotationArrivalTarget;
	float m_fRotationArrivalDist;
	bool m_bHardCollisions;
	bool m_bNearUnitsUpdated;
	float m_fControlFactor;
	const Toshi::TClass* m_pTornadoClass;
	float m_fArrivalTimeOut; // after this many seconds it is simply there; -1 for never
	float m_fArrivalTime;

private:
	static Toshi::TObject* TSTDCALL CreateObject(); // null
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(jpog::NearAirUnit, 0x10);
JPOG_ASSERT_SIZE(AAirSteer, 0x264);
