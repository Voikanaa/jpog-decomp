#pragma once

#include "common/abi.h"

// Counts what happens in the park (SimJP.exe). Not written yet: only what finished code uses.
class AParkStatistics
{
public:
	enum StatisticType : int; // names unknown

	void AccumulateStatistic(StatisticType type, float amount);
};
