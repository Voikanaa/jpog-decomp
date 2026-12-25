#include "game/ALODRoadSteer.h"

#include "game/AAnimatableObject.h"
#include "game/AKinematicsObstruction.h"
#include "game/AParkManager.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPath.h"
#include "game/ARoadPoint.h"
#include "game/ARoadSegment.h"
#include "game/ASaveData.h"
#include "game/ASteerInteraction.h"
#include "game/ASteerKinematics.h"
#include "game/ASteerKinematics2D.h"
#include "game/ASteerTraits.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AUnitStaff.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ALODRoadSteer, ASteer)

const TClass& ALODRoadSteer::scm_rKinematicsLOD_0 = ASteerKinematics2D::m_sClass;
const TClass& ALODRoadSteer::scm_rKinematicsLOD_1 = ASteerKinematicsSimple2D::m_sClass;
const int ALODRoadSteer::scm_iMaxLOD = 1;
const float ALODRoadSteer::scm_fSeekOffsetMin = 1.0f;
const float ALODRoadSteer::scm_fSeekOffsetVariety = 1.0f;

namespace
{

// Our names.
constexpr float MAX_ROAD_DISTANCE = 20.0f;
constexpr float MAX_AVOID_RATIO = 0.93f;

AKinematicsObstructionArray* GetObstructions(const ARoadPoint* point)
{
	return point ? point->GetKinematicsObstructionArray() : nullptr;
}

} // namespace

ALODRoadSteer::ALODRoadSteer()
    : m_pSegment(nullptr), m_pRoadPoint(nullptr), m_pKinematics(nullptr), m_pPath(nullptr), m_uiFlags(0)
{
}

ALODRoadSteer::~ALODRoadSteer()
{
	if (m_pSegment)
		DecrementSegmentPopulation(m_pSegment);
	delete m_pPath;
	m_pRoadPoint = nullptr;
	if (m_pInteraction)
	{
		m_pInteraction->CancelInteraction(this);
		static_cast<AVisibleUnit&>(GetParentUnit()).GetAnimatableObject()->SetAutoBlend(true);
	}
	delete m_pKinematics;
}

bool ALODRoadSteer::Serialise(ASaveData& data, AUnit& unit, int lod)
{
	ASteer::Serialise(data, unit, lod);
	SerialiseKinematics(data);

	m_uiFlags &= ~(FLAG_ROAD_POINT | FLAG_SEGMENT | FLAG_PATH | FLAG_TARGET | FLAG_INTERACTION);
	if (m_pRoadPoint)
		m_uiFlags |= FLAG_ROAD_POINT;
	if (m_pSegment)
		m_uiFlags |= FLAG_SEGMENT;
	if (m_pPath)
		m_uiFlags |= FLAG_PATH;
	if (GetTargetedUnit())
		m_uiFlags |= FLAG_TARGET;
	if (m_pInteraction)
		m_uiFlags |= FLAG_INTERACTION;
	data.PutValue("Flags", m_uiFlags);

	if (m_uiFlags & FLAG_ROAD_POINT)
		AParkManager::GetRoadNetwork()->SerialiseRoadPointPtr(data, m_pRoadPoint);
	if (m_uiFlags & FLAG_SEGMENT)
		AParkManager::GetRoadNetwork()->SerialiseRoadPointPtr(data, m_pSegment->GetOtherEnd(m_pRoadPoint));
	if (m_uiFlags & FLAG_PATH)
	{
		data.StartSubSection(m_pPath->GetClass().GetName());
		m_pPath->Serialise(data);
		data.EndSubSection(m_pPath->GetClass().GetName());
	}
	if (m_uiFlags & FLAG_TARGET)
		AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pTarget);
	return true;
}

// The interaction isn't saved: the unit walks on instead.
bool ALODRoadSteer::Deserialise(ASaveData& data, AUnit& unit, int lod)
{
	ASteer::Deserialise(data, unit, lod);
	m_pKinematics = DeserialiseKinematics(data, GetKinematicsClassForLod(lod));
	data.GetValue("Flags", m_uiFlags);

	if (m_uiFlags & FLAG_ROAD_POINT)
	{
		ARoadPoint* point = nullptr;
		AParkManager::GetRoadNetwork()->DeserialiseRoadPointPtr(data, point);
		m_pRoadPoint = point;
	}
	if (m_uiFlags & FLAG_SEGMENT)
	{
		ARoadPoint* next = nullptr;
		AParkManager::GetRoadNetwork()->DeserialiseRoadPointPtr(data, next);
		m_pSegment = m_pRoadPoint ? m_pRoadPoint->GetSegmentForRoadPoint(next) : nullptr;
		if (m_pSegment)
			IncrementSegmentPopulation(m_pSegment);
	}
	if (m_uiFlags & FLAG_PATH)
	{
		m_pPath = new ARoadPath;
		data.StartSubSection(m_pPath->GetClass().GetName());
		m_pPath->Deserialise(data);
		data.EndSubSection(m_pPath->GetClass().GetName());
	}
	if (m_uiFlags & FLAG_TARGET)
		AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pTarget);
	if ((m_uiFlags & FLAG_INTERACTION) && m_pSegment && m_pRoadPoint)
		SeekRoadPoint(*m_pSegment->GetOtherEnd(m_pRoadPoint));
	return true;
}

void ALODRoadSteer::PostDeserialiseLink()
{
}

AUnit* ALODRoadSteer::GetTargetedUnit() const
{
	return m_pTarget ? m_pTarget->GetUnit() : nullptr;
}

bool ALODRoadSteer::DoesSupportSteerInteraction()
{
	return true;
}

ASteerInteraction* ALODRoadSteer::GetCurrentSteerInteraction()
{
	return m_pInteraction.Get();
}

bool ALODRoadSteer::AssignSteerInteraction(ASteerInteraction* interaction)
{
	if (m_pInteraction)
		return false;
	m_pInteraction = interaction;
	return true;
}

bool ALODRoadSteer::CancelSteerInteraction()
{
	if (!m_pInteraction)
		return false;
	m_pInteraction = nullptr;
	if (m_pSegment && m_pRoadPoint)
		SeekRoadPoint(*m_pSegment->GetOtherEnd(m_pRoadPoint));
	static_cast<AVisibleUnit&>(GetParentUnit()).GetAnimatableObject()->SetAutoBlend(true);
	return true;
}

ASteerKinematics* ALODRoadSteer::GetSteerKinematics()
{
	return m_pKinematics;
}

bool ALODRoadSteer::Imp_Create(const ASteerTraits&, const TVector3& position, int lod)
{
	m_pSegment = nullptr;
	m_pRoadPoint = nullptr;
	m_pKinematics = nullptr;
	m_pPath = nullptr;
	m_pTarget = nullptr;
	m_uiFlags = 0;
	m_pKinematics = static_cast<ASteerKinematics*>(GetKinematicsClassForLod(lod)->CreateObject());
	return m_pKinematics->Create(position, TVector3::VEC_POSX, GetTraits(), 0.0f);
}

bool ALODRoadSteer::Imp_Create(ASteer& other, int lod)
{
	m_pRoadPoint = other.GetCurrentRoadPoint();
	ValidateLOD(lod);
	m_pKinematics = static_cast<ASteerKinematics*>(GetKinematicsClassForLod(lod)->CreateObject());
	const bool isCreated = m_pKinematics->Create(other);
	m_pKinematics->SetPinnedPosition(false);
	m_pKinematics->SetLockToGround(true);

	TVector3 position = m_pKinematics->GetPosition();
	AParkManager::GetTerrain()->SafeGetHeight(position);
	m_pKinematics->SetPosition(position);

	static_cast<AVisibleUnit&>(GetParentUnit()).SetToAutoWalkMode(AVisibleUnit::SETMODE_DESIRED);
	Arrive();
	return isCreated;
}

const TClass* ALODRoadSteer::GetKinematicsClassForLod(int lod)
{
	return lod == 0 ? &scm_rKinematicsLOD_0 : &scm_rKinematicsLOD_1;
}

void ALODRoadSteer::Imp_ChangedLOD(int lod)
{
	const TClass& type = lod == 0 ? scm_rKinematicsLOD_0 : scm_rKinematicsLOD_1;
	if (&type == &m_pKinematics->GetClass())
		return;
	auto* kinematics = static_cast<ASteerKinematics*>(type.CreateObject());
	kinematics->Create(*this);
	delete m_pKinematics;
	m_pKinematics = kinematics;
}

bool ALODRoadSteer::Imp_Update(float time)
{
	if (m_pInteraction)
	{
		m_pInteraction->UpdateCheckFinished(time, this);
	}
	else
	{
		AUnit& unit = GetParentUnit();
		bool hasInteraction = false;
		if (unit.CanCheckForSteerInteraction() && m_pRoadPoint && !GetObstructions(m_pRoadPoint) &&
		    AParkManager::GetSteerInteractionManager()->CheckForNewInteraction(this))
		{
			hasInteraction = true;
			unit.HaveAssignedSteerInteraction();
		}
		if (!hasInteraction && !m_pKinematics->IsSeekingConstant())
		{
			// It is at the next road point.
			if (Imp_HasArrived())
				m_pKinematics->SetDesiredSpeed(0.0f);
			else if (m_pPath)
				ProcessFollowPathNext(false);
			else if (m_pSegment)
				ProcessWanderNext();
			else
				Arrive();
		}
	}
	m_pKinematics->Update(time, GetObstructions(m_pRoadPoint));
	return true;
}

bool ALODRoadSteer::Imp_HasArrived() const
{
	return (m_uiFlags & FLAG_ARRIVED) && !m_pInteraction;
}

void ALODRoadSteer::SeekRoadPoint(const ARoadPoint& point)
{
	if (m_pInteraction)
		return;
	SetToCurrentFullDesiredSpeed();
	SetSeekOffset(jpog::GetGameRandom().GetFloat() * scm_fSeekOffsetVariety + scm_fSeekOffsetMin);

	TVector3 target = point.GetPosition3D();
	if (AKinematicsObstructionArray* obstructions = GetObstructions(&point))
	{
		// It stops before the building.
		const float radius = obstructions->GetEarlyStopRadius(target);
		if (radius > 0.0f)
		{
			TVector3 direction = target;
			direction.Subtract(GetSteerKinematics()->GetPosition());
			direction.y = 0.0f;
			direction.Normalise();
			direction.Multiply(radius);
			target.Subtract(direction);
		}
	}
	m_pKinematics->SetSeekConstant(target);

	m_uiFlags &= ~FLAG_ARRIVED;
	if (m_uiFlags & FLAG_HAD_INTERACTION)
	{
		m_uiFlags &= ~FLAG_HAD_INTERACTION;
		return;
	}
	if (!m_pInteraction && m_pRoadPoint && !GetObstructions(m_pRoadPoint) &&
	    AParkManager::GetSteerInteractionManager()->CheckForNewInteractionAtRoadPoint(this))
	{
		GetParentUnit().HaveAssignedSteerInteraction();
		m_uiFlags |= FLAG_HAD_INTERACTION;
	}
}

void ALODRoadSteer::ProcessWanderNext()
{
	if (m_pSegment)
	{
		m_pRoadPoint = m_pSegment->GetOtherEnd(m_pRoadPoint);
		if (IsDecisionPoint(*m_pRoadPoint))
		{
			Arrive();
			return;
		}
	}
	Imp_Command_WanderPathfindingSpecific();
}

bool ALODRoadSteer::ProcessFollowPathNext(bool isNew)
{
	m_pRoadPoint = m_pPath->GetCurrentRoadPoint();
	if (m_pPath->Pop())
	{
		delete m_pPath;
		m_pPath = nullptr;
		Arrive();
		return true;
	}

	const ARoadPoint* next = m_pPath->GetCurrentRoadPoint();
	if (m_pSegment)
		DecrementSegmentPopulation(m_pSegment);
	m_pSegment = m_pRoadPoint->GetSegmentForRoadPoint(next);
	if (!m_pSegment || m_pSegment->IsFull())
	{
		m_pSegment = nullptr;
		PathBroken(isNew);
		return false;
	}
	IncrementSegmentPopulation(m_pSegment);
	SeekRoadPoint(*next);
	return true;
}

void ALODRoadSteer::Arrive()
{
	m_uiFlags |= FLAG_ARRIVED;
	m_pKinematics->SetDesiredSpeed(0.0f);
	delete m_pPath;
	m_pPath = nullptr;
}

void ALODRoadSteer::PathBroken(bool isNew)
{
	Arrive();
	if (!isNew && GetParentUnit().IsStaff())
		static_cast<AUnitStaff&>(GetParentUnit()).OrdersBroken();
}

bool ALODRoadSteer::IsDecisionPoint(const ARoadPoint& point)
{
	return point.GetNumSegments() > 2 || point.GetNumBuildings() > 0;
}

void ALODRoadSteer::DecrementSegmentPopulation(ARoadSegment* segment)
{
	if (!GetParentUnit().IsStaff())
		segment->DecrementUserCount();
}

void ALODRoadSteer::IncrementSegmentPopulation(ARoadSegment* segment)
{
	if (!GetParentUnit().IsStaff())
		segment->IncrementUserCount();
}

bool ALODRoadSteer::Imp_Command_WanderPathfindingSpecific()
{
	if (!m_pRoadPoint)
		return false;
	m_pTarget = nullptr;
	if (m_pSegment)
		DecrementSegmentPopulation(m_pSegment);
	m_pSegment = m_pRoadPoint->GetRandomNonFullSegment(m_pSegment, false);
	if (m_pSegment)
	{
		IncrementSegmentPopulation(m_pSegment);
		SeekRoadPoint(*m_pSegment->GetOtherEnd(m_pRoadPoint));
	}
	return true;
}

bool ALODRoadSteer::Imp_Command_SetAvoidUnit(AUnit& unit, float, bool)
{
	if (Imp_HasArrived() || m_pPath || !m_pSegment || !m_pRoadPoint)
		return false;

	const ARoadPoint* next = m_pSegment->GetOtherEnd(m_pRoadPoint);
	TVector3 toNext = next->GetPosition3D();
	TVector3 toLast = m_pRoadPoint->GetPosition3D();
	TVector3 position;
	unit.GetSteer().GetPosition(position);
	toNext.Subtract(position);
	toLast.Subtract(position);
	const float nextDistance = toNext.MagnitudeSq();
	const float lastDistance = toLast.MagnitudeSq();
	if (lastDistance > nextDistance && nextDistance / lastDistance < MAX_AVOID_RATIO)
	{
		const ARoadPoint* last = m_pRoadPoint;
		m_pRoadPoint = next;
		SeekRoadPoint(*last);
	}
	return false;
}

bool ALODRoadSteer::Imp_Command_ConnectToRoadNetwork(ARoadPoint& point)
{
	m_pRoadPoint = &point;
	SeekRoadPoint(point);
	return true;
}

bool ALODRoadSteer::Imp_Command_DisconnectFromRoadNetwork()
{
	const bool wasConnected = m_pSegment || m_pRoadPoint;
	if (m_pSegment)
		DecrementSegmentPopulation(m_pSegment);
	m_pSegment = nullptr;
	m_pRoadPoint = nullptr;
	return wasConnected;
}

bool ALODRoadSteer::Imp_Command_SetTargetRoadSegment(ARoadSegment& segment)
{
	m_pTarget = nullptr;
	if (m_pSegment)
		DecrementSegmentPopulation(m_pSegment);
	m_pSegment = &segment;
	IncrementSegmentPopulation(m_pSegment);
	SeekRoadPoint(*m_pSegment->GetOtherEnd(m_pRoadPoint));
	return true;
}

bool ALODRoadSteer::Imp_Command_SetTargetBuilding(AUnitBuilding& building, AInteriorNetworkNames::NetworkTypes network)
{
	if (!m_pRoadPoint)
		return false;
	const ARoadPoint* end = building.GetRoadPointForNetwork(network);
	if (!end)
		return false;

	m_pPath = new ARoadPath; // the original doesn't delete an old one, either
	if (!m_pPath->Initialise(*m_pRoadPoint, *end))
	{
		delete m_pPath;
		m_pPath = nullptr;
		return false;
	}
	m_pTarget = jpog::GetUnitProxy(building);
	if (!ProcessFollowPathNext(true))
	{
		m_pTarget = nullptr;
		return false;
	}
	return true;
}

void ALODRoadSteer::Imp_ClearTarget()
{
	m_pTarget = nullptr;
	Arrive();
}

bool ALODRoadSteer::Imp_SetPosition(const TVector3& position)
{
	m_pRoadPoint = ARoadNetwork::GetRoadNetwork()->GetClosestRoadPoint(position, MAX_ROAD_DISTANCE);
	return m_pKinematics->SetPosition(m_pRoadPoint ? m_pRoadPoint->GetPosition3D() : position);
}

void ALODRoadSteer::Imp_RoadSegmentInvalidated(const ARoadSegment* segment)
{
	if (m_pSegment != segment)
		return;
	DecrementSegmentPopulation(m_pSegment);
	m_pSegment = nullptr;
	if (m_pRoadPoint && !m_pRoadPoint->IsValid())
		m_pRoadPoint = nullptr;
	const bool hadPath = m_pPath != nullptr;
	Arrive();
	if (hadPath)
		PathBroken(false);
}

void ALODRoadSteer::Imp_RoadPointInvalidated(const ARoadPoint* point)
{
	bool isBroken = m_pPath && m_pPath->DoesContainRoadPoint(point);
	if (m_pRoadPoint == point)
	{
		if (m_pPath)
			isBroken = true;
		m_pRoadPoint = nullptr;
		if (m_pSegment)
			DecrementSegmentPopulation(m_pSegment);
		m_pSegment = nullptr;
		Arrive();
	}
	if (isBroken)
		PathBroken(false);
}

const ARoadPoint* ALODRoadSteer::Imp_GetCurrentRoadPoint() const
{
	return m_pRoadPoint;
}

const ARoadPoint* ALODRoadSteer::Imp_GetNextRoadPoint() const
{
	return m_pRoadPoint && m_pSegment ? m_pSegment->GetOtherEnd(m_pRoadPoint) : nullptr;
}

const ARoadSegment* ALODRoadSteer::Imp_GetCurrentRoadSegment() const
{
	return m_pSegment;
}

bool ALODRoadSteer::Imp_IsOnRoadSegment(const ARoadSegment& segment) const
{
	return m_pSegment == &segment;
}

void ALODRoadSteer::Imp_SetFacing(const TVector3& facing)
{
	m_pKinematics->SetFacing(facing);
}

int ALODRoadSteer::Imp_GetMaxLOD() const
{
	return scm_iMaxLOD;
}

float ALODRoadSteer::Imp_GetCollisionRadius()
{
	return GetTraits().m_fRadius;
}

// It can't leave the roads.

bool ALODRoadSteer::Imp_Command_SetTargetPoint(const TVector3&, const TVector3*)
{
	return false;
}

bool ALODRoadSteer::Imp_Command_WanderLines()
{
	return false;
}

bool ALODRoadSteer::Imp_Command_SeekRandomly()
{
	return false;
}

bool ALODRoadSteer::Imp_Command_StandStill()
{
	return false;
}

bool ALODRoadSteer::Imp_Command_None()
{
	return false;
}

bool ALODRoadSteer::Imp_Command_SetTargetUnit(AUnit&, bool, bool, bool)
{
	return false;
}

bool ALODRoadSteer::Imp_Command_MaintainDistance(AUnit&, float)
{
	return false;
}

bool ALODRoadSteer::Imp_Command_SeekActionPoint(const AUnit&, const AActionPoint&, bool)
{
	return false;
}

bool ALODRoadSteer::Imp_Command_SeekDrive(unsigned char)
{
	return false;
}

bool ALODRoadSteer::Imp_Command_FaceDirection(const TVector3&)
{
	return false;
}

void ALODRoadSteer::Imp_Draw()
{
}

void ALODRoadSteer::Imp_StartSteeringEffect()
{
}

void ALODRoadSteer::Imp_StopSteeringEffect()
{
}
