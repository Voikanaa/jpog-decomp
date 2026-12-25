#pragma once

#include "game/AActiveUnit.h"

// A dinosaur (SimJP.exe). Not written yet: only what finished code uses.
class AUnitDinosaur : public AActiveUnit
{
public:
	enum EMUSTERPRIORITY : int;

	static int TSTDCALL GetNumSickDinosaurs(); // alive

	virtual bool GetStuckFlag() const;
	virtual int GetKillCount() const;
	bool IsProperDinosaur() const; // not one of the small animals
	bool IsCarnivore() const;
	unsigned int GetKillCause() const;
	const char* GetKillCauseString(unsigned int cause);

	int GetDinoIndex(); // in the ADinoList
	bool IsComatose() const;
	void ClearComatose();
	void MusterUnit(const Toshi::TVector3& position, const AUnit& unit, EMUSTERPRIORITY priority);
	bool AddKillExpScore(int kills, float score, bool isShown);
	bool SetHealthFlash();
	bool DecreaseRampageTime(float time);
	float GetRampageTime();
	bool SetRampageTime(float time);
	bool SetMaxRampageTime(float time);

	static Toshi::TClass m_sClass;
};
