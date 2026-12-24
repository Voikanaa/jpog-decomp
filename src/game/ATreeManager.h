#pragma once

#include "common/abi.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

// Has all trees (SimJP.exe). Not written yet: only what finished code uses.
class ATreeManager
{
public:
	// A tree between the corners; false if there is none.
	bool GetType1PointInRegion(int left, int top, int right, int bottom, Toshi::TVector3& position);
	void ReduceDensity(unsigned int x, unsigned int z, unsigned int amount);
};
