#pragma once

#include "toshi/kernel/TObject.h"

// A piece of a road between two points (SimJP.exe). Not written yet: only what finished code uses.
class ARoadSegment : public Toshi::TObject
{
public:
	int GetUserCount() const; // the units on it
};
