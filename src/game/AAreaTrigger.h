#pragma once

#include "game/ACollider2D.h"
#include "game/ATrigger.h"

// Happens when a unit enters an area of the map (SimJP.exe). Not written yet: only what finished code uses.
class AAreaTrigger : public ATrigger
{
public:
	const Toshi::TVector2& GetTargetPos() const;

private:
	friend class AMission;

	ACollider2D& GetAreaTrigger();
};
