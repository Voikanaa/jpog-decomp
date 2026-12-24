#pragma once

#include "common/abi.h"

enum ETRAIT_TYPES : int // our names
{
	ETRAIT_UNIT,
	ETRAIT_VISIBLE,
	ETRAIT_ACTIVE,
	ETRAIT_DINO
};

// The names of the units' traits in the game's data (SimJP.exe).
class AUnitTraits
{
public:
	AUnitTraits() = default;
	AUnitTraits(const AUnitTraits& other) = default;
	AUnitTraits& operator=(const AUnitTraits& other);

	// Numbers count through all four groups; the first name for unknown ones.
	static const char* TSTDCALL GetTraitString(unsigned int trait);
	static const char* TSTDCALL GetTraitStringDirect(ETRAIT_TYPES type, unsigned int index);

private:
	static const char* sm_szUnitTraits[9];
	static const char* sm_szVisibleTraits[10];
	static const char* sm_szActiveTraits[14];
	static const char* sm_szDinoTraits[18];
};
