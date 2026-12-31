#pragma once

#include "game/ARootState.h"

// Nothing is selected and nothing is being built (SimJP.exe). Not written yet: only what finished code uses.
class ADefaultState : public ARootState
{
public:
	static Toshi::TClass m_sClass;

private:
	friend class AUnitVehicle;

	static bool sm_bChangeCameraOnActivate;
};
