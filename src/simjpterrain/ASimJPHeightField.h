#pragma once

#include "simjpterrain/APerlinNoise.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/terrain/THeightField.h"

namespace Toshi
{
class TKernelInterface;
}

class ASimJPHeightFieldGeneration;
class ASimJPTerrain;

namespace jpog::test
{
struct TerrainAccess;
} // namespace jpog::test

// The heights of the game's terrain and the tools that change them (SimJPTerrain.dll). Rectangles are given by the
// heights at their corners.
class ASimJPHeightField : public Toshi::THeightField
{
public:
	// The names of the values are ours.
	enum TERRAIN_TYPE
	{
		TERRAIN_TYPE_MOUNTAINS,
		TERRAIN_TYPE_HILLS,
		TERRAIN_TYPE_LAKE,
		TERRAIN_TYPE_SHALLOW_WATER,
	};

	ASimJPHeightField();
	~ASimJPHeightField() override;

	Toshi::TClass& GetClass() const override;

	void SetKernel(Toshi::TKernelInterface* kernel);
	Toshi::TKernelInterface* GetKernel();

	// Whole islands (from ASimJPHeightFieldGeneration, or the file of Isla Nublar).
	void GenerateIslaNublar();
	void GenerateCustomHeightField(unsigned int seed, float beachHeight, float falloff, float roundness,
	                               float hillHeight, int mountains, int maxMountainSize, int mountainHeight, int rivers,
	                               int maxBranches, float minFreeLand, float maxFreeLand, float waterHeight);
	void Copy(ASimJPHeightFieldGeneration* heights);

	// Level the ground, with a slope of `slope` cells per metre around it. `noise` makes it uneven.
	void LevelCircleRegion(const Toshi::TVector2& center, float radiusZ, float radiusX, float height, float slope,
	                       float noise);
	void LevelSquareRegion(const Toshi::TVector2& center, unsigned int width, unsigned int depth, float height,
	                       float slope, float noise);
	// A mountain, or a hole if `height` is negative.
	void CreateMountain(const Toshi::TVector2& position, float height, float slope);
	void CreateTerrain(TERRAIN_TYPE type, unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
	                   float height, float slope);
	// Finds where the slopes at the edges of new terrain of this height end.
	void CalcBlendArea(TERRAIN_TYPE type, unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
	                   float& height, float slope);
	// The heights the ground can be levelled to without changing anything outside.
	void GetMaxAndMinLevelHeight(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
	                             float& max, float& min);
	// To the average height.
	void FlattenRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	// `border` of the `width` cells at each side are blended.
	void FlattenPath(const Toshi::TVector2& from, const Toshi::TVector2& to, unsigned int width, unsigned int border);

	// The sections changed last.
	int GetDeformMinX();
	int GetDeformMinZ();
	int GetDeformMaxX();
	int GetDeformMaxZ();
	// The results of CalcBlendArea: where the slopes from the left and right end in row `z`, and those from the top
	// and bottom in column `x`.
	unsigned short GetBlendXStart(unsigned int z);
	unsigned short GetBlendXEnd(unsigned int z);
	unsigned short GetBlendZStart(unsigned int x);
	unsigned short GetBlendZEnd(unsigned int x);

	SIMJPTERRAIN_DATA static Toshi::TClass m_sClass;
	SIMJPTERRAIN_DATA static unsigned int sm_uiDefaultSeed;
	SIMJPTERRAIN_DATA static float sm_fDefaultBeachHeight;
	SIMJPTERRAIN_DATA static float sm_fDefaultFalloff;
	SIMJPTERRAIN_DATA static float sm_fDefaultIslandShapePower;
	SIMJPTERRAIN_DATA static float sm_fDefaultHillHeight;
	SIMJPTERRAIN_DATA static int sm_iDefaultNoOfMountains;
	SIMJPTERRAIN_DATA static int sm_iDefaultMaxMountainRadius;
	SIMJPTERRAIN_DATA static int sm_iDefaultMaxMountainHeight;
	SIMJPTERRAIN_DATA static int sm_iDefaultNoOfRivers;
	SIMJPTERRAIN_DATA static int sm_iDefaultNoOfRiverJoins;
	SIMJPTERRAIN_DATA static float sm_fDefaultMinPercentBuildableLand;
	SIMJPTERRAIN_DATA static float sm_fDefaultMaxPercentBuildableLand;
	SIMJPTERRAIN_DATA static float sm_fDefaultWaterHeight;
	SIMJPTERRAIN_DATA static float sm_fDeformNoiseMag;
	SIMJPTERRAIN_DATA static const float sm_fMaxHeight;
	SIMJPTERRAIN_DATA static const float sm_fMinHeight;
	SIMJPTERRAIN_DATA static const float sm_fDefaultDeformRatio;

private:
	friend class ASimJPTerrain;
	friend struct jpog::test::TerrainAccess;

	// Our names.
	enum eTerrainDirEnum
	{
		DIRECTION_POSITIVE_Z,
		DIRECTION_NEGATIVE_X_POSITIVE_Z,
		DIRECTION_NEGATIVE_X,
		DIRECTION_NEGATIVE_X_NEGATIVE_Z,
		DIRECTION_NEGATIVE_Z,
		DIRECTION_POSITIVE_X_NEGATIVE_Z,
		DIRECTION_POSITIVE_X,
		DIRECTION_POSITIVE_X_POSITIVE_Z,
		NUM_DIRECTIONS,
	};

	static constexpr int LOCKED_SECTIONS = 4;  // along each side
	static constexpr int MAX_BLEND_SIZE = 150; // heights along each side

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void CopyHeightField(ASimJPHeightFieldGeneration& heights);
	void GetMaxAndMinHeight(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, float& max,
	                        float& min);
	void FlattenPathPoint(Toshi::TVector2 position, eTerrainDirEnum direction, unsigned int width, unsigned int border);
	void GetDirection(const Toshi::TVector2& from, const Toshi::TVector2& to, Toshi::TVector2& direction,
	                  float& distance, eTerrainDirEnum& nearest);

	// Changes of many heights keep up to 4 x 4 sections locked.
	void LockMultipleBuffers();
	void UnLockMultipleBuffers();
	void MultipleBuffersSetData(unsigned int x, unsigned int z, float height);
	float MultipleBuffersGetData(unsigned int x, unsigned int z);
	// Has a changed section drawn again, and those next to the `edges` that changed.
	void InvalidateSections(Toshi::TVector2& section, unsigned char edges);

	static const Toshi::TVector2 m_avDir[NUM_DIRECTIONS];

	ASimJPTerrain* m_pTerrain;
	int m_iFirstSectionX; // the section in the slot [2][2]
	int m_iFirstSectionZ;
	int m_iCurrentSectionX;
	int m_iCurrentSectionZ;
	Toshi::THeightFieldBuffer* m_apBuffers[LOCKED_SECTIONS][LOCKED_SECTIONS]; // [x][z]
	Toshi::TVector2 m_aoSections[LOCKED_SECTIONS][LOCKED_SECTIONS];           // -1 without a buffer
	unsigned char m_aucEdges[LOCKED_SECTIONS][LOCKED_SECTIONS];
	int m_iNumUnlocked;
	Toshi::THeightFieldBuffer* m_pCurrentBuffer;
	unsigned char* m_pCurrentEdges;
	APerlinNoise m_oNoise; // not used
	int m_iDeformMinX;
	int m_iDeformMinZ;
	int m_iDeformMaxX;
	int m_iDeformMaxZ;
	Toshi::TKernelInterface* m_pKernel;
	unsigned int m_uiBlendLeft;
	unsigned int m_uiBlendTop;
	unsigned int m_uiBlendRight;
	unsigned int m_uiBlendBottom;
	unsigned short m_ausBlendXStart[MAX_BLEND_SIZE];
	unsigned short m_ausBlendZStart[MAX_BLEND_SIZE];
	unsigned short m_ausBlendXEnd[MAX_BLEND_SIZE];
	unsigned short m_ausBlendZEnd[MAX_BLEND_SIZE];
};

JPOG_ASSERT_SIZE(ASimJPHeightField, 0x6B4);
