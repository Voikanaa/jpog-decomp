#pragma once

#include "common/layout.h"
#include "toshi/kernel/strings/TCString.h"

// The names of the animations an object moves with (SimJP.exe). Our names, after how AAnimatableObject uses them.
class AMoveAnimationSet
{
public:
	// Without the default names, all are empty.
	explicit AMoveAnimationSet(bool useDefaultNames = false);
	AMoveAnimationSet(const AMoveAnimationSet& other);
	AMoveAnimationSet& operator=(AMoveAnimationSet& other);
	~AMoveAnimationSet();

	Toshi::TCString m_aTurn[3];         // right, left, right
	Toshi::TCString m_aTurnVertical[3]; // up, down, up
	Toshi::TCString m_aTurnWalking[3];
	Toshi::TCString m_aTurnRunning[3];
	Toshi::TCString m_aRun[2]; // forwards, backwards
	Toshi::TCString m_aWalk[2];
	Toshi::TCString m_aWalkInjured[2];
	Toshi::TCString m_sStationary;
	Toshi::TCString m_sStationaryInjured;
};

JPOG_ASSERT_SIZE(AMoveAnimationSet, 0xA0);
