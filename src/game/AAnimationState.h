#pragma once

#include "common/layout.h"
#include "game/AAnimBreakpoint.h"
#include "game/AAnimationStates.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"

namespace jpog
{

struct StateAnimation : Toshi::TNodeList<StateAnimation>::TNode
{
	StateAnimation(const char* name, unsigned int id) : m_sName(name), m_uiID(id), m_uiFlags(0) {}

	Toshi::TCString m_sName;
	unsigned int m_uiID;
	Toshi::TNodeList<AAnimBreakpoint> m_oBreakpoints; // by time
	unsigned int m_uiFlags;                           // bits with the numbers of FLAG_HAS_START to FLAG_HAS_END
};

} // namespace jpog

// The animations a type of objects has for one state (SimJP.exe): "st" starts it, "lp" repeats, "ed" ends it, and
// others, such as "01", are variants of the middle. Longer names end in one of these: "swim_lp".
class AAnimationState : public Toshi::TObject
{
public:
	AAnimationState();
	~AAnimationState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Create(unsigned int stateID); // one of OBJECT_ANIM_STATES
	void AddAnimation(const Toshi::TCString& name, unsigned int id);

	// These give 0 if there is none.
	unsigned int GetAnimationID(const Toshi::TCString& name) const;
	unsigned int GetRandomAnimationID(const Toshi::TCString& nameStart) const; // one of the first ten
	unsigned int GetFirstAnimationID() const;
	unsigned int GetLastAnimationID() const;
	unsigned int GetNextAnimation(unsigned int id) const; // after a start or a loop
	const char* GetAnimName(unsigned int id) const;

	bool IsStart(unsigned int id) const;
	bool IsLoop(unsigned int id) const;
	bool IsEnd(unsigned int id) const;

	// Keeps a copy, unless there is one of the same type at that time. False if there is no such animation.
	bool AddAnimBreakpoint(const Toshi::TCString& animationName, AAnimBreakpoint* breakpoint);
	void RemoveAllAnimBreakpoints();
	Toshi::TNodeList<AAnimBreakpoint>* GetAnimBreakpoints(unsigned int id); // in order; null if there are none

	unsigned int GetStateID() const;
	bool HasStart() const;
	bool HasLoop() const;
	bool HasEnd() const;
	bool HasMultipleEnds() const;
	bool IsModifier() const;
	bool NeedIdleLock() const;
	bool WillBlend(OBJECT_MOVEMENT_STATES movement, OBJECT_POSTURE_STATES posture,
	               OBJECT_DAMAGE_STATES damage) const; // always

	void DumpAnimations() const;

protected:
	enum FLAGS // our names
	{
		FLAG_HAS_START,
		FLAG_HAS_LOOP,
		FLAG_HAS_END,
		FLAG_HAS_MULTIPLE_ENDS,
		FLAG_IS_MODIFIER // never set
	};

	void SetFlag(FLAGS flag, bool value);
	bool GetFlag(FLAGS flag) const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned int GetRandomBodyAnimation() const; // neither a start nor an end

	Toshi::TNodeList<jpog::StateAnimation> m_oAnimations;
	unsigned int m_uiFlags;
	int m_iNumBodyAnimations;
	unsigned int m_uiStateID;
	// Which other states it goes together with; nothing reads them.
	short m_iMovementStates;
	short m_iPostureStates;
	short m_iDamageStates;
};

JPOG_ASSERT_SIZE(AAnimationState, 0x28);
