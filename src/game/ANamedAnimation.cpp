#include "game/ANamedAnimation.h"

#include "game/AAnimatableObjectType.h"

using Toshi::TCString;

ANamedAnimation::ANamedAnimation() : m_eState(OBJECT_ANIM_COUNT)
{
}

ANamedAnimation::ANamedAnimation(const char* name)
{
	Initialise(name);
}

ANamedAnimation::ANamedAnimation(const ANamedAnimation& other)
{
	CopyFrom(other);
}

ANamedAnimation& ANamedAnimation::operator=(const ANamedAnimation& other)
{
	CopyFrom(other);
	return *this;
}

ANamedAnimation::~ANamedAnimation() = default;

bool ANamedAnimation::Initialise(const char* name)
{
	m_sName = name;
	m_eState = AAnimatableObjectType::FindState(m_sName);
	return m_eState != OBJECT_ANIM_COUNT;
}

void ANamedAnimation::CopyFrom(const ANamedAnimation& other)
{
	m_sName = other.m_sName.GetString(0);
	m_eState = other.m_eState;
}

bool ANamedAnimation::IsStateValid() const
{
	return m_eState != OBJECT_ANIM_COUNT;
}

bool ANamedAnimation::IsStartAnimation() const
{
	const int length = m_sName.Length();
	return length >= 4 && m_sName[length - 3] == '_' && m_sName[length - 2] == 's' && m_sName[length - 1] == 't';
}

TCString ANamedAnimation::GetLoopNameFromStartName() const
{
	const int end = m_sName.FindReverse('_', -1);
	if (end == -1)
		return TCString("lp");
	TCString name(m_sName.GetString(0));
	name.Truncate(end);
	name += "_lp";
	return name;
}

ANamedAnimation ANamedAnimation::GetLoopAnimFromStartName() const
{
	ANamedAnimation animation;
	animation.m_eState = m_eState;
	animation.m_sName = GetLoopNameFromStartName().GetString(0);
	return animation;
}
