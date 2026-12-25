#pragma once

namespace Toshi
{
class TVector2;
class TVector3;
} // namespace Toshi

class ARoadPoint;
class ASaveData;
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

	ARoadPoint* CreateRoadPoint(const Toshi::TVector2& position, bool);
	bool ConnectRoadPointToNeighbours(ARoadPoint* point);
	void SerialiseRoadPointPtr(ASaveData& data, const ARoadPoint* point);
	void DeserialiseRoadPointPtr(ASaveData& data, ARoadPoint*& point);
	float GetRoadDensityScore();
	int GetBinRoadAddonIndex();
	ARoadAddonType* GetRoadAddonType(int index);
};
