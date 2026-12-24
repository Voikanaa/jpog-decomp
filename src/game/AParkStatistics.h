#pragma once

#include "common/abi.h"

// Counts what happens in the park (SimJP.exe). Not written yet: only what finished code uses.
class AParkStatistics
{
public:
	enum StatisticType : int // our names
	{
		STATISTIC_DINO_SPECIES = 10
	};

	void SetStatistic(StatisticType type, float value);
	void AccumulateStatistic(StatisticType type, float amount);
};
