#pragma once

#include "common/layout.h"
#include "game/APathfindingNetwork.h"
#include "game/ARoadAddonType.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TCString;
class TPlane;
class TTerrainDecal;
class TTerrainSection;
class TVector3;
} // namespace Toshi

class ARoadPoint;
class ASaveData;
class ASimJPTerrain;

// The roads of the park (SimJP.exe): their points, in lists for squares of the terrain, and what stands next to them.
class ARoadNetwork : public APathfindingNetwork
{
public:
	ARoadNetwork();
	ARoadNetwork(const ARoadNetwork&) = delete;
	ARoadNetwork& operator=(const ARoadNetwork&) = delete;
	~ARoadNetwork() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Recompute() override;
	void Draw() override;
	void StepRecompute() override;
	virtual bool Create(); // needs the terrain and the units

	static ARoadNetwork* TSTDCALL GetRoadNetwork();
	static AUnitFactoryUnitType* TSTDCALL GetUnitTypeForRoad(); // counts and limits the points
	static bool TSTDCALL AreUnderRoadLimit();

	void Update(float time);
	void Render(Toshi::TPlane* planes, unsigned int planeCount, Toshi::TTerrainSection* sections);

	// Builds a road from one place to another, if there is a way.
	void CreateRoad(const Toshi::TVector2& start, const Toshi::TVector2& end);
	ARoadPoint* CreateRoadPoint(const Toshi::TVector2& position, bool isPaid); // or gives the existing one
	bool ConnectRoadPointToNeighbours(ARoadPoint* point);
	void AddRoadSegment(const Toshi::TVector2& start, const Toshi::TVector2& end, bool updateAddon);
	void AddRoadSegment(ARoadPoint& start, ARoadPoint& end, bool updateAddon);
	void DestroyRoadPoint(const Toshi::TVector2& position);
	void RemoveSegmentsOnRoadPoint(const Toshi::TVector2& position);
	void RemoveRoadPoint(ARoadPoint* point); // from the lists only
	void DestroyRoads();
	void SafeDestroyRoads(); // keeps the points with buildings
	// The road on a building's ground, only a picture.
	static Toshi::TTerrainDecal* TSTDCALL CreateAestheticRoadSegment(Toshi::TVector2& start, Toshi::TVector2& end);

	ARoadPoint* GetRoadPoint(const Toshi::TVector3& position) const; // or null
	ARoadPoint* GetRoadPoint(const Toshi::TVector2& position) const;
	ARoadPoint* GetRoadPoint(int x, int z) const;                                         // the exact place
	ARoadPoint* GetClosestRoadPoint(const Toshi::TVector3& position, float radius) const; // or null
	int GetRoadCount();
	float GetRoadDensityScore(); // higher if visitors crowd

	void CheckForAddDirty();
	static bool TSTDCALL IsRoadDirty(unsigned int x, unsigned int z); // for buildings' roads; the same for a place

	ARoadAddonType* GetRoadAddonType(int index);
	int GetRandomRoadAddonTypeIndexForStyle(ARoadAddonType::PositionStyle style); // -1 if there is none
	int GetRoadAddonTypeIndexForModel(Toshi::TCString model);
	int GetBinRoadAddonIndex();
	int GetBenchRoadAddonIndex();

	// The terrain's cells have all that is saved of roads. They have dirt, benches and bins only while they are saved.
	void PreSerialise();
	bool Serialise(ASaveData& data); // after the terrain
	bool Deserialise(ASaveData& data);
	void PostDeserialise();
	void SerialiseRoadPointPtr(ASaveData& data, const ARoadPoint* point);
	void DeserialiseRoadPointPtr(ASaveData& data, ARoadPoint*& point);

	static const float s_fMaxLengthScale; // of roads, compared to the shortest way
	static const float s_fTextureTiling;
	static const float s_fMaxRangeForRoadFlagCheck;
	static const float s_fRoadWidth;
	static const float s_fIntersectionRadius;
	static const unsigned char s_iUICoordInvalid;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void AddObstacle(Toshi::TVector2* points, int count, bool) override;
	void AddObstacle(AZone& zone) override;
	void BuildBaseZone() override;
	void LoadAddonNames();
	void ProcessUnknowns(int count); // updates what attracts visitors at some more points

	static const float scm_fTemptationUpdateTime;
	static const int scm_iTemptationsProcessedPerCycle;
	static AUnitFactoryUnitType* sm_pRoadUnitType;

	Toshi::TNodeList<ARoadPoint>* m_pPoints; // m_iNumSquares in x and in z
	unsigned int m_uiSquareShift;            // their size
	int m_iNumSquares;
	Toshi::TNodeList<ARoadPoint> m_oUnused; // always empty
	ASimJPTerrain* m_pTerrain;              // not used
	float m_fDirtTime;                      // until the next update
	float m_fTemptationTime;
	Toshi::TArray<ARoadAddonType*> m_aAddonTypes; // owned
	int m_iProcessedSquare;                       // where ProcessUnknowns goes on
	ARoadPoint* m_pNextProcessed;                 // or null for the square's first point
};

JPOG_ASSERT_SIZE(ARoadNetwork, 0x48);
