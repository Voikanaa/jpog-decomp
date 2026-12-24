#pragma once

#include <cmath>

namespace jpog::simjpterrain
{

// The slope around levelled ground.
struct Slope
{
	float m_fTarget; // the height of the levelled ground
	float m_fSlope;  // cells per metre

	// How much a height at some distance changes: 1 is all the way to the target, 0 or less is beyond the slope.
	float GetShare(float distance, float height) const
	{
		const float steepness = 1.0f / m_fSlope;
		const float excess = m_fTarget > height ? (distance * -steepness + m_fTarget) - height
		                                        : height - (distance * steepness + m_fTarget);
		return excess / std::fabs(m_fTarget - height);
	}
	float Change(float height, float share) const { return (m_fTarget - height) * share + height; }
};

} // namespace jpog::simjpterrain
