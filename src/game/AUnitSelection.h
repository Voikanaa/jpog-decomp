#pragma once

class AUnit;

// The unit that the player has selected (SimJP.exe). Not written yet: only what finished code uses.
class AUnitSelection
{
public:
	AUnit* GetSelectedUnit(); // or null
	void SetSelectedUnit(const AUnit* unit);

	static void RequestStateUpdate() { m_bStateUpdateNeeded = true; } // our name

private:
	static bool m_bStateUpdateNeeded;
};
