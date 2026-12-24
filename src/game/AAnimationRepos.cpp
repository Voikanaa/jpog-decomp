#include "game/AAnimationRepos.h"

#include "toshi/render/DefineClass.h"

using jpog::AnimationSet;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AAnimationRepos, TObject)

namespace
{

bool IsInSet(const AAnimation& animation, unsigned int set)
{
	for (const AnimationSet* node = animation.m_oSets.Begin(); node != animation.m_oSets.End(); node = node->Next())
	{
		if (node->m_uiID == set)
			return true;
	}
	return false;
}

} // namespace

AAnimationRepos::AAnimationRepos() : m_uiNextID(1)
{
}

AAnimationRepos::~AAnimationRepos()
{
	UnloadAllAnimations();
}

bool AAnimationRepos::Create(const AAnimationReposInitData&)
{
	return true;
}

unsigned int AAnimationRepos::LoadAnimation(const TCString& name, unsigned int set)
{
	AAnimation* animation = GetAnimation(name);
	if (animation == nullptr)
		return 0;
	if (!IsInSet(*animation, set))
		animation->m_oSets.InsertTail(new AnimationSet(set));
	return animation->m_uiID;
}

bool AAnimationRepos::UnloadAnimation(unsigned int id)
{
	AAnimation* animation = GetAnimation(id);
	if (animation == nullptr)
		return false;
	m_oAnimations.Remove(animation);
	delete animation;
	return true;
}

bool AAnimationRepos::UnloadAnimationSet(unsigned int set)
{
	// The original goes on from the nodes it has just freed.
	AAnimation* next;
	for (AAnimation* animation = m_oAnimations.Begin(); animation != m_oAnimations.End(); animation = next)
	{
		next = animation->Next();
		AnimationSet* nextSet;
		for (AnimationSet* node = animation->m_oSets.Begin(); node != animation->m_oSets.End(); node = nextSet)
		{
			nextSet = node->Next();
			if (node->m_uiID == set)
			{
				animation->m_oSets.Remove(node);
				delete node;
			}
		}
		if (animation->m_oSets.Count() == 0)
		{
			m_oAnimations.Remove(animation);
			delete animation;
		}
	}
	return false;
}

bool AAnimationRepos::UnloadAllAnimations()
{
	m_oAnimations.DeleteAll();
	return true;
}

AAnimation* AAnimationRepos::GetAnimation(unsigned int id)
{
	for (AAnimation* animation = m_oAnimations.Begin(); animation != m_oAnimations.End(); animation = animation->Next())
	{
		if (animation->m_uiID == id)
			return animation;
	}
	return nullptr;
}

AAnimation* AAnimationRepos::GetAnimation(const TCString& name, unsigned int set)
{
	for (AAnimation* animation = m_oAnimations.Begin(); animation != m_oAnimations.End(); animation = animation->Next())
	{
		if (animation->m_sName.CompareNoCase(name.GetString(0), -1) == 0 && IsInSet(*animation, set))
			return animation;
	}
	return nullptr;
}

AAnimation* AAnimationRepos::GetAnimation(const TCString& name)
{
	for (AAnimation* animation = m_oAnimations.Begin(); animation != m_oAnimations.End(); animation = animation->Next())
	{
		if (animation->m_sName.CompareNoCase(name.GetString(0), -1) == 0)
			return animation;
	}
	return nullptr;
}
