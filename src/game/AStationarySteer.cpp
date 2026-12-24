#include "game/AStationarySteer.h"

#include "game/AActionPoint.h"
#include "game/ASaveData.h"
#include "game/ASteerTraits.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AStationarySteer, ASteer)

AStationarySteer::AStationarySteer()
{
}

AStationarySteer::~AStationarySteer() = default;

bool AStationarySteer::Serialise(ASaveData& data, AUnit& unit, int index)
{
	ASteer::Serialise(data, unit, index);
	data.PutValue("Position", m_oPosition);
	data.PutValue("Facing", m_oFacing);
	return true;
}

bool AStationarySteer::Deserialise(ASaveData& data, AUnit& unit, int index)
{
	ASteer::Deserialise(data, unit, index);
	data.GetValue("Position", m_oPosition);
	data.GetValue("Facing", m_oFacing);
	return true;
}

void AStationarySteer::SetPosition(TVector3& position)
{
	m_oPosition = position;
}

void AStationarySteer::GetPosition(TVector3& position)
{
	position = m_oPosition;
}

TVector3 AStationarySteer::GetPosition()
{
	return m_oPosition;
}

void AStationarySteer::GetFacingDir(TVector3& direction)
{
	direction = m_oFacing;
}

TVector3 AStationarySteer::GetFacingDir()
{
	return m_oFacing;
}

void AStationarySteer::GetVelocity(TVector3& velocity)
{
	velocity = TVector3::VEC_ZERO;
}

TVector3 AStationarySteer::GetVelocity()
{
	return TVector3::VEC_ZERO;
}

void AStationarySteer::GetMovementDir(TVector3& direction)
{
	direction = TVector3::VEC_ZERO;
}

TVector3 AStationarySteer::GetMovementDir()
{
	return TVector3::VEC_ZERO;
}

float AStationarySteer::GetSpeed()
{
	return 0.0f;
}

float AStationarySteer::GetSpeedRatio()
{
	return 0.0f;
}

float AStationarySteer::GetAngularVelocity()
{
	return 0.0f;
}

bool AStationarySteer::SetSeekOffset(float)
{
	return false;
}

float AStationarySteer::GetSpeedFromModifier(float)
{
	return 0.0f;
}

bool AStationarySteer::IsAvoidanceSteer()
{
	return false;
}

void AStationarySteer::SetSpeed(float)
{
	return;
}

void AStationarySteer::SetDesiredSpeed(float)
{
	return;
}

void AStationarySteer::SetFacingDir(TVector3& facingDir)
{
	m_oFacing = facingDir;
}

bool AStationarySteer::Imp_Update(float)
{
	return false;
}

bool AStationarySteer::Imp_HasArrived() const
{
	return false;
}

bool AStationarySteer::Imp_Command_SetTargetPoint(const TVector3&, const TVector3*)
{
	return false;
}

bool AStationarySteer::Imp_Command_WanderPathfindingSpecific()
{
	return false;
}

bool AStationarySteer::Imp_Command_WanderLines()
{
	return false;
}

bool AStationarySteer::Imp_Command_SeekRandomly()
{
	return false;
}

bool AStationarySteer::Imp_Command_StandStill()
{
	return false;
}

bool AStationarySteer::Imp_Command_None()
{
	return false;
}

bool AStationarySteer::Imp_Command_SetTargetUnit(AUnit&, bool, bool, bool)
{
	return false;
}

bool AStationarySteer::Imp_Command_SetAvoidUnit(AUnit&, float, bool)
{
	return false;
}

bool AStationarySteer::Imp_Command_MaintainDistance(AUnit&, float)
{
	return false;
}

bool AStationarySteer::Imp_Command_SeekActionPoint(const AUnit&, const AActionPoint&, bool)
{
	return false;
}

bool AStationarySteer::Imp_Command_SeekDrive(unsigned char)
{
	return false;
}

bool AStationarySteer::Imp_Command_FaceDirection(const TVector3&)
{
	return false;
}

void AStationarySteer::Imp_Draw()
{
	return;
}

void AStationarySteer::Imp_ChangedLOD(int)
{
	return;
}

float AStationarySteer::Imp_GetCollisionRadius()
{
	return GetTraits().m_fRadius;
}

void AStationarySteer::Imp_ClearTarget()
{
	return;
}

bool AStationarySteer::Imp_SetPosition(const TVector3& position)
{
	m_oPosition = position;
	return true;
}

bool AStationarySteer::Imp_Create(ASteer& steer, int)
{
	steer.GetPosition(m_oPosition);
	steer.GetFacingDir(m_oFacing);
	return true;
}

bool AStationarySteer::Imp_Create(const ASteerTraits&, const TVector3& position, int)
{
	m_oPosition = position;
	m_oFacing = TVector3::VEC_POSX;
	return true;
}

void AStationarySteer::Imp_SetFacing(const TVector3& facing)
{
	m_oFacing = facing;
}

int AStationarySteer::Imp_GetMaxLOD() const
{
	return 0;
}

void AStationarySteer::Imp_StartSteeringEffect()
{
	return;
}

void AStationarySteer::Imp_StopSteeringEffect()
{
	return;
}
