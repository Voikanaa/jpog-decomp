#pragma once

#include "common/layout.h"
#include "game/AInteriorNetworkNames.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TQuaternion;
class TVector2;
} // namespace Toshi

class AActionPoint;
class ARoadPoint;
class ARoadSegment;
class ASaveData;
class ASteerInteraction;
class ASteerKinematics;
class ASteerTraits;
class AUnit;
class AUnitBuilding;

// Decides where a unit goes (SimJP.exe): the base of the classes for dinosaurs, visitors and vehicles. It passes
// commands on to them; the kinematics do the moving. Each has several levels of detail (LOD).
class ASteer : public Toshi::TObject
{
public:
	struct SteerEvent;
	enum ASteerType : int; // of vehicles; 0 for others

	ASteer();
	ASteer(const ASteer& other); // without its unit and its listeners
	ASteer& operator=(const ASteer&) = delete;
	~ASteer() override;

	Toshi::TClass& GetClass() const override;

	virtual bool Serialise(ASaveData& data, AUnit& unit, int lod);
	virtual bool Deserialise(ASaveData& data, AUnit& unit, int lod);
	virtual void PostDeserialiseLink();
	virtual ASteerType GetVehicleType();
	virtual void SetVehicleType(ASteerType type);
	virtual void Command_Elevate(float amount);
	virtual void Command_Rotate(float amount);
	virtual void Command_Translate(const Toshi::TVector2& amount);
	virtual void SetPosition(Toshi::TVector3& position);
	virtual AUnit* GetTargetedUnit() const;
	virtual Toshi::TVector3 GetPosition();
	virtual void GetPosition(Toshi::TVector3& position);
	virtual Toshi::TVector3 GetFacingDir();
	virtual void GetFacingDir(Toshi::TVector3& direction);
	virtual Toshi::TVector3 GetVelocity();
	virtual void GetVelocity(Toshi::TVector3& velocity);
	virtual Toshi::TVector3 GetMovementDir();
	virtual void GetMovementDir(Toshi::TVector3& direction);
	virtual float GetSpeed();
	virtual const ASteerTraits& GetTraits();
	virtual float GetSpeedRatio(); // of the maximum speed
	virtual float GetAngularVelocity();
	virtual bool SetSeekOffset(float offset);
	virtual float GetSpeedFromModifier(float modifier);
	virtual bool IsAvoidanceSteer();
	virtual bool HasQuaternionOrientation();
	virtual void GetOrientation(Toshi::TQuaternion& orientation);
	virtual void SetSpeed(float speed);
	virtual void SetDesiredSpeed(float speed);
	virtual void SetVelocity(const Toshi::TVector3& velocity);
	virtual void SetFacingDir(Toshi::TVector3& direction);
	virtual void SetPositionOffset(const Toshi::TVector3& offset);
	virtual bool DoesSupportSteerInteraction();
	virtual ASteerInteraction* GetCurrentSteerInteraction();
	virtual bool AssignSteerInteraction(ASteerInteraction* interaction); // takes it over, unless it returns false
	virtual bool CancelSteerInteraction();
	virtual unsigned char GetObstructFlags();
	virtual ASteerKinematics* GetSteerKinematics();

	bool Create(const Toshi::TVector3& position, AUnit& unit, int lod);
	bool Create(ASteer& other, int lod); // continues for the unit of another one
	bool Update(float time);
	bool HasArrived() const;
	void SetLOD(int oldLOD, int newLOD);

	AUnit& GetParentUnit() const;
	Toshi::TEmitter<ASteer, SteerEvent>& GetSteerEvent();

	// The part of the maximum speed to move at. False if it is negative.
	bool SetSpeedModifier(float modifier);
	float GetSpeedModifier() const;
	float GetCurrentFullSpeed();
	void SetToCurrentFullSpeed();
	void SetToCurrentFullDesiredSpeed();

	// False if this kind of steer can't do it.
	bool Command_SetTargetPoint(const Toshi::TVector3& target, const Toshi::TVector3* facing);
	bool Command_WanderPathfindingSpecific();
	bool Command_WanderLines();
	bool Command_SeekRandomly();
	bool Command_StandStill();
	bool Command_None();
	bool Command_SetTargetUnit(AUnit& unit, bool, bool, bool);
	bool Command_SetAvoidUnit(AUnit& unit, float distance, bool);
	bool Command_MaintainDistance(AUnit& unit, float distance);
	bool Command_SeekActionPoint(const AUnit& unit, const AActionPoint& point, bool);
	bool Command_SeekDrive(unsigned char drive);
	bool Command_FaceDirection(const Toshi::TVector3& direction);
	bool Command_SetPushed(const Toshi::TVector3& direction, float);
	bool Command_ConnectToRoadNetwork(ARoadPoint& point);
	bool Command_DisconnectFromRoadNetwork();
	bool Command_SetTargetRoadSegment(ARoadSegment& segment);
	bool Command_SetTargetBuilding(AUnitBuilding& building, AInteriorNetworkNames::NetworkTypes network);

	void Draw();
	float GetCollisionRadius();
	void ClearTarget();
	bool SetPosition(const Toshi::TVector3& position);
	void SetFacing(const Toshi::TVector3& facing);
	void StartSteeringEffect();
	void StopSteeringEffect();
	void SetLockToGround(bool isLocked);
	bool IsInBuilding(const AUnit& building) const;
	AUnitBuilding* GetCurrentlyInsideBuilding() const;
	bool IsOnRoadSegment(const ARoadSegment& segment) const;
	void RoadSegmentInvalidated(const ARoadSegment* segment);
	void RoadPointInvalidated(const ARoadPoint* point);
	const ARoadPoint* GetCurrentRoadPoint() const;
	const ARoadPoint* GetNextRoadPoint() const;
	const ARoadSegment* GetCurrentRoadSegment() const;

	static void TSTDCALL SetDebugFlag(unsigned int flag, bool isSet);
	static void TSTDCALL ToggleDebugFlag(unsigned int flag);

	static unsigned int sm_fDebugFlags;
	static float sm_fCohesionWeight;
	static float sm_fAllignmentWeight;
	static float sm_fSeparationWeight;
	static Toshi::TClass m_sClass;

protected:
	virtual bool Imp_Update(float time) = 0; // our name
	virtual bool Imp_HasArrived() const;
	virtual bool Imp_Command_SetTargetPoint(const Toshi::TVector3& target, const Toshi::TVector3* facing);
	virtual bool Imp_Command_WanderPathfindingSpecific();
	virtual bool Imp_Command_WanderLines();
	virtual bool Imp_Command_SeekRandomly();
	virtual bool Imp_Command_StandStill();
	virtual bool Imp_Command_None();
	virtual bool Imp_Command_SetTargetUnit(AUnit& unit, bool, bool, bool);
	virtual bool Imp_Command_SetAvoidUnit(AUnit& unit, float distance, bool);
	virtual bool Imp_Command_MaintainDistance(AUnit& unit, float distance);
	virtual bool Imp_Command_SeekActionPoint(const AUnit& unit, const AActionPoint& point, bool);
	virtual bool Imp_Command_SeekDrive(unsigned char drive);
	virtual bool Imp_Command_FaceDirection(const Toshi::TVector3& direction);
	virtual bool Imp_Command_SetPushed(const Toshi::TVector3& direction, float);
	virtual bool Imp_Command_ConnectToRoadNetwork(ARoadPoint& point);
	virtual bool Imp_Command_DisconnectFromRoadNetwork();
	virtual bool Imp_Command_SetTargetRoadSegment(ARoadSegment& segment);
	virtual bool Imp_Command_SetTargetBuilding(AUnitBuilding& building, AInteriorNetworkNames::NetworkTypes network);
	virtual void Imp_Draw();
	virtual void Imp_ChangedLOD(int lod);
	virtual float Imp_GetCollisionRadius();
	virtual void Imp_ClearTarget();
	virtual bool Imp_SetPosition(const Toshi::TVector3& position);
	virtual bool Imp_Create(const ASteerTraits& traits, const Toshi::TVector3& position, int lod);
	virtual bool Imp_Create(ASteer& other, int lod);
	virtual void Imp_SetFacing(const Toshi::TVector3& facing);
	virtual int Imp_GetMaxLOD() const;
	virtual void Imp_StartSteeringEffect();
	virtual void Imp_StopSteeringEffect();
	virtual void Imp_SetLockToGround(bool isLocked);
	virtual bool Imp_IsInBuilding(const AUnit& building) const;
	virtual AUnitBuilding* Imp_GetCurrentlyInsideBuilding() const;
	virtual bool Imp_IsOnRoadSegment(const ARoadSegment& segment) const;
	virtual void Imp_RoadSegmentInvalidated(const ARoadSegment* segment);
	virtual void Imp_RoadPointInvalidated(const ARoadPoint* point);
	virtual const ARoadPoint* Imp_GetCurrentRoadPoint() const;
	virtual const ARoadPoint* Imp_GetNextRoadPoint() const;
	virtual const ARoadSegment* Imp_GetCurrentRoadSegment() const;

	void SetOwner(AUnit& unit);
	void ValidateLOD(int& lod); // limits it to 0 up to the highest
	void SerialiseKinematics(ASaveData& data);
	ASteerKinematics* DeserialiseKinematics(ASaveData& data, const Toshi::TClass* type);

	// For a path from `from` to `to`: the direction back to the path, if the unit will be further than `tolerance`
	// from it, and whether it will be past the end.
	bool CalcPathFollowSteer(bool& isPastEnd, Toshi::TVector3& direction, const Toshi::TVector3& from,
	                         const Toshi::TVector3& to, float tolerance);
	// This one also turns a `direction` that points backwards.
	bool CalcPathFollowSteer2D(bool& isPastEnd, Toshi::TVector2& direction, const Toshi::TVector2& from,
	                           const Toshi::TVector2& to, float tolerance);
	Toshi::TVector2 GetRelativeToVehicle2D(const Toshi::TVector2& vector); // x to the side, y forwards

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TEmitter<ASteer, SteerEvent> m_oSteerEvent;
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
	float m_fSpeedModifier;
};

JPOG_ASSERT_SIZE(ASteer, 0x18);
