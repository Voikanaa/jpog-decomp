#pragma once

#include "common/layout.h"
#include "game/AAnimationStates.h"
#include "toshi/kernel/strings/TCString.h"

// An animation by its name (SimJP.exe), such as "walk_st".
class ANamedAnimation
{
public:
	ANamedAnimation(); // none
	explicit ANamedAnimation(const char* name);
	ANamedAnimation(const ANamedAnimation& other);
	ANamedAnimation& operator=(const ANamedAnimation& other);
	~ANamedAnimation();

	bool Initialise(const char* name); // gives whether its state exists
	void CopyFrom(const ANamedAnimation& other);

	bool IsStateValid() const;
	bool IsStartAnimation() const; // "..._st"
	// The part that repeats after the start.
	Toshi::TCString GetLoopNameFromStartName() const;
	ANamedAnimation GetLoopAnimFromStartName() const;

	// Our names.
	Toshi::TCString m_sName; // without the state
	OBJECT_ANIM_STATES m_eState;
};

JPOG_ASSERT_SIZE(ANamedAnimation, 0xC);
