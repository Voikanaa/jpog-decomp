#pragma once

#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace jpog
{

// Chooses one of several things at random; a larger weight makes a thing more likely. The original has this inline.
template <class T> class WeightedChoice
{
public:
	void Add(T weight)
	{
		m_total = weight + m_total;
		m_aSums.push_back(m_aSums.empty() ? weight : weight + m_aSums.back());
	}

	T GetTotal() const { return m_total; }

	// Things without a weight are never chosen. The number of things if none can be.
	int Choose() const
	{
		const float share = GetGameRandom().GetFloat() * (-Toshi::TMath::FLOATEPSILON + 1.0f);
		const T value = std::min(static_cast<T>(static_cast<float>(m_total) * share), m_total);
		std::size_t i = 0;
		while (i < m_aSums.size() && !(m_aSums[i] > 0 && m_aSums[i] > value))
			++i;
		return static_cast<int>(i);
	}

private:
	std::vector<T> m_aSums; // of the weights so far
	T m_total = 0;
};

} // namespace jpog
