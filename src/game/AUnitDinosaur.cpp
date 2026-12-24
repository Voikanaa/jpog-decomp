#include "game/AUnitDinosaur.h"

#include "game/AUnitManager.h"

int AUnitDinosaur::GetNumSickDinosaurs()
{
	int count = 0;
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (const AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (!unit->IsDying() && unit->IsDinosaur() && !unit->IsUnitDead() && unit->IsSick())
			++count;
	return count;
}
