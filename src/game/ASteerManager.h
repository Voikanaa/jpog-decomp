#pragma once

#include "common/abi.h"
#include "toshi/kernel/TScheduler.h"

namespace Toshi
{
class TVector2;
}

// Moves everything that steers (SimJP.exe). Not written yet: only what finished code uses.
class ASteerManager : public Toshi::TTask
{
public:
	static ASteerManager* TSTDCALL GetSteerManager();

	// Whether a unit of the level can go there.
	bool IsPassable(Toshi::TVector2& position, unsigned int level);
	bool IsPassable(int x, int z, unsigned int level);
	bool GetRandomPoint(Toshi::TVector2& point, unsigned int level, bool);

	void UpdatePathfinding(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, bool);

	bool OnUpdate(float time) override;
};
