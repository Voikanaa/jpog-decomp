#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"

struct AAnimationReposInitData
{
};

namespace jpog
{

struct AnimationSet : Toshi::TNodeList<AnimationSet>::TNode
{
	explicit AnimationSet(unsigned int id) : m_uiID(id) {}

	unsigned int m_uiID;
};

} // namespace jpog

// An animation and the sets that use it.
struct AAnimation : Toshi::TNodeList<AAnimation>::TNode
{
	unsigned int m_uiID;
	Toshi::TCString m_sName;
	Toshi::TNodeList<jpog::AnimationSet> m_oSets;
};

// The animations by name and number (SimJP.exe). Nothing in the game ever adds one, so it stays empty.
class AAnimationRepos : public Toshi::TObject
{
public:
	AAnimationRepos();
	~AAnimationRepos() override;

	Toshi::TClass& GetClass() const override;

	bool Create(const AAnimationReposInitData& data);
	// Adds a known animation to a set. Returns its number, or 0 if there is no such animation.
	unsigned int LoadAnimation(const Toshi::TCString& name, unsigned int set);
	bool UnloadAnimation(unsigned int id);
	// Removes the set, and the animations no other set uses. Always returns false.
	bool UnloadAnimationSet(unsigned int set);
	bool UnloadAllAnimations();

	// Names are compared without case.
	AAnimation* GetAnimation(unsigned int id);
	AAnimation* GetAnimation(const Toshi::TCString& name, unsigned int set);
	AAnimation* GetAnimation(const Toshi::TCString& name);

	static Toshi::TClass m_sClass;

protected:
	Toshi::TNodeList<AAnimation> m_oAnimations;
	unsigned int m_uiNextID;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AAnimation, 0x28);
JPOG_ASSERT_SIZE(AAnimationRepos, 0x18);
