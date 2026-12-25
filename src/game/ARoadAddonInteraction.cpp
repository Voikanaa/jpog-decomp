#include "game/ARoadAddonInteraction.h"

#include "game/AAnimatableObject.h"
#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/ARoadAddonType.h"
#include "game/ARoadPoint.h"
#include "game/ASteer.h"
#include "game/ASteerKinematics.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVisitorInterface.h"
#include "game/AWeatherManager.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;

JPOG_DEFINE_ABSTRACT_CLASS(ARoadAddonInteraction, ASteerInteraction)
JPOG_DEFINE_ABSTRACT_CLASS(ARoadRestAddonInteraction, ARoadAddonInteraction)
JPOG_DEFINE_CLASS(ARoadRestAddonInteractionNode, ASteerInteractionNode)

namespace
{

AAnimatableObject& GetModel(ASteer& steer)
{
	return *static_cast<AVisibleUnit&>(steer.GetParentUnit()).GetAnimatableObject();
}

AVisitorInterface& GetVisitor(ASteer& steer)
{
	return static_cast<AVisitorInterface&>(steer.GetParentUnit());
}

bool IsSomebodyResting(const ARoadPoint* point)
{
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* each = units.Begin(); each != units.End(); each = each->Next())
	{
		AUnit& unit = *each;
		if (unit.IsDying() || unit.GetSteer().GetNextRoadPoint() != point)
			continue;
		const ASteerInteraction* interaction = unit.GetSteer().GetCurrentSteerInteraction();
		if (interaction && interaction->IsA(ARoadRestAddonInteraction::m_sClass))
			return true;
	}
	return false;
}

} // namespace

ARoadAddonInteraction::ARoadAddonInteraction(ASteerInteractionNode* node, ASteer* steer, ARoadPoint* point,
                                             ANamedAnimation animation, bool isLooped, float forwardDistance)
    : ASteerInteraction(node, steer), m_eState(STATE_APPROACHING), m_oAnimation(animation), m_bIsLooped(isLooped)
{
	point->DetermineCurrentAddonActualPosition(m_oPosition, m_oDirection);
	Toshi::TVector3 offset = m_oDirection;
	offset.Multiply(forwardDistance);
	m_oPosition += offset;
	ASteerKinematics* kinematics = steer->GetSteerKinematics();
	kinematics->CancelSeekConstant();
	kinematics->SetSeekOffset(0.0f);
	kinematics->SetSeekConstant(m_oPosition);
}

ARoadAddonInteraction::~ARoadAddonInteraction() = default;

void ARoadAddonInteraction::Update(float, ASteer* steer)
{
	ASteerKinematics* kinematics = steer->GetSteerKinematics();
	if (m_eState == STATE_APPROACHING)
	{
		if (kinematics->IsSeekingConstant())
			return;
		m_eState = STATE_PLAYING;
		kinematics->SetSpeed(0.0f);
		kinematics->SetPosition(m_oPosition);
		kinematics->SetFacing(m_oDirection);
		GetModel(*steer).SetAutoBlend(false);
		GetModel(*steer).PlayAnim(m_oAnimation, m_bIsLooped, false);
	}
	else if (m_eState == STATE_PLAYING && !GetModel(*steer).IsAnimStatePlaying(m_oAnimation))
	{
		m_eState = STATE_FINISHED;
		GetModel(*steer).SetAutoBlend(true);
	}
}

bool ARoadAddonInteraction::IsFinished(ASteer*)
{
	return m_eState == STATE_FINISHED;
}

void ARoadAddonInteraction::CancelInteraction(ASteer* steer)
{
	if (m_eState == STATE_PLAYING)
		GetModel(*steer).SetAutoBlend(true);
	m_eState = STATE_FINISHED;
	ASteerInteraction::CancelInteraction(steer);
}

ARoadRestAddonInteraction::ARoadRestAddonInteraction(ASteerInteractionNode* node, ASteer* steer, ARoadPoint* point,
                                                     ANamedAnimation animation, bool isLooped, float forwardDistance)
    : ARoadAddonInteraction(node, steer, point, animation, isLooped, forwardDistance),
      m_fFinalFatigue(GetVisitor(*steer).GetVisitorDrive(AVisitorInterface::DRIVE_FATIGUE) -
                      AConstants::GetFloatConstant(AConstantTypes::VisRoadBenchFatigueDropForFinish))
{
}

ARoadRestAddonInteraction::~ARoadRestAddonInteraction() = default;

void ARoadRestAddonInteraction::Update(float time, ASteer* steer)
{
	ARoadAddonInteraction::Update(time, steer);
	if (m_eState != STATE_PLAYING)
		return;
	AVisitorInterface& visitor = GetVisitor(*steer);
	const float fatigue = visitor.GetVisitorDrive(AVisitorInterface::DRIVE_FATIGUE);
	if (!(fatigue > m_fFinalFatigue))
		return;
	const float rested = fatigue - AConstants::GetFloatConstant(AConstantTypes::VisRoadBenchRestRate) * time;
	visitor.SetVisitorDrive(AVisitorInterface::DRIVE_FATIGUE, rested, AVisitorData::VisitorThoughts(0));
	if (!(rested > m_fFinalFatigue))
		GetModel(*steer).StopAnimState(m_oAnimation);
}

// The original doesn't initialise the distance.
ARoadRestAddonInteractionNode::ARoadRestAddonInteractionNode() : m_fForwardDistance(0.0f)
{
}

ARoadRestAddonInteractionNode::ARoadRestAddonInteractionNode(const ARoadRestAddonInteractionNode& other) = default;

ARoadRestAddonInteractionNode::~ARoadRestAddonInteractionNode() = default;

bool ARoadRestAddonInteractionNode::Initialise(const PProperties* properties)
{
	TPCString animation;
	if (AUnitFactoryUnitType::GetUnitAttribute(animation, "Animation", properties))
		m_oAnimation.Initialise(animation.GetCString().GetString(0));
	m_fForwardDistance = 0.5f;
	AUnitFactoryUnitType::GetUnitAttribute(m_fForwardDistance, "ForwardStopDist", properties);
	return true;
}

ASteerInteraction* ARoadRestAddonInteractionNode::CheckForNewInteraction(ASteer* steer)
{
	if (!steer->GetParentUnit().IsVisitor())
		return nullptr;
	auto* point = const_cast<ARoadPoint*>(steer->GetNextRoadPoint());
	if (!point)
		return nullptr;
	ARoadAddonType* addon = point->GetAddonType();
	if (!addon || !(addon->GetModelName() == Toshi::TSystem::GetCStringPool()->Get("Bench")))
		return nullptr;
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	if (weather == AWeatherManager::WEATHER_LIGHT_RAIN || weather == AWeatherManager::WEATHER_HEAVY_RAIN)
		return nullptr;
	const AVisitorInterface& visitor = GetVisitor(*steer);
	if (visitor.GetCurrentState() != AVisitorData::VSTATE_NORMAL ||
	    !(visitor.GetVisitorDrive(AVisitorInterface::DRIVE_FATIGUE) >
	      AConstants::GetFloatConstant(AConstantTypes::VisRoadBenchStartFatigueLevel)) ||
	    IsSomebodyResting(point))
		return nullptr;
	return new ARoadRestAddonInteraction(this, steer, point, m_oAnimation, false, m_fForwardDistance);
}
