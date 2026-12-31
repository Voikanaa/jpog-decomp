#pragma once

#include "game/ACameraMove.h"
#include "game/ADissolveState.h"

// The camera flies along a way (SimJP.exe), then another state follows. Not written yet: only what finished code uses.
class AScriptMoveState : public ARootState
{
public:
	AScriptMoveState(ACameraMove::Transition* transition, bool canStop, ARootState* nextState, float darkenTime,
	                 float blackTime, float brightenTime);

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	ADissolveState* GetNextDissolveState();
};
