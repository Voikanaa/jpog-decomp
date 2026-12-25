#pragma once

#include "game/AInteriorNetworkNames.h"

class AInteriorLink;
class AUnitBuilding;

// Where a building touches a road (SimJP.exe). Not written yet: only what finished code uses.
class ABuildingExit
{
public:
	AInteriorLink* GetInteriorLinkForNetwork(AUnitBuilding& building, AInteriorNetworkNames::NetworkTypes network,
	                                         int index);

	int m_iNumInteriorLinks = 0;
};
