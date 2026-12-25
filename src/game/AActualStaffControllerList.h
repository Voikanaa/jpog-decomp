#pragma once

#include "game/AServiceTarget.h"
#include "toshi/kernel/TObject.h"

class AUnit;

// The staff of one kind and what they have to do (SimJP.exe). Not written yet: only what finished code uses.
class AActualStaffControllerList : public Toshi::TObject
{
public:
	int GetNumControllers() { return m_iNumControllers; }
	int GetTotalNumStaff() { return m_iTotalNumStaff; }
	int NumUnclaimedTargets() const;
	void AddServiceTarget(AServiceTarget* target); // takes it over
	void RemoveServiceTarget(AUnit* unit);
	AServiceTarget* UpdateServiceTarget(AUnit* unit, AServiceTarget::TargetType type); // adds it if it is new

protected:
	int m_iNumControllers = 0;
	int m_iTotalNumStaff = 0;
};

class ARangerControllerList : public AActualStaffControllerList
{
public:
	bool m_bCanRescue = false; // our name: an upgrade
};

class ACleanerControllerList : public AActualStaffControllerList
{
};
