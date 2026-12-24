#pragma once

#include "common/layout.h"
#include "game/ANamedAnimation.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AMoveAnimationSet;

namespace jpog
{

// How a visitor takes something out or puts it away.
struct AttachmentAnimation
{
	ANamedAnimation objectAnimation;
	ANamedAnimation ownerAnimation;
	float attachTime = 0.0f; // when it appears in the visitor's hand or disappears
};

} // namespace jpog

// Something a visitor can carry (SimJP.exe): an umbrella, a balloon, a toy or a bag. Our names for the members.
class AAttachmentObjectTypeData
{
public:
	Toshi::TPCString m_sModel;
	int m_iSkin = 0;
	float m_fShadowRadius = 0.0f;
	Toshi::TArray<jpog::AttachmentAnimation> m_oStart{0, 0};
	Toshi::TArray<jpog::AttachmentAnimation> m_oEnd{0, 0}; // normal, fast (to enter a building)
	const AMoveAnimationSet* m_pMoveAnimations = nullptr;
};

JPOG_ASSERT_SIZE(AAttachmentObjectTypeData, 0x30);
