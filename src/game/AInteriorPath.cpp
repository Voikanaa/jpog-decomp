#include "game/AInteriorPath.h"

#include "game/AAnimatableObject.h"
#include "game/ABuildingAnimation.h"
#include "game/ABuildingExit.h"
#include "game/AInteriorNetwork.h"
#include "game/AInteriorPathData.h"
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AVisitorInterface.h"
#include "game/WeightedChoice.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector3;

namespace
{

// The unit speed for which the animations were made.
constexpr float ANIMATION_SPEED = 3.0f;

// The last moment that belongs to the animation.
float GetEndTime(Toshi::TSkeletonSequence& sequence)
{
	return -TMath::FLOATEPSILON + sequence.GetLength();
}

AAnimatableObject& GetObject(AUnit& unit)
{
	return *static_cast<AVisibleUnit&>(unit).GetAnimatableObject();
}

} // namespace

JPOG_DEFINE_CLASS(AInteriorPath, TObject)

AInteriorPath::AUserData::AUserData() = default;

AInteriorPath::AUserData& AInteriorPath::AUserData::operator=(const AUserData& other) = default;

bool AInteriorPath::AUserData::Serialise(ASaveData& data, AUnitBuilding& building)
{
	m_iNetwork = -1;
	m_iPath = -1;
	if (m_pPath)
	{
		m_iNetwork = m_pPath->m_pData->m_iNetwork;
		m_iPath = static_cast<signed char>(building.GetInteriorNetworkForIndex(m_iNetwork).FindPathIndex(m_pPath));
	}
	data.PutValue("PathNetworkIndex", m_iNetwork);
	data.PutValue("PathIndex", m_iPath);
	data.PutValue("PathTime", m_fTime);
	data.PutValue("PathFlags", m_uiFlags);
	data.PutValue("PathSpecialTime", m_fSpecialTime);
	data.PutValue("PathSpecialState", m_iSpecialState);
	return true;
}

bool AInteriorPath::AUserData::Deserialise(ASaveData& data)
{
	data.GetValue("PathNetworkIndex", m_iNetwork);
	data.GetValue("PathIndex", m_iPath);
	data.GetValue("PathTime", m_fTime);
	data.GetValue("PathFlags", m_uiFlags);
	data.GetValue("PathSpecialTime", m_fSpecialTime);
	data.GetValue("PathSpecialState", m_iSpecialState);
	m_uiKeyHint = 0;
	return true;
}

void AInteriorPath::AUserData::PostDeserialiseLink(AUnitBuilding& building)
{
	if (m_iNetwork != -1)
		m_pPath = building.GetInteriorNetworkForIndex(m_iNetwork).GetPath(m_iPath);
}

void AInteriorPath::AUserData::SetInitialPath(AInteriorPath* path)
{
	SetFlag(FLAG_INITIAL);
	m_pPath = path;
}

AInteriorPath* AInteriorPath::AUserData::GetCurrentPath()
{
	return m_pPath;
}

void AInteriorPath::AUserData::SetFlag(Flag flag)
{
	m_uiFlags = static_cast<unsigned char>(m_uiFlags | flag);
}

void AInteriorPath::AUserData::ClearFlag(Flag flag)
{
	m_uiFlags = static_cast<unsigned char>(m_uiFlags & ~flag);
}

bool AInteriorPath::AUserData::GetFlag(Flag flag)
{
	return (m_uiFlags & flag) != 0;
}

float AInteriorPath::AUserData::GetTime()
{
	return m_fTime;
}

float AInteriorPath::AUserData::GetSpecialTime()
{
	return m_fSpecialTime;
}

void AInteriorPath::AUserData::SetSpecialTime(float time)
{
	m_fSpecialTime = time;
}

void AInteriorPath::AUserData::IncreaseSpecialTime(float time)
{
	m_fSpecialTime = m_fSpecialTime + time;
}

int AInteriorPath::AUserData::GetSpecialState()
{
	return m_iSpecialState;
}

void AInteriorPath::AUserData::SetSpecialState(int state)
{
	m_iSpecialState = static_cast<signed char>(state);
}

AInteriorPath::AInteriorPath() = default;

AInteriorPath::~AInteriorPath() = default;

void AInteriorPath::Create(AUnitBuilding& building, AInteriorPathData* data)
{
	m_pData = data;
	TVector3 position;
	TVector3 direction;
	if (m_pData->m_iToExit != -1 && !m_pData->GetFlag(AInteriorPathData::PATH_TO_LINKED_BUILDING) &&
	    DoesHaveAnimation())
	{
		GetPathEndPosition(building, position, direction);
		direction.Negate();
		building.GetBuildingExitForIndex(m_pData->m_iToExit)->SetPosition(position, direction);
	}
	if (m_pData->m_iFromExit != -1)
	{
		ABuildingExit* exit = building.GetBuildingExitForIndex(m_pData->m_iFromExit);
		auto* link = new AInteriorLink;
		link->m_iNetwork = m_pData->m_iNetwork;
		link->m_iPath = m_pData->m_iPath;
		exit->AddInteriorLink(link);
		if (DoesHaveAnimation())
		{
			GetPathStartPosition(building, position, direction);
			exit->SetPosition(position, direction);
		}
	}
}

bool AInteriorPath::Serialise(ASaveData& data)
{
	data.PutValue("NumUsers", m_uiNumUsers);
	data.PutValue("UserSpacedTime", m_fSpacedTime);
	data.PutValue("CurrentQueueStop", m_fQueueStop);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pQueueHead);
	return true;
}

bool AInteriorPath::Deserialise(ASaveData& data)
{
	data.GetValue("NumUsers", m_uiNumUsers);
	data.GetValue("UserSpacedTime", m_fSpacedTime);
	data.GetValue("CurrentQueueStop", m_fQueueStop);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pQueueHead);
	return true;
}

bool AInteriorPath::IsPathAvailable(AUnitBuilding& building, AUnit& unit, AUserData& user)
{
	return IsPathAllowed(unit, user) && IsPathNonFull(building) && IsPathSpaced(unit, user) &&
	       IsPathEntryUnlocked(unit, user) && IsPathStartAnimationUnlocked(building, unit);
}

bool AInteriorPath::IsNetworkAllowed(AUnitBuilding& building, AUnit& unit, AUserData& user)
{
	if (!IsPathAllowed(unit, user))
		return false;
	if (!IsAnyNextPaths())
		return true;
	AInteriorNetwork& network = building.GetInteriorNetworkForIndex(m_pData->m_iNetwork);
	for (int i = 0; i < m_pData->m_iNumNextPaths; ++i)
	{
		if (network.GetPath(m_pData->m_aiNextPaths[i])->IsNetworkAllowed(building, unit, user))
			return true;
	}
	return false;
}

void AInteriorPath::AddUser(AUnitBuilding& building, AUnit& unit, AUserData& user, float timeLeft)
{
	user.m_pPath = this;
	user.m_uiKeyHint = 0;
	user.ClearFlag(AUserData::FLAG_INITIAL);
	const bool isInstant = DoesHaveAnimation() && m_pData->GetFlag(AInteriorPathData::PATH_INSTANT);
	user.m_fTime = (isInstant ? m_pData->m_pSequence->GetLength() : 0.0f) + -timeLeft;

	ModifyNumUsers(building, 1);
	m_fSpacedTime = AParkManager::GetParkTime()->GetTotalParkTime() + m_pData->m_fSpacedDelta;
	PathStartAnimation(building, unit);
	if (m_pData->GetFlag(AInteriorPathData::PATH_INVISIBLE))
		GetObject(unit).SetVisible(false);
	if (m_pData->GetFlag(AInteriorPathData::PATH_HOOKED_TO_ANIMATION))
	{
		if (ALocator* locator = building.GetBuildingAnimation(m_pData->m_iAnimation).GetLocator())
			GetObject(unit).AttachToUnit(building.GetAnimatableObject(), locator, nullptr);
	}
	if (m_pData->GetFlag(AInteriorPathData::PATH_EXPLICIT_TRANSFORMS))
		GetObject(unit).SetUpdateModel(false);
	UnitEnteredPath(unit, user);
}

void AInteriorPath::RemoveUser(AUnitBuilding& building, AUnit& unit, AUserData& user)
{
	user.m_pPath = nullptr;
	user.m_uiKeyHint = 0;
	ModifyNumUsers(building, -1);
	if (DoesHaveAnimation() && m_pQueueHead)
	{
		if (IsUserAtQueueHead(unit))
		{
			m_pQueueHead = nullptr;
			if (m_fQueueStop < 0.0f)
				m_fSpacedTime = AParkManager::GetParkTime()->GetTotalParkTime() + m_pData->m_fSpacedDelta;
			m_fQueueStop = TMath::MAXFLOAT;
			UnitDequeue(unit, user);
		}
		else if (user.GetFlag(AUserData::FLAG_QUEUED))
			UnitDequeue(unit, user);
	}

	PathEndAnimation(building, unit);
	if (m_pData->GetFlag(AInteriorPathData::PATH_INVISIBLE))
		GetObject(unit).SetVisible(true);
	if (m_pData->GetFlag(AInteriorPathData::PATH_HOOKED_TO_ANIMATION))
		GetObject(unit).DetachFromUnit(nullptr);
	if (m_pData->GetFlag(AInteriorPathData::PATH_EXPLICIT_TRANSFORMS))
		GetObject(unit).SetUpdateModel(true);
	if (unit.IsVisitor())
		static_cast<AVisitorInterface&>(unit).SetVisitorFlag(AVisitorInterface::VISITOR_NO_DRIVES, false);
	UnitExitedPath(unit, user);
}

void AInteriorPath::UpdateUser(AUnitBuilding& building, AUnit& unit, AUserData& user, float& time, float speed,
                               TVector3& position, TVector3& direction)
{
	if (!DoesHaveAnimation())
		return;
	const float newTime = speed * time / ANIMATION_SPEED + user.m_fTime;
	if (!m_pData->GetFlag(AInteriorPathData::PATH_CANT_QUEUE) && m_fQueueStop <= newTime)
	{
		// Stops there, and the next one behind it.
		user.m_fTime = std::max(user.m_fTime, m_fQueueStop);
		m_fQueueStop = std::min(user.m_fTime + -m_pData->m_fQueueSpacing, m_fQueueStop);
		if (!user.GetFlag(AUserData::FLAG_QUEUED))
		{
			user.SetFlag(AUserData::FLAG_QUEUED);
			UnitEnqueue(unit, user);
		}
	}
	else
	{
		user.m_fTime = newTime;
		if (user.GetFlag(AUserData::FLAG_QUEUED))
		{
			user.ClearFlag(AUserData::FLAG_QUEUED);
			UnitDequeue(unit, user);
		}
	}

	const float endTime = GetEndTime(*m_pData->m_pSequence);
	if (user.m_fTime > endTime)
	{
		time = (user.m_fTime + -endTime) / (speed / ANIMATION_SPEED);
		user.m_fTime = endTime;
	}
	else
		time = 0.0f;
	GetUserPosition(building, unit, user, position, direction);
}

void AInteriorPath::QueueUser(AUnit& unit, AUserData& user)
{
	if (m_pData->GetFlag(AInteriorPathData::PATH_CANT_QUEUE) || user.GetFlag(AUserData::FLAG_QUEUED) ||
	    !DoesHaveAnimation())
		return;
	m_fQueueStop = GetEndTime(*m_pData->m_pSequence) + -m_pData->m_fQueueSpacing;
	m_pQueueHead = jpog::GetUnitProxy(unit);
	user.SetFlag(AUserData::FLAG_QUEUED);
	UnitEnqueue(unit, user);
}

bool AInteriorPath::IsUserAtEnd(AUnitBuilding& building, AUnit& unit, AUserData& user)
{
	const bool canQueue = DoesHaveAnimation();
	if (canQueue)
	{
		if (user.m_fTime < GetEndTime(*m_pData->m_pSequence) + -0.001f)
			return false;
		if (user.GetFlag(AUserData::FLAG_QUEUED) && !IsUserAtQueueHead(unit))
			return false;
	}
	if (IsPathEndAnimationUnlocked(building, unit) && IsPathExitUnlocked(unit, user))
		return true;
	if (canQueue)
		QueueUser(unit, user);
	return false;
}

bool AInteriorPath::AcquireNextPath(AUnitBuilding& building, AUnit& unit, AUserData& user, AInteriorPath*& path)
{
	// The unit doesn't take up a place on a path that follows itself.
	ModifyNumUsers(building, -1);
	AInteriorNetwork& network = building.GetInteriorNetworkForIndex(m_pData->m_iNetwork);
	jpog::WeightedChoice<int> choice;
	for (int i = 0; i < m_pData->m_iNumNextPaths; ++i)
		choice.Add(network.GetPath(m_pData->m_aiNextPaths[i])->IsPathAvailable(building, unit, user) ? 1 : 0);
	const bool isAvailable = choice.GetTotal() != 0;
	if (isAvailable)
		path = network.GetPath(m_pData->m_aiNextPaths[choice.Choose()]);
	ModifyNumUsers(building, 1);
	return isAvailable;
}

AInteriorPath* AInteriorPath::GetLinkedBuildingPath(AUnitBuilding& building, AUnitBuilding& linkedBuilding)
{
	return linkedBuilding.GetInteriorNetworkForType(GetNetworkType(building))->GetPath(m_pData->m_iToExit);
}

void AInteriorPath::GetPathStartPosition(AUnitBuilding& building, TVector3& position, TVector3& direction)
{
	GetPathMidPosition(building, 0.0f, position, direction);
}

void AInteriorPath::GetPathMidPosition(AUnitBuilding& building, float time, TVector3& position, TVector3& direction)
{
	if (DoesHaveAnimation())
		GetPathPosition(building, time, position, direction, nullptr, nullptr);
	else
		GetFakePathPosition(building, position, direction);
}

void AInteriorPath::GetPathEndPosition(AUnitBuilding& building, TVector3& position, TVector3& direction)
{
	GetPathMidPosition(building, DoesHaveAnimation() ? GetEndTime(*m_pData->m_pSequence) : 0.0f, position, direction);
}

int AInteriorPath::GetNumUsers(AUnitBuilding& building)
{
	if (m_pData->m_iCountPath >= 0)
		return building.GetInteriorNetworkForIndex(m_pData->m_iNetwork)
		    .GetPath(m_pData->m_iCountPath)
		    ->GetNumUsers(building);
	return m_uiNumUsers;
}

bool AInteriorPath::IsPathNumUsersFull(AUnitBuilding& building)
{
	if (m_pData->m_iCountPath >= 0)
		return building.GetInteriorNetworkForIndex(m_pData->m_iNetwork)
		    .GetPath(m_pData->m_iCountPath)
		    ->IsPathNumUsersFull(building);
	return m_pData->m_uiMaxUsers != 0 && m_uiNumUsers >= m_pData->m_uiMaxUsers;
}

void AInteriorPath::ModifyNumUsers(AUnitBuilding& building, int change)
{
	if (m_pData->m_iCountPath >= 0)
		building.GetInteriorNetworkForIndex(m_pData->m_iNetwork)
		    .GetPath(m_pData->m_iCountPath)
		    ->ModifyNumUsers(building, change);
	else
		m_uiNumUsers += static_cast<unsigned char>(change);
}

int AInteriorPath::GetNetworkIndex()
{
	return m_pData->m_iNetwork;
}

int AInteriorPath::GetNetworkPathNumber(AUnitBuilding& building)
{
	return building.GetInteriorNetworkForIndex(m_pData->m_iNetwork).FindPathIndex(this);
}

AInteriorNetworkNames::NetworkTypes AInteriorPath::GetNetworkType(AUnitBuilding& building)
{
	return building.GetInteriorNetworkForIndex(m_pData->m_iNetwork).GetNetworkType();
}

int AInteriorPath::GetEndBuildingExitIndex()
{
	return m_pData->m_iToExit;
}

float AInteriorPath::GetTimeToEnd(AUserData& user)
{
	return -user.m_fTime + m_pData->m_pSequence->GetLength();
}

float AInteriorPath::GetTimeFromStart(AUserData& user)
{
	return user.m_fTime;
}

bool AInteriorPath::DoesHaveAnimation()
{
	return m_pData->DoesHaveAnimation();
}

bool AInteriorPath::IsAnyNextPaths()
{
	return m_pData->m_iNumNextPaths > 0;
}

bool AInteriorPath::IsConnectedToLinkedBuilding()
{
	return m_pData->GetFlag(AInteriorPathData::PATH_TO_LINKED_BUILDING);
}

bool AInteriorPath::IsPathOnGround()
{
	return m_pData->GetFlag(AInteriorPathData::PATH_ON_GROUND);
}

bool AInteriorPath::IsDieAtEnd()
{
	return m_pData->GetFlag(AInteriorPathData::PATH_DIE_AT_END);
}

bool AInteriorPath::IsExitInEmergency()
{
	return m_pData->GetFlag(AInteriorPathData::PATH_EXIT_EMERGENCY);
}

bool AInteriorPath::IsSmoothStart()
{
	return m_pData->GetFlag(AInteriorPathData::PATH_SMOOTH_START);
}

bool AInteriorPath::IsSmoothEnd()
{
	return m_pData->GetFlag(AInteriorPathData::PATH_SMOOTH_END);
}

bool AInteriorPath::IsPathAllowed(AUnit&, AUserData&)
{
	return true;
}

bool AInteriorPath::IsPathEntryUnlocked(AUnit&, AUserData&)
{
	return true;
}

bool AInteriorPath::IsPathExitUnlocked(AUnit&, AUserData&)
{
	return true;
}

bool AInteriorPath::IsPathNonFull(AUnitBuilding& building)
{
	if (DoesHaveAnimation() && m_fQueueStop < 0.0f)
		return false;
	return !IsPathNumUsersFull(building);
}

bool AInteriorPath::IsPathSpaced(AUnit&, AUserData&)
{
	return AParkManager::GetParkTime()->GetTotalParkTime() >= m_fSpacedTime;
}

void AInteriorPath::UnitEnteredPath(AUnit&, AUserData&)
{
}

void AInteriorPath::UnitExitedPath(AUnit&, AUserData&)
{
}

void AInteriorPath::UnitEnqueue(AUnit&, AUserData&)
{
}

void AInteriorPath::UnitDequeue(AUnit&, AUserData&)
{
}

void AInteriorPath::GetUserPosition(AUnitBuilding& building, AUnit& unit, AUserData& user, TVector3& position,
                                    TVector3& direction)
{
	GetPathPosition(building, user.m_fTime, position, direction, &unit, &user);
}

void AInteriorPath::GetPathPosition(AUnitBuilding& building, float time, TVector3& position, TVector3& direction,
                                    AUnit* unit, AUserData* user)
{
	if (m_pData->GetFlag(AInteriorPathData::PATH_HOOKED_TO_ANIMATION))
		return;
	AModelInstanceData* model = building.GetAnimatableObject()->GetModelInstance();
	Toshi::TSkeleton* skeleton = model->GetSequence()->GetModelInstance()->GetSkeletonInstance()->GetSkeleton();
	TMatrix44 bone;
	const unsigned short hint =
	    skeleton->GetBoneTransformLocal(m_pData->m_iBone, m_pData->m_iSequence, std::max(time, 0.0f),
	                                    user ? user->m_uiKeyHint : static_cast<unsigned short>(0), bone);
	if (user)
		user->m_uiKeyHint = hint;

	TMatrix44 buildingMatrix;
	model->GetAsMatrix(buildingMatrix);
	TMatrix44 matrix;
	matrix.Multiply(buildingMatrix, bone);
	matrix.GetTranslate(position);
	TMatrix44::RotateVector(direction, matrix, TVector3::VEC_POSX);
	if (m_pData->GetFlag(AInteriorPathData::PATH_EXPLICIT_TRANSFORMS) && unit)
	{
		GetObject(*unit).SetTranslateDirect(position);
		TQuaternion rotation;
		TMatrix44::MatToQuat(rotation, matrix);
		rotation.RotateAroundAxis(TVector3::VEC_POSZ, TMath::HALF_PI);
		GetObject(*unit).SetQuatDirect(rotation);
	}
}

void AInteriorPath::RotateVectorForBuildingFacing(AUnitBuilding& building, TVector3& vector)
{
	Toshi::TTransformObject& transform =
	    *building.GetAnimatableObject()->GetModelInstance()->GetSequence()->GetTransformObject();
	TQuaternion rotation;
	switch (transform.GetMode())
	{
	case Toshi::TTransformData::MODE_QUATERNION:
		rotation = transform.GetQuat();
		break;
	case Toshi::TTransformData::MODE_MATRIX:
		TMatrix44::MatToQuat(rotation, transform.GetMatrix());
		break;
	default:
		rotation.SetFromEulerRollPitchYaw(transform.GetEuler().x, transform.GetEuler().y, transform.GetEuler().z);
	}
	TQuaternion::RotateVector(vector, rotation, vector);
}

bool AInteriorPath::IsUserAtQueueHead(AUnit& unit)
{
	return m_pQueueHead && m_pQueueHead->GetUnit() == &unit;
}

bool AInteriorPath::IsPathStartAnimationUnlocked(AUnitBuilding& building, AUnit& unit)
{
	return m_pData->m_iAnimation < 0 ||
	       building.GetBuildingAnimation(m_pData->m_iAnimation).CanPathUserEnter(unit, m_pData->m_iAnimationCode);
}

bool AInteriorPath::IsPathEndAnimationUnlocked(AUnitBuilding& building, AUnit& unit)
{
	return m_pData->m_iAnimation < 0 ||
	       building.GetBuildingAnimation(m_pData->m_iAnimation).CanPathUserExit(unit, m_pData->m_iAnimationCode);
}

void AInteriorPath::PathStartAnimation(AUnitBuilding& building, AUnit& unit)
{
	if (m_pData->m_iAnimation >= 0)
		building.GetBuildingAnimation(m_pData->m_iAnimation).PathUserEnter(unit, m_pData->m_iAnimationCode);
}

void AInteriorPath::PathEndAnimation(AUnitBuilding& building, AUnit& unit)
{
	if (m_pData->m_iAnimation >= 0)
		building.GetBuildingAnimation(m_pData->m_iAnimation).PathUserExit(unit, m_pData->m_iAnimationCode);
}

// For a path without an animation: the building itself.
void AInteriorPath::GetFakePathPosition(AUnitBuilding& building, TVector3& position, TVector3& direction)
{
	position = building.GetSteer().GetPosition();
	direction = TVector3(1.0f, 0.0f, 0.0f);
}
