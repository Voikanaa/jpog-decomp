#pragma once

#include "game/AUnitProxy.h"

class ASteerTraits;
class AUnit;

namespace jpog
{

// What the portable game code needs of AUnit, until that class is reimplemented. Each program defines these.
const Toshi::TManagedPtr<AUnitProxy>& GetUnitProxy(const AUnit& unit);
unsigned int GetUnitId(const AUnit& unit);
const ASteerTraits& GetUnitSteerTraits(AUnit& unit);

} // namespace jpog
