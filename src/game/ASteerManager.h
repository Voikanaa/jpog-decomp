#pragma once

#include "common/abi.h"
#include "toshi/kernel/TScheduler.h"

// Moves everything that steers (SimJP.exe). Not written yet: only what finished code uses.
class ASteerManager : public Toshi::TTask
{
public:
	static ASteerManager* TSTDCALL GetSteerManager();

	bool OnUpdate(float time) override;
};
