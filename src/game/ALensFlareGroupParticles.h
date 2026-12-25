#pragma once

#include "toshi/kernel/math/TVector3.h"

// The lights of the lamps in the park (SimJP.exe, which exports none of it; our names). Not written yet: only what
// finished code uses.
class ALensFlareGroupParticles
{
public:
	static constexpr int NUM_TYPES = 11;

	static int FindType(const char* model); // NUM_TYPES if the model has no lights

	signed char Add(int type, const Toshi::TVector3& position, float angle); // gives their number, or -1
	void Remove(int type, signed char number);
};
