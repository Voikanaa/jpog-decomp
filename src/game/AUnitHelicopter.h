#pragma once

#include "game/AUnitStaff.h"

// What helicopters of the staff and of visitors share (SimJP.exe). Not written yet.
class AUnitHelicopterCommon : public AUnitStaff
{
};

// A helicopter (SimJP.exe). Not written yet: only what finished code uses.
class AUnitHelicopter : public AUnitHelicopterCommon
{
public:
	static Toshi::TClass m_sClass;
};
