#include "game/AAnimatableObjectType.h"

#include "game/AAnimationState.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

namespace
{

const char* const STATE_NAMES[OBJECT_ANIM_COUNT] = {
    "special", "walk",    "run",   "turn",  "idle",  "sleep", "drink", "eat",   "tail", "look",
    "enter",   "point",   "call",  "fall",  "lie",   "getup", "def",   "cap",   "snap", "grab",
    "leap",    "grapple", "hit",   "stalk", "graze", "shake", "path",  "chew",  "sick", "fan",
    "amb",     "bld",     "mouth", "panic", "sit",   "rotor", "binoc", "shoot", "harn", "spcl",
    "vhc",     "lcarn",   "atk",   "obj",   "rest",  "hbut",  "climb", "lherb", "rcl",  "noblnd"};

// The part of the name after "_", or null; `state` becomes OBJECT_ANIM_COUNT if there is no such state.
const char* SplitName(const TCString& name, OBJECT_ANIM_STATES& state)
{
	state = OBJECT_ANIM_COUNT;
	const int separator = name.Find('_', 0);
	if (separator < 0 || name.Length() <= separator + 1)
		return nullptr;
	int index = 0;
	while (index < OBJECT_ANIM_COUNT && name.CompareNoCase(STATE_NAMES[index], separator) != 0)
		++index;
	state = static_cast<OBJECT_ANIM_STATES>(index);
	return name.GetString(separator + 1);
}

} // namespace

OBJECT_ANIM_STATES jpog::FindAnimState(const TCString& name)
{
	int index = 0;
	while (index < OBJECT_ANIM_COUNT && name.CompareNoCase(STATE_NAMES[index], -1) != 0)
		++index;
	return static_cast<OBJECT_ANIM_STATES>(index);
}

JPOG_DEFINE_CLASS(AAnimatableObjectType, TObject)

AAnimatableObjectType::AAnimatableObjectType() = default;

AAnimatableObjectType::~AAnimatableObjectType()
{
	for (AAnimationState* state : m_apStates)
		delete state;
}

bool AAnimatableObjectType::AddAnimation(const TCString& name, unsigned int id)
{
	OBJECT_ANIM_STATES state;
	const char* animationName = SplitName(name, state);
	if (state == OBJECT_ANIM_COUNT)
		return false;
	if (m_apStates[state] == nullptr)
	{
		m_apStates[state] = new AAnimationState();
		m_apStates[state]->Create(state);
	}
	m_apStates[state]->AddAnimation(TCString(animationName), id);
	return true;
}

AAnimationState* AAnimatableObjectType::GetState(OBJECT_ANIM_STATES state)
{
	// The original only checks this in the other function.
	return state >= OBJECT_ANIM_COUNT ? nullptr : m_apStates[state];
}

const AAnimationState* AAnimatableObjectType::GetState(OBJECT_ANIM_STATES state) const
{
	return state >= OBJECT_ANIM_COUNT ? nullptr : m_apStates[state];
}

OBJECT_ANIM_STATES AAnimatableObjectType::FindState(TCString& name)
{
	OBJECT_ANIM_STATES state;
	if (const char* animationName = SplitName(name, state))
	{
		const TCString copy(animationName);
		name = copy.GetString(0);
	}
	return state;
}

void AAnimatableObjectType::DumpStates() const
{
	for (int i = 0; i < OBJECT_ANIM_COUNT; ++i)
	{
		if (m_apStates[i] == nullptr)
		{
			TCString().Format("State %i = TNULL\n", i).Print();
			continue;
		}
		TCString().Format("State %i:\n", i).Print();
		m_apStates[i]->DumpAnimations();
	}
}
