#pragma once

class AUnitFactoryUnitType;

// A kind of thing next to roads, such as bins (SimJP.exe). Not written yet: only what finished code uses.
class ARoadAddonType
{
public:
	AUnitFactoryUnitType* GetUnitFactoryType();
};

// The roads of the park (SimJP.exe). Not written yet: only what finished code uses.
class ARoadNetwork
{
public:
	float GetRoadDensityScore();
	int GetBinRoadAddonIndex();
	ARoadAddonType* GetRoadAddonType(int index);
};
