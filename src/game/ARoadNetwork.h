#pragma once

namespace Toshi
{
class TVector3;
} // namespace Toshi

class ARoadPoint;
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
	static ARoadNetwork* TSTDCALL GetRoadNetwork();
	ARoadPoint* GetClosestRoadPoint(const Toshi::TVector3& position, float radius) const; // or null

	float GetRoadDensityScore();
	int GetBinRoadAddonIndex();
	ARoadAddonType* GetRoadAddonType(int index);
};
