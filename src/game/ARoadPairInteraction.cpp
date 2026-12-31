#include "game/ARoadPairInteraction.h"

#include "game/AAnimatableObject.h"
#include "game/AParkManager.h"
#include "game/ARoadSegment.h"
#include "game/ASteer.h"
#include "game/ASteerKinematics.h"
#include "game/AUnitManager.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorInterface.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/render/DefineClass.h"

#include <initializer_list>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_ABSTRACT_CLASS(ARoadPairInteraction, ASteerInteraction)
JPOG_DEFINE_CLASS(ARoadPairInteractionNode, AVisitorInteractionNode)

namespace
{

constexpr float DISTANCE = 1.0f; // that the units keep at least
constexpr float HAPPY_SATISFACTION = 0.6f;
constexpr float SAD_SATISFACTION = 0.4f;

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

ARoadPairInteractionNode::ARoadPairInteractionNode() = default;

ARoadPairInteractionNode::ARoadPairInteractionNode(const ARoadPairInteractionNode& other) = default;

ARoadPairInteractionNode::~ARoadPairInteractionNode() = default;

bool ARoadPairInteractionNode::Initialise(const PProperties* properties)
{
	const bool isInitialised = AVisitorInteractionNode::Initialise(properties);
	m_aAnimations[ANIM_HAPPY].Initialise("spcl_h_gr1");
	m_aOtherAnimations[ANIM_HAPPY].Initialise("spcl_h_gr2");
	m_aAnimations[ANIM_SAD].Initialise("spcl_s_gr1");
	m_aOtherAnimations[ANIM_SAD].Initialise("spcl_s_gr2");
	return isInitialised;
}

ASteerInteraction* ARoadPairInteractionNode::CheckForNewInteraction(ASteer* steer)
{
	if (!ShouldCreateNewInteraction(steer))
		return nullptr;
	auto& visitor = static_cast<AVisitorInterface&>(steer->GetParentUnit());
	const AVisitorTypeInfo::VisitorExperienceType kind = visitor.GetVisitorTypeInfo().GetExperienceType();
	const AnimType animType = GetVisitorAnimType(&visitor);
	const ARoadSegment* segment = steer->GetCurrentRoadSegment();
	const ARoadPoint* point = steer->GetCurrentRoadPoint();
	if (animType == ANIM_NONE || segment == nullptr || segment->GetUserCount() < 2)
		return nullptr;

	// Somebody who comes the other way.
	const auto canJoin = [&](AUnit& unit)
	{
		if (unit.IsDying() || !unit.IsVisitor() || unit.IsUnitDead() || &unit == &visitor)
			return false;
		auto& other = static_cast<AVisitorInterface&>(unit);
		ASteer& otherSteer = other.GetSteer();
		return otherSteer.GetCurrentRoadSegment() == segment && otherSteer.GetCurrentRoadPoint() != point &&
		       GetVisitorAnimType(&other) == animType && other.GetVisitorTypeInfo().GetExperienceType() == kind &&
		       other.GetCurrentState() == AVisitorData::VSTATE_NORMAL && otherSteer.DoesSupportSteerInteraction() &&
		       otherSteer.GetCurrentSteerInteraction() == nullptr;
	};
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	AUnit* other = units.Begin();
	while (other != units.End() && !canJoin(*other))
		other = other->Next();
	if (other == units.End())
		return nullptr;

	HaveCreatedNewInteraction();
	auto* interaction = new ARoadPairInteraction(this, steer, &other->GetSteer());
	if (interaction->Create(steer, &other->GetSteer(), m_aAnimations[animType], m_aOtherAnimations[animType]))
		return interaction;
	delete interaction;
	return nullptr;
}

ARoadPairInteractionNode::AnimType ARoadPairInteractionNode::GetVisitorAnimType(AVisitorInterface* visitor)
{
	const float satisfaction = visitor->GetVisitorDrive(AVisitorInterface::DRIVE_SATISFACTION);
	if (satisfaction > HAPPY_SATISFACTION)
		return visitor->GetDinoExperienceQualities()->GetNumDinoSpeciesSeen() > 0 ? ANIM_HAPPY : ANIM_NONE;
	return satisfaction >= SAD_SATISFACTION ? ANIM_NONE : ANIM_SAD;
}
