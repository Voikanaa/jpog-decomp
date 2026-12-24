#include "game/AAnimationRef.h"

#include "game/AAnimationState.h"

const float AAnimationRef::DEFAULT_ANIM_WEIGHT = 1.0f;
const float AAnimationRef::DEFAULT_ANIM_SPEED = 1.0f;
const float AAnimationRef::DEFAULT_ANIM_LOOP = 1.0f;
const bool AAnimationRef::DEFAULT_NOTIFY_MODE = false;
const float AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION = 0.3f;
const float AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION = 0.3f;
const float AAnimationRef::DEFAULT_ANIM_START = 0.0f;
const float AAnimationRef::DEFAULT_ANIM_END = 0.0f;
const float AAnimationRef::DEFAULT_ANIM_PRIORITY = 0.0f;
const unsigned int AAnimationRef::DEFAULT_LINKED_ANIM = 0;

// The original copies the links of the lists too, which breaks them.

AAnimRefPtr::AAnimRefPtr() : m_pAnimation(nullptr)
{
}

AAnimRefPtr& AAnimRefPtr::operator=(const AAnimRefPtr& other)
{
	m_pAnimation = other.m_pAnimation;
	return *this;
}

AAnimRefPtr::~AAnimRefPtr() = default;

AAnimationRef::AAnimationRef() = default;

AAnimationRef::AAnimationRef(AAnimationState* state, unsigned int id, float weight, float speed, float loop,
                             bool notify, float priority, float blendIn, float blendOut, unsigned int linkedAnimation,
                             float start, float end)
{
	Set(state, id, weight, speed, loop, notify, priority, blendIn, blendOut, linkedAnimation, start, end);
}

AAnimationRef::AAnimationRef(const AAnimationRef& other) : TNode()
{
	*this = other;
}

AAnimationRef& AAnimationRef::operator=(const AAnimationRef& other)
{
	m_pState = other.m_pState;
	m_uiFlags = other.m_uiFlags;
	m_uiID = other.m_uiID;
	m_fWeight = other.m_fWeight;
	m_fBlendIn = other.m_fBlendIn;
	m_fBlendOut = other.m_fBlendOut;
	m_fSpeed = other.m_fSpeed;
	m_fLoop = other.m_fLoop;
	m_uiLinkedAnimation = other.m_uiLinkedAnimation;
	m_fLastTime = other.m_fLastTime;
	m_pBreakpoints = other.m_pBreakpoints;
	m_pMoveAnimation = other.m_pMoveAnimation;
	m_pAnimation = other.m_pAnimation;
	return *this;
}

AAnimationRef::~AAnimationRef() = default;

void AAnimationRef::Set(AAnimationState* state, unsigned int id, float weight, float speed, float loop, bool notify,
                        float, float blendIn, float blendOut, unsigned int linkedAnimation, float, float)
{
	m_pState = state;
	m_uiFlags = notify ? static_cast<unsigned int>(FLAG_NOTIFY) : 0u;
	m_uiID = id;
	m_fWeight = weight;
	m_fBlendIn = blendIn;
	m_fBlendOut = blendOut;
	m_fSpeed = speed;
	m_fLoop = loop;
	m_uiLinkedAnimation = linkedAnimation;
	m_fLastTime = 0.0f;
	m_pBreakpoints = state->GetAnimBreakpoints(id);
	m_pMoveAnimation = nullptr;
	m_pAnimation = nullptr;
}
