#pragma once

#include "game/ARootState.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AUnitProxy;

// The player sends someone to repair fences (SimJP.exe). Not written yet: only what finished code uses.
class AUnitMaintenanceState : public ARootState
{
public:
	explicit AUnitMaintenanceState(Toshi::TManagedPtr<AUnitProxy> unit); // null for none
};
