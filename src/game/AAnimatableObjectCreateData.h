#pragma once

#include "common/layout.h"
#include "game/AFadeDist.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"

namespace jpog
{

struct AnimName : Toshi::TNodeList<AnimName>::TNode
{
	Toshi::TCString m_sName;
};

} // namespace jpog

// How to make an AAnimatableObject (SimJP.exe).
class AAnimatableObjectCreateData
{
public:
	AAnimatableObjectCreateData(); // size and speeds 1, a cached building
	~AAnimatableObjectCreateData();

	void SetUnitName(const Toshi::TCString& name);
	void SetModelName(const Toshi::TCString& name);
	void AddAnimName(const Toshi::TCString& name);
	void SetModelSize(float size);
	void SetWalkAnimSpeed(float speed);
	void SetRunAnimSpeed(float speed);
	void SetCached(bool cached);
	void SetFadeType(AFadeDist::Type type);

	// Our names. The original's other classes read the members directly.
	enum : unsigned int
	{
		FLAG_CACHED = 1,
	};

	Toshi::TCString m_sUnitName;
	Toshi::TCString m_sModelName;
	float m_fModelSize;
	float m_fWalkAnimSpeed;
	float m_fRunAnimSpeed;
	unsigned int m_uiFlags;
	AFadeDist::Type m_eFadeType;
	Toshi::TNodeList<jpog::AnimName> m_oAnimNames;
};

JPOG_ASSERT_SIZE(AAnimatableObjectCreateData, 0x34);
