#include "game/ARoadPairInteraction.h"

#include "game/AAnimatableObject.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/ASteerKinematics.h"
#include "game/AVisibleUnit.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/render/DefineClass.h"

#include <initializer_list>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_ABSTRACT_CLASS(ARoadPairInteraction, ASteerInteraction)

namespace
{

constexpr float DISTANCE = 1.0f; // that the units keep at least

AVisibleUnit* GetUnit(const Toshi::TManagedPtr<AUnitProxy>& proxy)
{
	return proxy ? static_cast<AVisibleUnit*>(proxy->GetUnit()) : nullptr;
}

} // namespace

ARoadPairInteraction::ARoadPairInteraction(ASteerInteractionNode* node, ASteer* steer, ASteer*)
    : ASteerInteraction(node, steer)
{
}

ARoadPairInteraction::~ARoadPairInteraction()
{
	for (AVisibleUnit* unit : {GetUnit(m_pUnit), GetUnit(m_pOtherUnit)})
	{
		if (unit && unit->GetSteer().GetCurrentSteerInteraction() == this)
			unit->GetSteer().CancelSteerInteraction();
	}
}

bool ARoadPairInteraction::Create(ASteer* steer, ASteer* other, const ANamedAnimation& animation,
                                  const ANamedAnimation& otherAnimation)
{
	TVector3 middle;
	TVector3 otherPosition;
	steer->GetPosition(middle);
	other->GetPosition(otherPosition);
	middle = middle + otherPosition;
	middle.Multiply(0.5f);
	if (!other->AssignSteerInteraction(this))
		return false;
	ASteerKinematics* kinematics[] = {steer->GetSteerKinematics(), other->GetSteerKinematics()};
	for (ASteerKinematics* each : kinematics)
		each->CancelSeekConstant();
	for (ASteerKinematics* each : kinematics)
		each->SetSeekOffset(0.0f);
	for (ASteerKinematics* each : kinematics)
		each->SetSeekConstant(middle);
	steer->SetDesiredSpeed(steer->GetSpeedFromModifier(steer->GetSpeedModifier()));
	other->SetDesiredSpeed(other->GetSpeedFromModifier(other->GetSpeedModifier()));
	m_oAnimation = animation;
	m_oOtherAnimation = otherAnimation;
	m_pUnit = jpog::GetUnitProxy(steer->GetParentUnit());
	m_pOtherUnit = jpog::GetUnitProxy(other->GetParentUnit());
	return true;
}

void ARoadPairInteraction::Update(float, ASteer* steer)
{
	AVisibleUnit* other = GetUnit(m_pOtherUnit);
	if (!other || !GetUnit(m_pUnit))
	{
		m_eState = STATE_FINISHED;
		return;
	}
	if (other == &steer->GetParentUnit())
		return;
	AAnimatableObject* object = static_cast<AVisibleUnit&>(steer->GetParentUnit()).GetAnimatableObject();
	AAnimatableObject* otherObject = other->GetAnimatableObject();
	if (m_eState == STATE_PLAYING)
	{
		if (!otherObject->IsAnimPlaying(m_oOtherAnimation) && !object->IsAnimPlaying(m_oAnimation))
		{
			object->SetAutoBlend(true);
			otherObject->SetAutoBlend(true);
			m_eState = STATE_FINISHED;
		}
		return;
	}
	if (m_eState != STATE_MEETING)
		return;

	ASteerKinematics* kinematics = steer->GetSteerKinematics();
	ASteerKinematics* otherKinematics = other->GetSteer().GetSteerKinematics();
	if (kinematics->IsSeekingConstant())
		return;
	kinematics->SetSpeed(0.0f);
	if (otherKinematics->IsSeekingConstant())
		return;
	otherKinematics->SetSpeed(0.0f);

	const TVector3& position = kinematics->GetPosition();
	const TVector3& otherPosition = otherKinematics->GetPosition();
	TVector3 direction = otherPosition - position;
	direction.y = 0.0f;
	const float distance = direction.Magnitude();
	direction.Divide(distance);
	kinematics->SetFacing(direction);
	direction.Negate();
	otherKinematics->SetFacing(direction);
	if (distance > 0.0f && distance < DISTANCE)
	{
		direction.Multiply((DISTANCE - distance) * 0.5f);
		TVector3 newPosition = position + direction;
		AParkManager::GetTerrain()->SafeGetHeight(newPosition);
		kinematics->SetPosition(newPosition);
		newPosition = otherPosition - direction;
		AParkManager::GetTerrain()->SafeGetHeight(newPosition);
		otherKinematics->SetPosition(newPosition);
	}
	object->SetAutoBlend(false);
	object->PlayAnim(m_oAnimation, false, false);
	otherObject->SetAutoBlend(false);
	otherObject->PlayAnim(m_oOtherAnimation, false, false);
	m_eState = STATE_PLAYING;
}

bool ARoadPairInteraction::IsFinished(ASteer*)
{
	return m_eState == STATE_FINISHED;
}

void ARoadPairInteraction::CancelInteraction(ASteer* steer)
{
	m_eState = STATE_FINISHED;
	ASteerInteraction::CancelInteraction(steer);
}
