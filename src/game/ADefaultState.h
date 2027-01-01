#pragma once

#include "game/ARootState.h"

// Nothing is selected and nothing is being built (SimJP.exe). Not written yet: only what finished code uses.
class ADefaultState : public ARootState
{
public:
	static Toshi::TClass m_sClass;

	// Whether it follows the selected unit when it comes back.
	static bool TSTDCALL GetChangeCameraOnActivate() { return sm_bChangeCameraOnActivate; }
	static void TSTDCALL ChangeCameraOnActivate(bool isChanged) { sm_bChangeCameraOnActivate = isChanged; }

private:
	static bool sm_bChangeCameraOnActivate;
};
