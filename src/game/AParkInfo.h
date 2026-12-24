#pragma once

#include "common/abi.h"

// What visitors think of the park, and its rating (SimJP.exe). Not written yet: only what finished code uses.
class AParkInfo
{
public:
	int GetCurrent10Rating() const; // half stars, from 0 to 10
	float GetAverageSec() const { return m_fAverageSec; }
	float GetAveragePop() const { return m_fAveragePop; }
	void UpdateThroughput();       // how many visitors come
	void UpdateFinancialQuarter(); // at its end

private:
	float m_fAverageSec = 0.0f; // how safe visitors feel
	float m_fAveragePop = 0.0f; // how many there are
};
