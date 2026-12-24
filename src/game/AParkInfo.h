#pragma once

#include "common/abi.h"

// What visitors think of the park, and its rating (SimJP.exe). Not written yet: only what finished code uses.
class AParkInfo
{
public:
	int GetCurrent10Rating() const; // half stars, from 0 to 10
};
