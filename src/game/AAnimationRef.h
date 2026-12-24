#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TAnimation;
} // namespace Toshi

class AAnimBreakpoint;
class AAnimationRef;
class AAnimationState;

// What SetAnimationParam changes. Our names.
enum ANIMATION_PARAM : int
{
	ANIMATION_PARAM_WEIGHT = 0,
	ANIMATION_PARAM_SPEED = 3,
	ANIMATION_PARAM_LOOP = 4,
};

// One of the animations that move an object (SimJP.exe).
struct AAnimRefPtr : Toshi::TNodeList<AAnimRefPtr>::TNode
{
	AAnimRefPtr();
	AAnimRefPtr(const AAnimRefPtr& other) = delete;
	AAnimRefPtr& operator=(const AAnimRefPtr& other); // stays in its list
	~AAnimRefPtr();

	AAnimationRef* m_pAnimation; // our name
};

// An animation that an object plays or is going to play (SimJP.exe).
class AAnimationRef : public Toshi::TNodeList<AAnimationRef>::TNode
{
public:
	static const float DEFAULT_ANIM_WEIGHT;
	static const float DEFAULT_ANIM_SPEED;
	static const float DEFAULT_ANIM_LOOP;
	static const bool DEFAULT_NOTIFY_MODE;
	static const float DEFAULT_ANIM_BLENDIN_DURATION;
	static const float DEFAULT_ANIM_BLENDOUT_DURATION;
	static const float DEFAULT_ANIM_START;
	static const float DEFAULT_ANIM_END;
	static const float DEFAULT_ANIM_PRIORITY;
	static const unsigned int DEFAULT_LINKED_ANIM;

	enum : unsigned int // our names
	{
		FLAG_PLAYING = 2,
		FLAG_ADDED = 4,       // the model has it
		FLAG_NOTIFY = 8,      // the object keeps a notification of the end
		FLAG_STOPPING = 0x10, // ends after this round
		FLAG_STOPPED = 0x20,
		FLAG_NO_LINK = 0x40,                // nothing follows it by itself
		FLAG_FREEZE_ATTACHED = 0x80,        // what is attached doesn't move any more after the end
		FLAG_LINK_FREEZES_ATTACHED = 0x100, // the same for the linked animation
		FLAG_LOCK_LAST_POSE = 0x200,
	};

	AAnimationRef();
	// A negative `loop` repeats the animation; otherwise it plays once. `linkedAnimation` follows it, unless it is 0.
	// Priority, start and end aren't used.
	AAnimationRef(AAnimationState* state, unsigned int id, float weight, float speed, float loop, bool notify,
	              float priority, float blendIn, float blendOut, unsigned int linkedAnimation, float start, float end);
	AAnimationRef(const AAnimationRef& other);            // in no list
	AAnimationRef& operator=(const AAnimationRef& other); // stays in its list
	~AAnimationRef();

	void Set(AAnimationState* state, unsigned int id, float weight, float speed, float loop, bool notify,
	         float priority, float blendIn, float blendOut, unsigned int linkedAnimation, float start, float end);

	// Our names for the members, which the original's other classes use directly.
	AAnimationState* m_pState = nullptr;
	unsigned int m_uiFlags = 0;
	unsigned int m_uiID = 0; // one more than the number of the model's sequence
	float m_fWeight = 0.0f;  // the original leaves these five unset
	float m_fBlendIn = 0.0f; // in seconds
	float m_fBlendOut = 0.0f;
	float m_fSpeed = 0.0f;
	float m_fLoop = 0.0f;
	unsigned int m_uiLinkedAnimation = 0;
	float m_fLastTime = 0.0f; // up to which the breakpoints were called
	Toshi::TNodeList<AAnimBreakpoint>* m_pBreakpoints = nullptr;
	AAnimRefPtr* m_pMoveAnimation = nullptr;
	Toshi::TAnimation* m_pAnimation = nullptr;
};

JPOG_ASSERT_SIZE(AAnimRefPtr, 0x10);
JPOG_ASSERT_SIZE(AAnimationRef, 0x40);
