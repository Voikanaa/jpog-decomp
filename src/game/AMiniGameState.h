#pragma once

#include "common/abi.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

class AUnit;

// A game with the dinosaurs, such as shooting them from a helicopter (SimJP.exe). Not written yet: only what finished
// code uses.
class AMiniGameState
{
public:
	// The sphere in which something hits a unit.
	static void TSTDCALL GetUnitCollisionCentre(AUnit* unit, Toshi::TVector3& centre);
	static float TSTDCALL GetUnitCollisionRadius(AUnit* unit); // -1 without one
};
