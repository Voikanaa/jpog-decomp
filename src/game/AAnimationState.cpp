#include "game/AAnimationState.h"

#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

using jpog::StateAnimation;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

namespace
{

// The first states; the others have none, apart from OBJECT_ANIM_SPCL, which has 1 of each.
constexpr short MOVEMENT_STATES[] = {255, 15, 12, 127, 1, 1, 33, 1, 7, 7, 0, 7};
constexpr short POSTURE_STATES[] = {7, 7, 4, 7, 1, 1, 1, 1, 7, 7, 0, 7}; // the damage states are the same

template <std::size_t Count> short GetStates(const short (&states)[Count], unsigned int stateID)
{
	return stateID < Count ? states[stateID] : stateID == OBJECT_ANIM_SPCL ? 1 : 0;
}

// The first one that `matches` accepts, or null.
template <class Node, class Matches> Node* FindNode(const Toshi::TNodeList<Node>& list, Matches matches)
{
	for (Node* node = list.Begin(); node != list.End(); node = node->Next())
	{
		if (matches(*node))
			return node;
	}
	return nullptr;
}

StateAnimation* FindAnimation(const Toshi::TNodeList<StateAnimation>& animations, unsigned int id)
{
	return FindNode(animations, [id](const StateAnimation& animation) { return animation.m_uiID == id; });
}

StateAnimation* FindAnimation(const Toshi::TNodeList<StateAnimation>& animations, const TCString& name)
{
	return FindNode(animations, [&name](const StateAnimation& animation)
	                { return animation.m_sName.CompareNoCase(name.GetString(0), -1) == 0; });
}

bool HasFlag(const StateAnimation* animation, int flag)
{
	return animation != nullptr && (animation->m_uiFlags & (1u << flag)) != 0;
}

} // namespace

JPOG_DEFINE_CLASS(AAnimationState, TObject)

AAnimationState::AAnimationState()
    : m_uiFlags(0), m_iNumBodyAnimations(0), m_uiStateID(OBJECT_ANIM_SPECIAL), m_iMovementStates(0),
      m_iPostureStates(0), m_iDamageStates(0)
{
}

AAnimationState::~AAnimationState() = default;

bool AAnimationState::Create(unsigned int stateID)
{
	m_uiStateID = stateID;
	m_iMovementStates = GetStates(MOVEMENT_STATES, stateID);
	m_iPostureStates = GetStates(POSTURE_STATES, stateID);
	m_iDamageStates = m_iPostureStates;
	return true;
}

void AAnimationState::AddAnimation(const TCString& name, unsigned int id)
{
	const int separator = name.Find('_', 0);
	const char* kind = name.GetString(0) + (separator + 1);
	// Quirk `animation-names`: animations are kept with their real names, so those that begin with "_" are never found
	// here.
	TCString uniqueName(name.GetString(0));
	if (separator == 0)
	{
		uniqueName = "0";
		uniqueName += name;
	}
	if (GetAnimationID(uniqueName) != 0)
		return;

	auto* animation = new StateAnimation(name.GetString(0), id);
	const TCString kindName(kind);
	if (kindName.CompareNoCase("st", -1) == 0)
	{
		animation->m_uiFlags |= 1u << FLAG_HAS_START;
		SetFlag(FLAG_HAS_START, true);
	}
	else if (kindName.CompareNoCase("lp", -1) == 0)
	{
		animation->m_uiFlags |= 1u << FLAG_HAS_LOOP;
		SetFlag(FLAG_HAS_LOOP, true);
		++m_iNumBodyAnimations;
	}
	else if (kindName.CompareNoCase("ed", -1) == 0)
	{
		animation->m_uiFlags |= 1u << FLAG_HAS_END;
		if (HasEnd())
			SetFlag(FLAG_HAS_MULTIPLE_ENDS, true);
		SetFlag(FLAG_HAS_END, true);
	}
	else
	{
		++m_iNumBodyAnimations;
	}
	m_oAnimations.InsertTail(animation);
}

unsigned int AAnimationState::GetAnimationID(const TCString& name) const
{
	const StateAnimation* animation = FindAnimation(m_oAnimations, name);
	return animation == nullptr ? 0 : animation->m_uiID;
}

unsigned int AAnimationState::GetRandomAnimationID(const TCString& nameStart) const
{
	constexpr int MAX_COUNT = 10;
	unsigned int ids[MAX_COUNT];
	int count = 0;
	const int length = nameStart.Length();
	for (const StateAnimation* animation = m_oAnimations.Begin(); animation != m_oAnimations.End() && count < MAX_COUNT;
	     animation = animation->Next())
	{
		if (animation->m_sName.CompareNoCase(nameStart.GetString(0), length) == 0)
			ids[count++] = animation->m_uiID;
	}
	return count == 0 ? 0 : ids[Toshi::TRandom().GetInt(0, count)];
}

unsigned int AAnimationState::GetFirstAnimationID() const
{
	return m_oAnimations.Count() == 0 ? 0 : m_oAnimations.Begin()->m_uiID;
}

unsigned int AAnimationState::GetLastAnimationID() const
{
	return m_oAnimations.Count() == 0 ? 0 : m_oAnimations.Last()->m_uiID;
}

unsigned int AAnimationState::GetNextAnimation(unsigned int id) const
{
	const StateAnimation* current = FindAnimation(m_oAnimations, id);
	int next;
	if (HasFlag(current, FLAG_HAS_START))
		next = HasLoop() ? FLAG_HAS_LOOP : FLAG_HAS_END;
	else if (HasFlag(current, FLAG_HAS_LOOP))
		next = FLAG_HAS_END;
	else
		return 0;
	const StateAnimation* animation =
	    FindNode(m_oAnimations, [next](const StateAnimation& other) { return HasFlag(&other, next); });
	return animation == nullptr ? 0 : animation->m_uiID;
}

const char* AAnimationState::GetAnimName(unsigned int id) const
{
	const StateAnimation* animation = FindAnimation(m_oAnimations, id);
	return animation == nullptr ? nullptr : animation->m_sName.GetString(0);
}

bool AAnimationState::IsStart(unsigned int id) const
{
	return HasFlag(FindAnimation(m_oAnimations, id), FLAG_HAS_START);
}

bool AAnimationState::IsLoop(unsigned int id) const
{
	return HasFlag(FindAnimation(m_oAnimations, id), FLAG_HAS_LOOP);
}

bool AAnimationState::IsEnd(unsigned int id) const
{
	return HasFlag(FindAnimation(m_oAnimations, id), FLAG_HAS_END);
}

bool AAnimationState::AddAnimBreakpoint(const TCString& animationName, AAnimBreakpoint* breakpoint)
{
	StateAnimation* animation = FindAnimation(m_oAnimations, animationName);
	if (animation == nullptr)
		return false;
	AAnimBreakpoint* next = animation->m_oBreakpoints.Begin();
	for (; next != animation->m_oBreakpoints.End(); next = next->Next())
	{
		if (next->GetBPTime() == breakpoint->GetBPTime() && next->GetType() == breakpoint->GetType())
			return true;
		if (next->GetBPTime() > breakpoint->GetBPTime())
			break;
	}
	animation->m_oBreakpoints.InsertBefore(new AAnimBreakpoint(*breakpoint), next);
	return true;
}

void AAnimationState::RemoveAllAnimBreakpoints()
{
	for (StateAnimation* animation = m_oAnimations.Begin(); animation != m_oAnimations.End();
	     animation = animation->Next())
		animation->m_oBreakpoints.DeleteAll();
}

Toshi::TNodeList<AAnimBreakpoint>* AAnimationState::GetAnimBreakpoints(unsigned int id)
{
	StateAnimation* animation = FindAnimation(m_oAnimations, id);
	return animation == nullptr || animation->m_oBreakpoints.Count() == 0 ? nullptr : &animation->m_oBreakpoints;
}

unsigned int AAnimationState::GetStateID() const
{
	return m_uiStateID;
}

bool AAnimationState::HasStart() const
{
	return GetFlag(FLAG_HAS_START);
}

bool AAnimationState::HasLoop() const
{
	return GetFlag(FLAG_HAS_LOOP);
}

bool AAnimationState::HasEnd() const
{
	return GetFlag(FLAG_HAS_END);
}

bool AAnimationState::HasMultipleEnds() const
{
	return GetFlag(FLAG_HAS_MULTIPLE_ENDS);
}

bool AAnimationState::IsModifier() const
{
	return GetFlag(FLAG_IS_MODIFIER);
}

bool AAnimationState::NeedIdleLock() const
{
	return m_uiStateID == OBJECT_ANIM_DRINK || m_uiStateID == OBJECT_ANIM_NOBLND;
}

bool AAnimationState::WillBlend(OBJECT_MOVEMENT_STATES, OBJECT_POSTURE_STATES, OBJECT_DAMAGE_STATES) const
{
	return true;
}

void AAnimationState::DumpAnimations() const
{
	for (const StateAnimation* animation = m_oAnimations.Begin(); animation != m_oAnimations.End();
	     animation = animation->Next())
		TCString().Format("  ID %i : %s\n", animation->m_uiID, animation->m_sName.GetString(0)).Print();
}

void AAnimationState::SetFlag(FLAGS flag, bool value)
{
	if (value)
		m_uiFlags |= 1u << flag;
	else
		m_uiFlags &= ~(1u << flag);
}

bool AAnimationState::GetFlag(FLAGS flag) const
{
	return (m_uiFlags & (1u << flag)) != 0;
}

unsigned int AAnimationState::GetRandomBodyAnimation() const
{
	if (m_iNumBodyAnimations == 0)
		return 0;
	int skipped = jpog::GetGameRandom().GetInt(m_iNumBodyAnimations);
	const StateAnimation* animation =
	    FindNode(m_oAnimations, [&skipped](const StateAnimation& other)
	             { return !HasFlag(&other, FLAG_HAS_START) && !HasFlag(&other, FLAG_HAS_END) && skipped-- == 0; });
	return animation == nullptr ? 0 : animation->m_uiID;
}
