#pragma once

#include "common/abi.h"

// The player's money (SimJP.exe). Not written yet: only what finished code uses.
class APlayerInfo
{
public:
	enum MoneyType : int // our names
	{
		MONEY_FOSSILS_SOLD = 3,
		MONEY_FOSSILS_BOUGHT = 6,
		MONEY_RESEARCH = 7
	};

	bool HaveCost(int amount, MoneyType type); // pays it; false if there is not enough
	void EarnProfit(int amount, MoneyType type);
};
