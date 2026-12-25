#pragma once

#include "game/AParkManager.h"
#include "game/AUnitComponent.h"
#include "toshi/kernel/containers/TNodeList.h"

// Where visitors come to the park (SimJP.exe). Not written yet: only what finished code uses.
class AParkEntranceComponent : public AUnitComponent, public Toshi::TNodeList<AParkEntranceComponent>::TNode
{
public:
	virtual void UpdateParkState(AParkManager::ParkState state);

	void InitiateArrival(unsigned int visitors, unsigned int entryFee);
	bool IsArrivalInProgress() const;
	bool FreeForArrival() const;

	static Toshi::TClass m_sClass;
};
