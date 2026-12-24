#pragma once

#include "game/ARootState.h"
#include "game/AUnitProxy.h"

// A unit is selected (SimJP.exe). Not written yet: only what finished code uses.
class ASelectState : public ARootState
{
public:
	explicit ASelectState(Toshi::TManagedPtr<AUnitProxy> unit);
};
