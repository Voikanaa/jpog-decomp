#include "game/ARandomAnimations.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationRef.h"
#include "game/AAnimationState.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

ARandomAnimations::ARANode::ARANode(unsigned int id, OBJECT_ANIM_STATES state, float minTime, float maxTime)
{
	SetNew(id, state, minTime, maxTime);
}

// The original copies the links of the list too, which breaks it.
ARandomAnimations::ARANode& ARandomAnimations::ARANode::operator=(const ARANode& other)
{
	m_fMinTime = other.m_fMinTime;
	m_fMaxTime = other.m_fMaxTime;
	m_fWaitTime = other.m_fWaitTime;
	m_fElapsedTime = other.m_fElapsedTime;
	m_uiID = other.m_uiID;
	m_eState = other.m_eState;
	return *this;
}

ARandomAnimations::ARANode::~ARANode() = default;

void ARandomAnimations::ARANode::Update(AAnimatableObject& object, float deltaTime)
{
	m_fElapsedTime += deltaTime;
	if (m_fElapsedTime > m_fWaitTime)
	{
		object.PlayAnimExplicit(m_eState, m_uiID, AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
		                        AAnimationRef::DEFAULT_ANIM_LOOP, AAnimationRef::DEFAULT_NOTIFY_MODE,
		                        AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
		                        AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
		                        AAnimationRef::DEFAULT_ANIM_END);
		ResetTime();
	}
}

void ARandomAnimations::ARANode::SetNew(unsigned int id, OBJECT_ANIM_STATES state, float minTime, float maxTime)
{
	m_uiID = id;
	m_eState = state;
	SetValues(minTime, maxTime);
}

void ARandomAnimations::ARANode::ResetTime()
{
	const float range = m_fMaxTime - m_fMinTime;
	m_fWaitTime = m_fMinTime;
	if (range > 0.0f)
		m_fWaitTime = range * jpog::GetGameRandom().GetFloat() + m_fMinTime;
	m_fElapsedTime = 0.0f;
}

bool ARandomAnimations::ARANode::IsEqual(unsigned int id, OBJECT_ANIM_STATES state)
{
	return m_uiID == id && m_eState == state;
}

void ARandomAnimations::ARANode::SetValues(float minTime, float maxTime)
{
	m_fMinTime = minTime;
	m_fMaxTime = maxTime;
	ResetTime();
}

JPOG_DEFINE_ABSTRACT_CLASS(ARandomAnimations, TObject) // can't be created without an object

ARandomAnimations::ARandomAnimations(AAnimatableObject& object) : m_oObject(object)
{
}

ARandomAnimations::~ARandomAnimations() = default;

void ARandomAnimations::AddAnimation(const Toshi::TCString& name, OBJECT_ANIM_STATES state, float minTime,
                                     float maxTime)
{
	const AAnimationState* animations = m_oObject.GetObjectType()->GetState(state);
	if (animations == nullptr)
		return;
	const unsigned int id = animations->GetAnimationID(name); // 0 if it isn't there: it is added, but never plays
	for (ARANode* node = m_oAnimations.Begin(); node != m_oAnimations.End(); node = node->Next())
	{
		if (node->IsEqual(id, state))
		{
			node->SetValues(minTime, maxTime);
			return;
		}
	}
	ARANode* node = m_oFreeNodes.Begin();
	if (node == m_oFreeNodes.End())
	{
		node = new ARANode(id, state, minTime, maxTime);
	}
	else
	{
		m_oFreeNodes.Remove(node);
		node->SetNew(id, state, minTime, maxTime);
	}
	m_oAnimations.InsertTail(node);
}

void ARandomAnimations::Update(float deltaTime)
{
	for (ARANode* node = m_oAnimations.Begin(); node != m_oAnimations.End(); node = node->Next())
		node->Update(m_oObject, deltaTime);
}

void ARandomAnimations::Clear()
{
	m_oFreeNodes.TakeAll(m_oAnimations);
}
