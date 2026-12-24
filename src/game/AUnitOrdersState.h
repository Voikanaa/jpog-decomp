#pragma once

#include "game/ARootState.h"
#include "game/AUnitOrders.h"

// The menu of a unit's orders (SimJP.exe). Not written yet: only what finished code uses.
class AUnitOrdersState : public ARootState
{
public:
	AUnitOrdersState(Toshi::TManagedPtr<AUnitProxy> unit, AUnitOrder::Type type);
};
