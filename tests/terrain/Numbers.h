#pragma once

#include "toshi/kernel/math/TRandom.h"

namespace jpog::test
{

// Our own numbers, so that both versions get the same.
class Numbers
{
public:
	explicit Numbers(unsigned int seed) { m_oRandom.SetSeed(seed); }
	int Int(int min, int max) { return m_oRandom.GetInt(min, max); }
	unsigned int UInt(int min, int max) { return static_cast<unsigned int>(Int(min, max)); }
	float Float(float min, float max) { return m_oRandom.GetFloatMinMax(min, max); }

private:
	Toshi::TRandom m_oRandom;
};

} // namespace jpog::test
