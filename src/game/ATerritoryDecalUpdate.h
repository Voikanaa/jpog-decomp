#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"

class AUnitTerritory;

// Fades the marks on the ground around a dinosaur's territory (SimJP.exe). Not written yet: only what finished code
// uses.
class ATerritoryDecalUpdate : public Toshi::TNodeList<ATerritoryDecalUpdate>::TNode
{
public:
	ATerritoryDecalUpdate();
	virtual ~ATerritoryDecalUpdate();

	void SetUpdateOn(AUnitTerritory& territory, float amount);
	bool Update(float time); // true when it is done
	bool IsTerritory(const AUnitTerritory& territory);

private:
	unsigned char m_abUnknown[0x24 - 4 * sizeof(void*)]; // its members
};
