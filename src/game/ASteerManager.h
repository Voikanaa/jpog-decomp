#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"

#include <cstdint>
#include <memory>

namespace Toshi
{
class TCString;
class TVector3;
} // namespace Toshi

class ACreatureSteer;
struct ACreatureSteerInfluence;

// A cell on a way that ASteerManager has found. Our names for the members of these three.
class APathElement : public Toshi::TNodeList<APathElement>::TNode
{
public:
	short m_sX;
	short m_sZ;
	float m_fCost; // from the start
	float m_fEstimate;
	APathElement* m_pPrevious = nullptr; // the way here
	unsigned int m_uiDepth : 31;         // the number of cells from the start
	unsigned int m_bIsShortcut : 1;      // ACreatureSteer has skipped the cells before it
	unsigned char m_uiDirection;         // the way there, see GetOctant
};

// The edge of something that blocks the way: along x or along z.
struct ASteerLine
{
	Toshi::TVector2 m_oStart;
	Toshi::TVector2 m_oEnd;
	bool m_bIsPoint;
};

struct ASteerRandomPoints
{
	Toshi::TVector2 m_oPosition;
	float m_fRating;
};

// Finds the ways of units that walk on the terrain (SimJP.exe): a map of cells of 4x4 for each level. Level 0 is for
// people and small dinosaurs, level 1 for large ones.
class ASteerManager : public Toshi::TTask
{
public:
	static constexpr int NUM_LEVELS = 2;

	ASteerManager();
	ASteerManager(const ASteerManager&) = delete;
	ASteerManager& operator=(const ASteerManager&) = delete;
	~ASteerManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;
	static ASteerManager* TSTDCALL GetSteerManager();

	bool OnCreate() override;
	bool OnUpdate(float time) override;
	virtual bool Initialise(); // the maps of the whole terrain

	// Updates the maps after a change of the terrain or of what stands on it. The region is in the terrain's units.
	void UpdatePathfinding(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
	                       bool clearPaths);
	void FilterPathfindingLand(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
	                           unsigned int level); // in cells
	// Whether a unit of this size fits at a cell, if it moves a bit: 0, and by how much. Otherwise CELL_TOO_NARROW.
	unsigned char UpdatePathfindingTestLocation(int x, int z, float radius, unsigned int level,
	                                            Toshi::TVector2& offset);
	void ComputeLineDatabase(ASteerLine* const lines, unsigned int level, int left, int top, int right, int bottom,
	                         int& numLines, int& numHorizontal, int& numVertical);

	// Find a way of at most `maxLength` cells; if it is longer, only its beginning. The elements belong to this class:
	// give them back with DiscardPath. False if there is no way.
	bool AStar(Toshi::TNodeList<APathElement>* path, Toshi::TVector2* start, Toshi::TVector2* end,
	           unsigned int maxLength, unsigned int level, float passabilityWeight);
	// For a unit that faces a direction and needs time to turn. `length` is that of the longest way it looked at.
	bool AStar(Toshi::TNodeList<APathElement>* path, Toshi::TVector2* start, Toshi::TVector2* end,
	           unsigned int maxLength, unsigned int level, Toshi::TVector2& facing, float turnWeight,
	           float passabilityWeight, unsigned int& length);
	float AStarHeuristic(unsigned short startX, unsigned short startZ, unsigned short endX, unsigned short endZ);
	// The closest cell where a unit can be.
	bool BredthFirst(Toshi::TNodeList<APathElement>* path, Toshi::TVector2* position, unsigned int maxDistance,
	                 unsigned int level);
	void DiscardPath(Toshi::TNodeList<APathElement>* path);
	// What is in the way of a creature in the next seconds; returns how many influences it has written.
	unsigned int AvoidOtherObjects(float time, ACreatureSteer* creature, unsigned int max,
	                               ACreatureSteerInfluence* influences);

	// Whether a unit of the level can go there.
	bool IsPassable(Toshi::TVector2& position, unsigned int level);
	bool IsPassable(int x, int z, unsigned int level);
	bool IsPassable(int x, int z, unsigned int level, unsigned char limit);
	float GetPassability(float x, float z, unsigned int level); // 0 to 255, between the cells
	float GetPassabilityRaw(int cell, unsigned int level) const;
	unsigned char GetBytePassabilityRaw(int cell, unsigned int level) const;
	unsigned char GetBytePassability(int x, int z, unsigned int level) const;
	unsigned char GetBytePassability(float x, float z, unsigned int level) const;

	// Between positions and cells.
	void PosToPF(int& x, int& z, Toshi::TVector2& position, unsigned int level) const;
	void PFToPos(Toshi::TVector2& position, unsigned int level, int x, int z) const;
	void PFToPos_Offset(Toshi::TVector2& position, unsigned int level, int x, int z) const; // where a unit fits
	float GetLandScale() const;
	float GetOOLandScale() const; // 1 / GetLandScale
	unsigned int GetLandSizeX() const;
	unsigned int GetLandSizeZ() const;

	// A place to go to: on land, or at the water. False if there is none.
	bool GetRandomPoint(Toshi::TVector2& point, unsigned int level, bool isAtWater);
	bool GetRandomRangePoint(Toshi::TVector2& point, const Toshi::TVector3& centre, float range, unsigned int level,
	                         bool isAtWater); // anywhere if there is none in the range
	void RandomPointsUpdate(unsigned int level, bool isAtWater, unsigned int left, unsigned int top, unsigned int right,
	                        unsigned int bottom);

	void SaveRegionsAsPPM(const Toshi::TCString& file, unsigned int level); // a picture of the map
	unsigned int GetDebugColor(unsigned char passability);

protected:
	unsigned int RandomPointsSection(ASteerRandomPoints* points, int left, int top, int right, int bottom,
	                                 unsigned int maxPoints, unsigned int level, bool isAtWater);
	float RatePoint(int x, int z, unsigned int level); // up to 1: far from what blocks the way

	unsigned char GetOctant(Toshi::TVector2& direction); // clockwise, from 0 for +z

	// The elements of the search.
	APathElement* GetPathElement(); // null if none is left
	APathElement* PopPathElement(); // the best open one, or null
	APathElement* AStarOpenElement(float cost, float estimate, short x, short z, APathElement* previous,
	                               unsigned char direction);
	void AStarCloseAnOpenElement(APathElement* element);
	void FreePath();
	void NewVisitID();
	void Visit(int cell, unsigned int level);
	int HasVisited(int cell, unsigned int level) const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const int sm_iAStarElementsSize;
	// For each level.
	static float ms_fpDefaultDepthTollerances[NUM_LEVELS]; // of water
	static float ms_fpDefaultGradTollerances[NUM_LEVELS];
	static float ms_fpDefaultRadii[NUM_LEVELS];
	static bool ms_bpDefaultUseBuildings[NUM_LEVELS];
	static bool ms_bpDefaultUseTreess[NUM_LEVELS];

	static constexpr int MAX_SECTIONS = 30; // in each direction, for the random points

	std::uint32_t m_uiVisitID;
	Toshi::TRandom m_oRandom;
	unsigned int m_auiPointsPerSection[NUM_LEVELS];
	unsigned int m_auiNumSections[NUM_LEVELS]; // in each direction
	std::unique_ptr<APathElement[]> m_pElements;
	Toshi::TNodeList<APathElement> m_oFree;
	Toshi::TNodeList<APathElement> m_oClosed;
	Toshi::TNodeList<APathElement> m_oOpen;                   // the best first
	std::unique_ptr<std::uint32_t[]> m_puiVisits;             // of the cells: the search that was there last
	std::unique_ptr<unsigned char[]> m_apCells[NUM_LEVELS];   // see CellValue in the source file
	std::unique_ptr<unsigned char[]> m_apOffsets[NUM_LEVELS]; // where a unit fits in a cell: x and z in 4 bits each
	unsigned int m_uiLandSizeX;                               // in cells
	unsigned int m_uiLandSizeZ;
	float m_fLandScale;
	float m_fOOLandScale;
	Toshi::TVector2 m_aavPoints[2][NUM_LEVELS][MAX_SECTIONS * MAX_SECTIONS]; // on land and at the water
	unsigned int m_aauiNumPoints[2][NUM_LEVELS][MAX_SECTIONS * MAX_SECTIONS];
	float m_afDepthTolerances[NUM_LEVELS];
	float m_afGradientTolerances[NUM_LEVELS]; // not used
	float m_afRadii[NUM_LEVELS];
	bool m_abUseBuildings[NUM_LEVELS];
	bool m_abUseTrees[NUM_LEVELS]; // not used
};

JPOG_ASSERT_SIZE(ASteerManager, 0xAA00);
