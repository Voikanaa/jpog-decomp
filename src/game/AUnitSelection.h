#pragma once

#include "common/abi.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

class AUnit;

// The unit that the player has selected (SimJP.exe). Not written yet: only what finished code uses.
class AUnitSelection
{
public:
	AUnit* GetSelectedUnit(); // or null
	void SetSelectedUnit(const AUnit* unit);
	// Where to look at: a part of its body or, for buildings, above the ground.
	static void TSTDCALL GetExactUnitPosition(AUnit* unit, Toshi::TVector3& position);

	static void RequestStateUpdate() { m_bStateUpdateNeeded = true; } // our name

private:
	static bool m_bStateUpdateNeeded;
};
