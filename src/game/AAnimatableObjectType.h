#pragma once

#include "common/layout.h"
#include "game/AAnimationStates.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{
class TCString;
} // namespace Toshi

class AAnimationState;

// All animations of a type of objects (SimJP.exe), by what the object does.
class AAnimatableObjectType : public Toshi::TObject
{
public:
	AAnimatableObjectType();
	AAnimatableObjectType(const AAnimatableObjectType&) = delete;
	AAnimatableObjectType& operator=(const AAnimatableObjectType&) = delete;
	~AAnimatableObjectType() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// The name is "<state>_<name>", and the state can be shortened. False if there is no such state.
	bool AddAnimation(const Toshi::TCString& name, unsigned int id);

	// Null if the type has none for this state.
	AAnimationState* GetState(OBJECT_ANIM_STATES state);
	const AAnimationState* GetState(OBJECT_ANIM_STATES state) const;

	// The state in an animation's name, which it removes from the name; OBJECT_ANIM_COUNT if there is no such state.
	static OBJECT_ANIM_STATES TSTDCALL FindState(Toshi::TCString& name);

	void DumpStates() const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AAnimationState* m_apStates[OBJECT_ANIM_COUNT] = {};
};

JPOG_ASSERT_SIZE(AAnimatableObjectType, 0xCC);

namespace jpog
{

// A state by its whole name; OBJECT_ANIM_COUNT if there is no such state.
OBJECT_ANIM_STATES FindAnimState(const Toshi::TCString& name);

} // namespace jpog
