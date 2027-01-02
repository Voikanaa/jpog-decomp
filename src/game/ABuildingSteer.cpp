#include "game/ABuildingSteer.h"

#include "common/layout.h"
#include "game/AAnimatableObject.h"
#include "game/ABuildingExit.h"
#include "game/AConstants.h"
#include "game/AInteriorNetwork.h"
#include "game/AParkManager.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ASaveData.h"
#include "game/ASteerKinematics2D.h"
#include "game/ASteerTraits.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AVisibleUnit.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ABuildingSteer, ASteer)

const TClass& ABuildingSteer::scm_rKinematicsLOD_0 = ASteerKinematics2D::m_sClass;
const TClass& ABuildingSteer::scm_rKinematicsLOD_1 = ASteerKinematics2D::m_sClass;
const int ABuildingSteer::scm_iMaxLOD = 0;
const float ABuildingSteer::scm_fSpeedVariety = 0.1f;

namespace
{

// Our names.
constexpr float DEFAULT_SPEED = 1.7f;
constexpr float SMOOTH_START_TIME = 0.5f;
constexpr float SMOOTH_END_TIME = 0.25f;

TVector3 GetRoadPosition(const ARoadPoint& point)
{
	const ARoadPoint::RoadPosition& position = point.GetPosition();
	return TVector3(static_cast<float>(position.m_sX), 0.0f, static_cast<float>(position.m_sZ));
}

AInteriorPath* GetPath(AUnitBuilding& building, const AInteriorLink& link)
{
	return building.GetInteriorNetworkForIndex(link.m_iNetwork).GetPath(link.m_iPath);
}

} // namespace

ABuildingSteer::ABuildingSteer()
    : m_pKinematics(nullptr), m_pBuilding(nullptr), m_pExitRoadPoint(nullptr), m_eState(STATE_ENTERING),
      m_vStartPosition(TVector3::VEC_ZERO), m_vStartDirection(TVector3::VEC_ZERO)
{
}

ABuildingSteer::~ABuildingSteer()
{
	if (m_pInteraction)
	{
		m_pInteraction->CancelInteraction(this);
		static_cast<AVisibleUnit&>(GetParentUnit()).GetAnimatableObject()->SetAutoBlend(true);
	}
	if (m_eState == STATE_ON_PATH && !m_pBuilding->IsDying() && m_oUser.GetCurrentPath())
		m_oUser.GetCurrentPath()->RemoveUser(*m_pBuilding, GetParentUnit(), m_oUser);
	delete m_pKinematics;
}

bool ABuildingSteer::Create(AUnit& unit, int lod, AUnitBuilding& building, ABuildingExit& exit, AInteriorLink& link)
{
	SetOwner(unit);
	ValidateLOD(lod);
	ASteer* oldSteer = unit.GetSteerPointer();
	AInteriorPath* path = GetPath(building, link);
	m_oUser.SetInitialPath(path);
	m_pBuilding = &building;
	m_pKinematics = static_cast<ASteerKinematics*>(GetKinematicsClassForLod(lod)->CreateObject());

	bool isCreated;
	float speedModifier = 1.0f;
	if (oldSteer)
	{
		isCreated = m_pKinematics->Create(*oldSteer);
		speedModifier = oldSteer->GetSpeedModifier();
	}
	else
		isCreated = m_pKinematics->Create(TVector3::VEC_ZERO, TVector3::VEC_POSX, GetTraits(), 0.0f);
	SetSpeedModifier(speedModifier);

	if (!exit.IsFlagSnapToStart())
	{
		m_eState = STATE_ENTERING;
		return isCreated;
	}
	m_eState = STATE_AT_START;
	path->GetPathStartPosition(*m_pBuilding, m_vStartPosition, m_vStartDirection);
	m_pKinematics->SetPosition(m_vStartPosition);
	m_pKinematics->SetFacing(m_vStartDirection);
	m_pKinematics->SetLockToGround(path->IsPathOnGround());
	m_pKinematics->SetPinnedPosition(true);
	return isCreated;
}

// Saved games

bool ABuildingSteer::Serialise(ASaveData& data, AUnit& unit, int lod)
{
	ASteer::Serialise(data, unit, lod);
	SerialiseKinematics(data);
	AUnitManager::GetUnitManager()->SerialiseUnitPtr(data, m_pBuilding);
	AParkManager::GetRoadNetwork()->SerialiseRoadPointPtr(data, m_pExitRoadPoint);
	data.PutValue("InteriorState", static_cast<int>(m_eState));
	data.StartSubSection("UserData");
	m_oUser.Serialise(data, *m_pBuilding);
	data.EndSubSection("UserData");
	return true;
}

JPOG_NO_SANITIZE_POINTER_VALUE bool ABuildingSteer::Deserialise(ASaveData& data, AUnit& unit, int lod)
{
	ASteer::Deserialise(data, unit, lod);
	m_pKinematics = DeserialiseKinematics(data, GetKinematicsClassForLod(lod));
	AUnit* building = nullptr;
	AUnitManager::GetUnitManager()->DeserialiseUnitPtr(data, building);
	m_pBuilding = static_cast<AUnitBuilding*>(building); // not a real pointer yet
	AParkManager::GetRoadNetwork()->DeserialiseRoadPointPtr(data, m_pExitRoadPoint);
	int state = STATE_ENTERING;
	data.GetValue("InteriorState", state);
	m_eState = static_cast<InteriorState>(state);
	data.StartSubSection("UserData");
	m_oUser.Deserialise(data);
	data.EndSubSection("UserData");
	return true;
}

JPOG_NO_SANITIZE_POINTER_VALUE void ABuildingSteer::PostDeserialiseLink()
{
	AUnit* building = m_pBuilding;
	AUnitManager::GetUnitManager()->PostDeserialiseLinkUnitPtr(building);
	m_pBuilding = static_cast<AUnitBuilding*>(building);
	m_oUser.PostDeserialiseLink(*m_pBuilding);
	if (m_eState == STATE_WAITING || m_eState == STATE_ON_PATH)
		m_oUser.GetCurrentPath()->GetPathStartPosition(*m_pBuilding, m_vStartPosition, m_vStartDirection);
}

// Interactions, which stop the movement

bool ABuildingSteer::DoesSupportSteerInteraction()
{
	return true;
}

ASteerInteraction* ABuildingSteer::GetCurrentSteerInteraction()
{
	return m_pInteraction.Get();
}

bool ABuildingSteer::AssignSteerInteraction(ASteerInteraction* interaction)
{
	if (m_pInteraction)
		return false;
	m_pInteraction = interaction;
	return true;
}

bool ABuildingSteer::CancelSteerInteraction()
{
	if (!m_pInteraction)
		return false;
	m_pInteraction = nullptr;
	SetDesiredSpeed(GetSpeedFromModifier(GetSpeedModifier()));
	return true;
}

// Movement

bool ABuildingSteer::Imp_Update(float time)
{
	if (m_pInteraction)
	{
		m_pKinematics->SetSpeed(0.0f);
		m_pInteraction->UpdateCheckFinished(time, this);
		m_pKinematics->Update(time, nullptr);
		return true;
	}

	if (m_eState == STATE_ENTERING || m_eState == STATE_AT_START)
	{
		SetDesiredSpeed(GetSpeedFromModifier(GetSpeedModifier()));
		m_eState = m_eState == STATE_ENTERING ? STATE_TO_START : STATE_WAITING;
	}
	const TVector3 start = m_pKinematics->GetPosition();
	const auto startPath = [this](AInteriorPath& path)
	{
		m_vStartPosition = m_pKinematics->GetPosition();
		m_vStartDirection = m_pKinematics->GetFacingDir();
		m_pKinematics->SetLockToGround(path.IsPathOnGround());
	};

	AUnit& unit = GetParentUnit();
	if (m_eState == STATE_TO_START)
	{
		AInteriorPath& path = *m_oUser.GetCurrentPath();
		TVector3 position;
		TVector3 direction;
		path.GetPathStartPosition(*m_pBuilding, position, direction);
		const float step = m_pKinematics->GetSpeed() * time;
		const float stopDistance = AConstants::GetFloatConstant(AConstantTypes::BuildingSteerGoalStopDistSq);
		const float distance = std::max(
		    step * step, stopDistance + AConstants::GetFloatConstant(AConstantTypes::BuildingSteerGoalStopDistMargin));
		if (m_pKinematics->SeekFacing(position, direction, distance, stopDistance))
		{
			startPath(path);
			m_pKinematics->SetPinnedPosition(true);
			m_eState = STATE_WAITING;
		}
	}

	if (m_eState == STATE_WAITING)
	{
		AInteriorPath& path = *m_oUser.GetCurrentPath();
		if (path.IsPathAvailable(*m_pBuilding, unit, m_oUser))
		{
			// The part of the time that it needs to get to the start.
			TVector3 position;
			TVector3 direction;
			path.GetPathStartPosition(*m_pBuilding, position, direction);
			const float distance = TVector3::Distance(position, m_pKinematics->GetPosition());
			const float speed = GetSpeed();
			const bool isThere = speed < TMath::FLOATEPSILON || path.IsSmoothStart();
			path.AddUser(*m_pBuilding, unit, m_oUser, isThere ? 0.0f : std::min(distance / speed, time));
			SetSpeed(GetSpeedFromModifier(GetSpeedModifier()));
			m_eState = STATE_ON_PATH;
		}
		else
			m_pKinematics->SetSpeed(0.0f);
	}

	if (m_eState == STATE_ON_PATH)
	{
		float timeLeft = time;
		UpdatePosition(timeLeft, start);
		AInteriorPath& path = *m_oUser.GetCurrentPath();
		if (path.IsUserAtEnd(*m_pBuilding, unit, m_oUser))
		{
			if (path.IsAnyNextPaths())
			{
				AInteriorPath* next = nullptr;
				if (path.AcquireNextPath(*m_pBuilding, unit, m_oUser, next))
				{
					startPath(*next);
					path.RemoveUser(*m_pBuilding, unit, m_oUser);
					next->AddUser(*m_pBuilding, unit, m_oUser, 0.0f);
					UpdatePosition(timeLeft, start);
				}
				else
					path.QueueUser(unit, m_oUser);
			}
			else if (path.IsConnectedToLinkedBuilding())
			{
				AUnitBuilding* linked = m_pBuilding->GetLinkedBuilding();
				AInteriorPath* next = path.GetLinkedBuildingPath(*m_pBuilding, *linked);
				if (next->IsPathAvailable(*linked, unit, m_oUser))
				{
					path.RemoveUser(*m_pBuilding, unit, m_oUser);
					m_pBuilding = linked;
					next->AddUser(*m_pBuilding, unit, m_oUser, 0.0f);
					m_pKinematics->SetLockToGround(next->IsPathOnGround());
					UpdatePosition(timeLeft, start);
				}
				else
					path.QueueUser(unit, m_oUser);
			}
			else if (path.IsDieAtEnd() || path.GetNetworkType(*m_pBuilding) == AInteriorNetworkNames::NETWORK_EXIT)
			{
				// This deletes the steer.
				m_pBuilding->UnitExitBuilding(unit, static_cast<AUnit::LeaveBuildingReason>(1));
				unit.UnitExitPark();
				return true;
			}
			else
			{
				path.RemoveUser(*m_pBuilding, unit, m_oUser);
				m_eState = STATE_TO_ROAD;
				SetDesiredSpeed(GetSpeedFromModifier(GetSpeedModifier()));
				const int exit = path.GetEndBuildingExitIndex();
				if (exit != -1)
				{
					m_pExitRoadPoint = m_pBuilding->GetBuildingExitForIndex(exit)->GetRoadPoint();
					if (!m_pExitRoadPoint)
					{
						m_pBuilding->UnitExitBuilding(unit, static_cast<AUnit::LeaveBuildingReason>(0));
						return true;
					}
				}
				if (!m_pExitRoadPoint)
				{
					m_pExitRoadPoint = ARoadNetwork::GetRoadNetwork()->GetClosestRoadPoint(m_pKinematics->GetPosition(),
					                                                                       TMath::MAXFLOAT);
				}
				m_pKinematics->SetLockToGround(true);
				m_pKinematics->SetPinnedPosition(false);
			}
		}
		else if (path.IsExitInEmergency() && AParkManager::GetParkManager()->IsEmergencyMode())
		{
			if (ARoadPoint* point = m_pBuilding->GetFirstRoadPoint())
			{
				m_pExitRoadPoint = point;
				m_pKinematics->SetLockToGround(true);
				m_pKinematics->SetPinnedPosition(false);
				path.RemoveUser(*m_pBuilding, unit, m_oUser);
				m_eState = STATE_TO_ROAD;
			}
		}
		const float speed = TVector3::Distance(start, m_pKinematics->GetPosition()) / time;
		m_pKinematics->SetSpeed(std::min(speed, GetSpeedFromModifier(GetSpeedModifier())));
	}
	else if (m_eState == STATE_TO_ROAD)
	{
		SetDesiredSpeed(GetSpeedFromModifier(GetSpeedModifier()));
		if (m_pKinematics->Seek(GetRoadPosition(*m_pExitRoadPoint)))
		{
			m_eState = STATE_ON_ROAD;
			m_pBuilding->UnitExitBuilding(unit, static_cast<AUnit::LeaveBuildingReason>(0)); // deletes the steer
			return true;
		}
	}
	m_pKinematics->Update(time, nullptr);
	return true;
}

void ABuildingSteer::UpdatePosition(float& time, const TVector3& start)
{
	AInteriorPath& path = *m_oUser.GetCurrentPath();
	TVector3 position = m_pKinematics->GetPosition();
	TVector3 direction = m_pKinematics->GetFacingDir();
	float speed = GetSpeedFromModifier(GetSpeedModifier());
	if (speed < TMath::FLOATEPSILON)
		speed = DEFAULT_SPEED;
	const float oldTime = time;
	path.UpdateUser(*m_pBuilding, GetParentUnit(), m_oUser, time, speed, position, direction);

	if (path.IsSmoothStart())
	{
		// From where it was, instead of jumping to the path.
		const float pathTime = path.GetTimeFromStart(m_oUser);
		if (pathTime <= SMOOTH_START_TIME)
		{
			TVector3 midPosition;
			TVector3 midDirection;
			path.GetPathMidPosition(*m_pBuilding, SMOOTH_START_TIME, midPosition, midDirection);
			position.Lerp(m_vStartPosition, midPosition, pathTime / SMOOTH_START_TIME);
			direction.Lerp(m_vStartDirection, midDirection, pathTime / SMOOTH_START_TIME);
			direction.Normalise();
		}
	}
	else if (path.IsSmoothEnd())
	{
		// Down to the ground.
		const float pathTime = path.GetTimeToEnd(m_oUser);
		if (pathTime <= SMOOTH_END_TIME)
		{
			TVector3 ground = position;
			AParkManager::GetTerrain()->SafeGetHeight(ground);
			position.y = (-ground.y + position.y) * pathTime / SMOOTH_END_TIME + ground.y;
		}
	}
	m_pKinematics->SetPosition(position);
	m_pKinematics->SetFacing(direction);

	const float distance = TVector3::Distance(start, position);
	const float usedTime = -time + oldTime;
	if (usedTime > 0.0f)
		m_pKinematics->SetSpeed(std::min(distance / usedTime, GetSpeedFromModifier(GetSpeedModifier())));
}

const TClass* ABuildingSteer::GetKinematicsClassForLod(int lod)
{
	return lod == 0 ? &scm_rKinematicsLOD_0 : &scm_rKinematicsLOD_1;
}

void ABuildingSteer::ProcessWander(float)
{
}

ASteerKinematics* ABuildingSteer::GetSteerKinematics()
{
	return m_pKinematics;
}

AUnitBuilding& ABuildingSteer::GetBuilding() const
{
	return *m_pBuilding;
}

AInteriorNetworkNames::NetworkTypes ABuildingSteer::GetNetworkType()
{
	AInteriorPath* path = m_oUser.GetCurrentPath();
	return path ? path->GetNetworkType(*m_pBuilding) : AInteriorNetworkNames::NETWORK_NONE;
}

const ARoadPoint* ABuildingSteer::GetExitRoadPoint() const
{
	return m_pExitRoadPoint;
}

const ARoadPoint* ABuildingSteer::Imp_GetCurrentRoadPoint() const
{
	return m_eState == STATE_ON_ROAD ? m_pExitRoadPoint : nullptr;
}

bool ABuildingSteer::Imp_IsInBuilding(const AUnit& building) const
{
	return m_pBuilding == &building;
}

AUnitBuilding* ABuildingSteer::Imp_GetCurrentlyInsideBuilding() const
{
	return m_pBuilding;
}

void ABuildingSteer::Imp_SetFacing(const TVector3& facing)
{
	m_pKinematics->SetFacing(facing);
}

int ABuildingSteer::Imp_GetMaxLOD() const
{
	return scm_iMaxLOD;
}

float ABuildingSteer::Imp_GetCollisionRadius()
{
	return GetTraits().m_fRadius;
}

// The unit can't be told where to go, it has to follow the paths.

bool ABuildingSteer::Imp_HasArrived() const
{
	return false;
}

bool ABuildingSteer::Imp_Command_SetTargetPoint(const TVector3&, const TVector3*)
{
	return false;
}

bool ABuildingSteer::Imp_Command_WanderPathfindingSpecific()
{
	return false;
}

bool ABuildingSteer::Imp_Command_WanderLines()
{
	return false;
}

bool ABuildingSteer::Imp_Command_SeekRandomly()
{
	return false;
}

bool ABuildingSteer::Imp_Command_StandStill()
{
	return false;
}

bool ABuildingSteer::Imp_Command_None()
{
	return false;
}

bool ABuildingSteer::Imp_Command_SetTargetUnit(AUnit&, bool, bool, bool)
{
	return false;
}

bool ABuildingSteer::Imp_Command_SetAvoidUnit(AUnit&, float, bool)
{
	return false;
}

bool ABuildingSteer::Imp_Command_MaintainDistance(AUnit&, float)
{
	return false;
}

bool ABuildingSteer::Imp_Command_SeekActionPoint(const AUnit&, const AActionPoint&, bool)
{
	return false;
}

bool ABuildingSteer::Imp_Command_SeekDrive(unsigned char)
{
	return false;
}

bool ABuildingSteer::Imp_Command_FaceDirection(const TVector3&)
{
	return false;
}

bool ABuildingSteer::Imp_SetPosition(const TVector3&)
{
	return false;
}

bool ABuildingSteer::Imp_Create(ASteer&, int)
{
	return false;
}

bool ABuildingSteer::Imp_Create(const ASteerTraits&, const TVector3&, int)
{
	return false;
}

void ABuildingSteer::Imp_Draw()
{
}

void ABuildingSteer::Imp_ChangedLOD(int)
{
}

void ABuildingSteer::Imp_ClearTarget()
{
}

void ABuildingSteer::Imp_StartSteeringEffect()
{
}

void ABuildingSteer::Imp_StopSteeringEffect()
{
}
