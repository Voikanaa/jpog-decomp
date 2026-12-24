#pragma once

#include "toshi/kernel/TObject.h"

// The staff of one kind and what they have to do (SimJP.exe). Not written yet: only what finished code uses.
class AActualStaffControllerList : public Toshi::TObject
{
public:
	int GetNumControllers() { return m_iNumControllers; }
	int GetTotalNumStaff() { return m_iTotalNumStaff; }
	int NumUnclaimedTargets() const;

protected:
	int m_iNumControllers = 0;
	int m_iTotalNumStaff = 0;
};

class ARangerControllerList : public AActualStaffControllerList
{
};

class ACleanerControllerList : public AActualStaffControllerList
{
};
