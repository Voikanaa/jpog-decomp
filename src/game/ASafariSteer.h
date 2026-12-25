#pragma once

#include "common/abi.h"
#include "game/ASteer.h"

// Drives a car (SimJP.exe). Not written yet: only what finished code uses.
class ASafariSteer : public ASteer
{
public:
	bool IsSteerState(const int& state);
	void StopSteer();
	void StartSteer();

	// Where a car can drive, as heights with y pointing down (JeepMinAltitude and JeepMaxAltitude).
	static JPOG_CONST_RESULT float TSTDCALL ImpassableWaterDepth();
	static JPOG_CONST_RESULT float TSTDCALL ImpassableMountainHeight();
	static bool TSTDCALL IsDeepWater(const unsigned int& x, const unsigned int& z, float& height);
};
