#pragma once

#include "common/abi.h"

class AUnitDinosaur;

// What all visitors do (SimJP.exe). Not written yet, except for what is in AVisitorInterface.cpp.
class AVisitorInterface
{
public:
	static void TSTDCALL StaticUpdate(float time);
	static void TSTDCALL LeaveInGameState();
	static void TSTDCALL DinoSlaughtered(AUnitDinosaur* dinosaur);

protected:
	static int sm_aiCrowdChannels[4]; // the sounds of the crowd; -1 for none
};
