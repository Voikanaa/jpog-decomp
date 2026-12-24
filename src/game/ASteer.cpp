#include "game/ASteer.h"

#include "game/ASaveData.h"
#include "game/ASteerKinematics.h"
#include "game/ASteerTraits.h"
#include "game/UnitLink.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_ABSTRACT_CLASS(ASteer, TObject)

unsigned int ASteer::sm_fDebugFlags = 0;
float ASteer::sm_fCohesionWeight = 1.0f;
float ASteer::sm_fAllignmentWeight = 7.0f;
float ASteer::sm_fSeparationWeight = 3.0f;

ASteer::ASteer() : m_oSteerEvent(this), m_fSpeedModifier(1.0f)
{
}

ASteer::ASteer(const ASteer& other) : TObject(), m_oSteerEvent(this), m_fSpeedModifier(other.m_fSpeedModifier)
{
}

ASteer::~ASteer() = default;

bool ASteer::Create(const TVector3& position, AUnit& unit, int lod)
{
	ValidateLOD(lod);
	SetOwner(unit);
	return Imp_Create(jpog::GetUnitSteerTraits(unit), position, lod);
}

bool ASteer::Create(ASteer& other, int lod)
{
	ValidateLOD(lod);
	SetOwner(other.GetParentUnit());
	m_fSpeedModifier = other.m_fSpeedModifier;
	return Imp_Create(other, lod);
}

void ASteer::SetOwner(AUnit& unit)
{
	m_pUnit = jpog::GetUnitProxy(unit);
}

AUnit& ASteer::GetParentUnit() const
{
	return *m_pUnit->GetUnit();
}

Toshi::TEmitter<ASteer, ASteer::SteerEvent>& ASteer::GetSteerEvent()
{
	return m_oSteerEvent;
}

bool ASteer::Serialise(ASaveData& data, AUnit&, int)
{
	data.PutValue("SpeedModifier", m_fSpeedModifier);
	return true;
}

bool ASteer::Deserialise(ASaveData& data, AUnit& unit, int)
{
	SetOwner(unit);
	data.GetValue("SpeedModifier", m_fSpeedModifier);
	return true;
}

void ASteer::PostDeserialiseLink()
{
}

void ASteer::SerialiseKinematics(ASaveData& data)
{
	data.StartSubSection("SteerKinematics");
	GetSteerKinematics()->Serialise(data);
	data.EndSubSection("SteerKinematics");
}

ASteerKinematics* ASteer::DeserialiseKinematics(ASaveData& data, const TClass* type)
{
	data.StartSubSection("SteerKinematics");
	auto* kinematics = static_cast<ASteerKinematics*>(type->CreateObject());
	kinematics->Deserialise(data, GetTraits());
	data.EndSubSection("SteerKinematics");
	return kinematics;
}

bool ASteer::Update(float time)
{
	return Imp_Update(time);
}

bool ASteer::HasArrived() const
{
	return Imp_HasArrived();
}

void ASteer::SetLOD(int oldLOD, int newLOD)
{
	const int highest = Imp_GetMaxLOD();
	oldLOD = std::min(oldLOD, highest);
	newLOD = std::min(newLOD, highest);
	if (newLOD != oldLOD)
		Imp_ChangedLOD(newLOD);
}

void ASteer::ValidateLOD(int& lod)
{
	const int highest = Imp_GetMaxLOD();
	lod = std::max(lod, 0);
	lod = std::min(lod, highest);
}

ASteer::ASteerType ASteer::GetVehicleType()
{
	return static_cast<ASteerType>(0);
}

void ASteer::SetVehicleType(ASteerType)
{
}

void ASteer::Command_Elevate(float)
{
}

void ASteer::Command_Rotate(float)
{
}

void ASteer::Command_Translate(const TVector2&)
{
}

TVector3 ASteer::GetPosition()
{
	return GetSteerKinematics()->GetPosition();
}

void ASteer::GetPosition(TVector3& position)
{
	position = GetSteerKinematics()->GetPosition();
}

TVector3 ASteer::GetFacingDir()
{
	return GetSteerKinematics()->GetFacingDir();
}

void ASteer::GetFacingDir(TVector3& direction)
{
	direction = GetSteerKinematics()->GetFacingDir();
}

TVector3 ASteer::GetVelocity()
{
	return GetSteerKinematics()->GetVelocity();
}

void ASteer::GetVelocity(TVector3& velocity)
{
	velocity = GetSteerKinematics()->GetVelocity();
}

TVector3 ASteer::GetMovementDir()
{
	return GetSteerKinematics()->GetMovementDir();
}

void ASteer::GetMovementDir(TVector3& direction)
{
	direction = GetMovementDir();
}

float ASteer::GetSpeed()
{
	return GetSteerKinematics()->GetSpeed();
}

float ASteer::GetAngularVelocity()
{
	return GetSteerKinematics()->GetAngularVelocity();
}

const ASteerTraits& ASteer::GetTraits()
{
	return jpog::GetUnitSteerTraits(GetParentUnit());
}

float ASteer::GetSpeedRatio()
{
	return GetSteerKinematics()->GetSpeedRatio();
}

float ASteer::GetSpeedFromModifier(float modifier)
{
	return GetSteerKinematics()->GetSpeedFromModifier(modifier);
}

bool ASteer::SetSeekOffset(float offset)
{
	return GetSteerKinematics()->SetSeekOffset(offset);
}

void ASteer::SetPosition(TVector3& position)
{
	GetSteerKinematics()->SetPosition(position);
}

void ASteer::SetFacingDir(TVector3& direction)
{
	GetSteerKinematics()->SetFacing(direction);
}

void ASteer::SetSpeed(float speed)
{
	GetSteerKinematics()->SetSpeed(speed);
}

void ASteer::SetDesiredSpeed(float speed)
{
	GetSteerKinematics()->SetDesiredSpeed(speed);
}

void ASteer::SetVelocity(const TVector3&)
{
}

void ASteer::SetPositionOffset(const TVector3&)
{
}

bool ASteer::HasQuaternionOrientation()
{
	return false;
}

void ASteer::GetOrientation(TQuaternion&)
{
}

bool ASteer::IsAvoidanceSteer()
{
	return true;
}

AUnit* ASteer::GetTargetedUnit() const
{
	return nullptr;
}

unsigned char ASteer::GetObstructFlags()
{
	return 0;
}

ASteerKinematics* ASteer::GetSteerKinematics()
{
	return nullptr;
}

bool ASteer::DoesSupportSteerInteraction()
{
	return false;
}

ASteerInteraction* ASteer::GetCurrentSteerInteraction()
{
	return nullptr;
}

bool ASteer::AssignSteerInteraction(ASteerInteraction*)
{
	return false;
}

bool ASteer::CancelSteerInteraction()
{
	return false;
}

bool ASteer::SetSpeedModifier(float modifier)
{
	if (modifier < 0.0f)
		return false;
	m_fSpeedModifier = modifier;
	return true;
}

float ASteer::GetSpeedModifier() const
{
	return m_fSpeedModifier;
}

float ASteer::GetCurrentFullSpeed()
{
	return GetSpeedFromModifier(m_fSpeedModifier);
}

void ASteer::SetToCurrentFullSpeed()
{
	SetSpeed(GetSpeedFromModifier(m_fSpeedModifier));
}

void ASteer::SetToCurrentFullDesiredSpeed()
{
	SetDesiredSpeed(GetSpeedFromModifier(m_fSpeedModifier));
}

void TSTDCALL ASteer::SetDebugFlag(unsigned int flag, bool isSet)
{
	if (isSet)
		sm_fDebugFlags |= flag;
	else
		sm_fDebugFlags &= ~flag;
}

void TSTDCALL ASteer::ToggleDebugFlag(unsigned int flag)
{
	SetDebugFlag(flag, (sm_fDebugFlags & flag) == 0);
}

// The original looks one second ahead.

bool ASteer::CalcPathFollowSteer(bool& isPastEnd, TVector3& direction, const TVector3& from, const TVector3& to,
                                 float tolerance)
{
	TVector3 path = to - from;
	const float length = path.Magnitude();
	path.Divide(length);
	const TVector3 position = GetPosition() + GetVelocity() - from;
	const float distance = TVector3::DotProduct(position, path);
	const TVector3 onPath = path * distance;
	isPastEnd = !(tolerance >= distance - length);
	const TVector3 toPath = onPath - position;
	const float distanceToPath = toPath.Magnitude();
	if (tolerance >= distanceToPath)
		return false;
	direction = toPath / distanceToPath;
	return true;
}

bool ASteer::CalcPathFollowSteer2D(bool& isPastEnd, TVector2& direction, const TVector2& from, const TVector2& to,
                                   float tolerance)
{
	const TVector2 path = to - from;
	const float length = path.Magnitude();
	TVector2 forwards = path;
	forwards.Divide(length);
	const TVector3 position3D = GetPosition();
	const TVector3 velocity3D = GetVelocity();
	const TVector2 position = TVector2(position3D.x, position3D.z) + TVector2(velocity3D.x, velocity3D.z) - from;
	const float distance = TVector2::DotProduct(position, forwards);
	const TVector2 onPath = forwards * distance;
	isPastEnd = !(tolerance >= distance - length);
	const TVector2 toPath = onPath - position;
	const float distanceToPath = toPath.Magnitude();
	if (!(TVector2::DotProduct(path, direction) >= 0.0f))
	{
		direction = path;
		direction.Normalise();
		direction.SetPerpendicular();
		direction.Negate();
		return true;
	}
	if (tolerance >= distanceToPath)
		return false;
	direction = toPath / distanceToPath;
	return true;
}

TVector2 ASteer::GetRelativeToVehicle2D(const TVector2& vector)
{
	const TVector3 facing = GetFacingDir();
	TVector2 forwards(facing.x, facing.z);
	forwards.Normalise();
	TVector2 sideways = forwards;
	sideways.SetPerpendicular();
	return TVector2(TVector2::DotProduct(sideways, vector), TVector2::DotProduct(forwards, vector));
}

// Commands and questions that go to the derived classes.

bool ASteer::Command_SetTargetPoint(const TVector3& target, const TVector3* facing)
{
	return Imp_Command_SetTargetPoint(target, facing);
}

bool ASteer::Command_WanderPathfindingSpecific()
{
	return Imp_Command_WanderPathfindingSpecific();
}

bool ASteer::Command_WanderLines()
{
	return Imp_Command_WanderLines();
}

bool ASteer::Command_SeekRandomly()
{
	return Imp_Command_SeekRandomly();
}

bool ASteer::Command_StandStill()
{
	return Imp_Command_StandStill();
}

bool ASteer::Command_None()
{
	return Imp_Command_None();
}

bool ASteer::Command_SetTargetUnit(AUnit& unit, bool option1, bool option2, bool option3)
{
	return Imp_Command_SetTargetUnit(unit, option1, option2, option3);
}

bool ASteer::Command_SetAvoidUnit(AUnit& unit, float distance, bool option1)
{
	return Imp_Command_SetAvoidUnit(unit, distance, option1);
}

bool ASteer::Command_MaintainDistance(AUnit& unit, float distance)
{
	return Imp_Command_MaintainDistance(unit, distance);
}

bool ASteer::Command_SeekActionPoint(const AUnit& unit, const AActionPoint& point, bool option1)
{
	return Imp_Command_SeekActionPoint(unit, point, option1);
}

bool ASteer::Command_SeekDrive(unsigned char drive)
{
	return Imp_Command_SeekDrive(drive);
}

bool ASteer::Command_FaceDirection(const TVector3& direction)
{
	return Imp_Command_FaceDirection(direction);
}

bool ASteer::Command_SetPushed(const TVector3& direction, float strength)
{
	return Imp_Command_SetPushed(direction, strength);
}

bool ASteer::Command_ConnectToRoadNetwork(ARoadPoint& point)
{
	return Imp_Command_ConnectToRoadNetwork(point);
}

bool ASteer::Command_DisconnectFromRoadNetwork()
{
	return Imp_Command_DisconnectFromRoadNetwork();
}

bool ASteer::Command_SetTargetRoadSegment(ARoadSegment& segment)
{
	return Imp_Command_SetTargetRoadSegment(segment);
}

bool ASteer::Command_SetTargetBuilding(AUnitBuilding& building, AInteriorNetworkNames::NetworkTypes network)
{
	return Imp_Command_SetTargetBuilding(building, network);
}

void ASteer::Draw()
{
	Imp_Draw();
}

float ASteer::GetCollisionRadius()
{
	return Imp_GetCollisionRadius();
}

void ASteer::ClearTarget()
{
	Imp_ClearTarget();
}

bool ASteer::SetPosition(const TVector3& position)
{
	return Imp_SetPosition(position);
}

void ASteer::SetFacing(const TVector3& facing)
{
	Imp_SetFacing(facing);
}

void ASteer::StartSteeringEffect()
{
	Imp_StartSteeringEffect();
}

void ASteer::StopSteeringEffect()
{
	Imp_StopSteeringEffect();
}

void ASteer::SetLockToGround(bool isLocked)
{
	Imp_SetLockToGround(isLocked);
}

bool ASteer::IsInBuilding(const AUnit& building) const
{
	return Imp_IsInBuilding(building);
}

AUnitBuilding* ASteer::GetCurrentlyInsideBuilding() const
{
	return Imp_GetCurrentlyInsideBuilding();
}

bool ASteer::IsOnRoadSegment(const ARoadSegment& segment) const
{
	return Imp_IsOnRoadSegment(segment);
}

void ASteer::RoadSegmentInvalidated(const ARoadSegment* segment)
{
	Imp_RoadSegmentInvalidated(segment);
}

void ASteer::RoadPointInvalidated(const ARoadPoint* point)
{
	Imp_RoadPointInvalidated(point);
}

const ARoadPoint* ASteer::GetCurrentRoadPoint() const
{
	return Imp_GetCurrentRoadPoint();
}

const ARoadPoint* ASteer::GetNextRoadPoint() const
{
	return Imp_GetNextRoadPoint();
}

const ARoadSegment* ASteer::GetCurrentRoadSegment() const
{
	return Imp_GetCurrentRoadSegment();
}

// Without a derived class nothing can be done, except being pushed.

bool ASteer::Imp_HasArrived() const
{
	return false;
}

bool ASteer::Imp_Command_SetTargetPoint(const TVector3&, const TVector3*)
{
	return false;
}

bool ASteer::Imp_Command_WanderPathfindingSpecific()
{
	return false;
}

bool ASteer::Imp_Command_WanderLines()
{
	return false;
}

bool ASteer::Imp_Command_SeekRandomly()
{
	return false;
}

bool ASteer::Imp_Command_StandStill()
{
	return false;
}

bool ASteer::Imp_Command_None()
{
	return false;
}

bool ASteer::Imp_Command_SetTargetUnit(AUnit&, bool, bool, bool)
{
	return false;
}

bool ASteer::Imp_Command_SetAvoidUnit(AUnit&, float, bool)
{
	return false;
}

bool ASteer::Imp_Command_MaintainDistance(AUnit&, float)
{
	return false;
}

bool ASteer::Imp_Command_SeekActionPoint(const AUnit&, const AActionPoint&, bool)
{
	return false;
}

bool ASteer::Imp_Command_SeekDrive(unsigned char)
{
	return false;
}

bool ASteer::Imp_Command_FaceDirection(const TVector3&)
{
	return false;
}

bool ASteer::Imp_Command_SetPushed(const TVector3&, float)
{
	return true;
}

bool ASteer::Imp_Command_ConnectToRoadNetwork(ARoadPoint&)
{
	return false;
}

bool ASteer::Imp_Command_DisconnectFromRoadNetwork()
{
	return false;
}

bool ASteer::Imp_Command_SetTargetRoadSegment(ARoadSegment&)
{
	return false;
}

bool ASteer::Imp_Command_SetTargetBuilding(AUnitBuilding&, AInteriorNetworkNames::NetworkTypes)
{
	return false;
}

void ASteer::Imp_Draw()
{
}

void ASteer::Imp_ChangedLOD(int)
{
}

float ASteer::Imp_GetCollisionRadius()
{
	return 0.0f;
}

void ASteer::Imp_ClearTarget()
{
}

bool ASteer::Imp_SetPosition(const TVector3&)
{
	return false;
}

bool ASteer::Imp_Create(const ASteerTraits&, const TVector3&, int)
{
	return false;
}

bool ASteer::Imp_Create(ASteer&, int)
{
	return false;
}

void ASteer::Imp_SetFacing(const TVector3&)
{
}

int ASteer::Imp_GetMaxLOD() const
{
	return 0;
}

void ASteer::Imp_StartSteeringEffect()
{
}

void ASteer::Imp_StopSteeringEffect()
{
}

void ASteer::Imp_SetLockToGround(bool)
{
}

bool ASteer::Imp_IsInBuilding(const AUnit&) const
{
	return false;
}

AUnitBuilding* ASteer::Imp_GetCurrentlyInsideBuilding() const
{
	return nullptr;
}

bool ASteer::Imp_IsOnRoadSegment(const ARoadSegment&) const
{
	return false;
}

void ASteer::Imp_RoadSegmentInvalidated(const ARoadSegment*)
{
}

void ASteer::Imp_RoadPointInvalidated(const ARoadPoint*)
{
}

const ARoadPoint* ASteer::Imp_GetCurrentRoadPoint() const
{
	return nullptr;
}

const ARoadPoint* ASteer::Imp_GetNextRoadPoint() const
{
	return nullptr;
}

const ARoadSegment* ASteer::Imp_GetCurrentRoadSegment() const
{
	return nullptr;
}
