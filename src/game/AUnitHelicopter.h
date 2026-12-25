#pragma once

#include "game/AUnitStaff.h"

// A helicopter (SimJP.exe). Not written yet: only what finished code uses.
class AUnitHelicopter : public AUnitStaff
{
public:
	virtual bool AssignTask(const AServiceTarget* target) = 0;

	bool HasArrivedAtIsland() const { return m_bArrived; }

	static Toshi::TClass m_sClass;

protected:
	bool m_bArrived = true;
};

// What the helicopters of rangers and vets share (SimJP.exe). Not written yet.
class AUnitHelicopterCommon : public AUnitHelicopter
{
public:
	virtual bool IsIdle() const = 0;
	virtual void CmdReturnToDepot(bool) = 0;

	void SetUpgradeEnable(int upgrade, bool isEnabled); // one of ARangerControllerList
};
