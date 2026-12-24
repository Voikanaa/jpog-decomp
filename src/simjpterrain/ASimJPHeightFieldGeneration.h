#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/math/TRandom.h"

namespace Toshi
{
class TCString;
class TKernelInterface;
class TVector2;
} // namespace Toshi

class ASimJPRiverGeneration;
class ASimJPTendrilsGeneration;

// The names of the values are ours.
enum ASimJPHeightFieldGenerationPosEnum
{
	POSITION_CENTER,
	POSITION_TOP_LEFT,
	POSITION_TOP_RIGHT,
	POSITION_BOTTOM_LEFT,
	POSITION_BOTTOM_RIGHT,
	POSITION_OFFSET,
};

enum ASimJPHeightFieldGenerationOperEnum
{
	OPERATION_AVERAGE,
	OPERATION_COPY,
	OPERATION_BLEND,
	OPERATION_HIGHEST,
	OPERATION_LOWEST,
	OPERATION_AVERAGE_IF_HIGHER,
	OPERATION_ADD_IF_HIGHER,
	OPERATION_ADD,
	OPERATION_MULTIPLY,
};

enum ASimJPHeightFieldGenerationThickenType
{
	THICKEN_MORE_IN_CENTER,
	THICKEN_MORE_AT_EDGES,
	THICKEN_EVENLY,
};

// A field of heights and the generator that makes a random island from it (SimJPTerrain.dll): the
// shape with 1 for land, rivers with lower values, then hills, mountains and the sea floor.
// "World" sizes are those the positions of rivers and mountains are in: the preview has fewer
// heights than the real island, but gets the same rivers and mountains.
class ASimJPHeightFieldGeneration
{
public:
	enum GENERATION_ISLAND_SHAPE
	{
		ISLAND_SHAPE_ROUND,
		ISLAND_SHAPE_SQUARE,
	};

	ASimJPHeightFieldGeneration();
	ASimJPHeightFieldGeneration(int width, int height);
	ASimJPHeightFieldGeneration(const ASimJPHeightFieldGeneration& other);
	virtual ~ASimJPHeightFieldGeneration();
	ASimJPHeightFieldGeneration& operator=(const ASimJPHeightFieldGeneration& other);

	void SetKernel(Toshi::TKernelInterface* kernel);
	Toshi::TKernelInterface* GetKernel();

	int GetWidth();
	int GetHeight();
	float GetData(int x, int y);
	void SetData(int x, int y, float value);
	float GetScratchData(int x, int y);
	void SetScratchData(int x, int y, float value);
	// A second field of the same size, for functions that need the old values or keep some of their own.
	void EnableScratchPad();
	void SwapBuffers();

	// Files (HeightFieldFiles.cpp). Pictures have three bytes per height.
	void SaveAsPPM(const Toshi::TCString& path, bool normalize, bool colors);
	// Marks a cell and its section.
	void SaveAsErrorPPM(const Toshi::TCString& path, unsigned int sectionX, unsigned int sectionY, unsigned int cellX,
	                    unsigned int cellY, bool normalize);
	bool LoadPPM(const Toshi::TCString& path, bool resize);
	void SaveAsFullQuality(const Toshi::TCString& path);
	bool LoadFullQuality(const Toshi::TCString& path);

	// Filters (HeightFieldFilters.cpp).
	ASimJPHeightFieldGeneration* Copy();
	ASimJPHeightFieldGeneration* CopyRegion(int left, int top, int right, int bottom);
	void Add(ASimJPHeightFieldGeneration* other, ASimJPHeightFieldGenerationPosEnum position,
	         ASimJPHeightFieldGenerationOperEnum operation, float strength, int offsetX, int offsetY,
	         bool onlyAboveZero);
	// Makes a slope around everything that is at least `threshold`.
	void Thicken(float threshold, int radius, ASimJPHeightFieldGenerationThickenType type, int minRadius);
	void HeightBasedSmooth(int size, float amount);
	void SquareSmooth(int left, int top, int right, int bottom, int size);
	void Average(int size);
	void AverageWithoutEdgeCase(int size);
	void AverageSubPixel(float size);
	void AverageCircleRegion(int centerX, int centerY, int radiusX, int radiusY, int size);
	float AveragePoint(int x, int y, int size);
	float GetMagnitude();
	void SetAllZero();
	void SetEdgesZero(int border, int smoothness);
	void TranslateHeight(float offset);
	void Scale(float scale);
	void ScaleAndTranslate(float scale, float offset);
	void Normalize();
	void Invert();
	void ChopNegative();
	void ChopAboveOne();
	void LowerDepthResolution(int levels);
	void EmphasizeCenter(float scale);
	void FlipXY();
	// `source` has 21 values per row and a border of one value.
	void SobelDualEdgeMask(float* source);

	// The generator (IslandGeneration.cpp, MountainGeneration.cpp).
	void CreateEntireIsland(unsigned int seed, float beachHeight, float falloff, float roundness, float hillHeight,
	                        int mountains, int maxMountainSize, int mountainHeight, int rivers, int maxBranches,
	                        float minFreeLand, float maxFreeLand, float waterHeight);
	void CreatePreviewIsland(unsigned int worldWidth, unsigned int worldHeight, unsigned int seed, float beachHeight,
	                         float falloff, float roundness, float hillHeight, int mountains, int maxMountainSize,
	                         int mountainHeight, int rivers, int maxBranches, float minFreeLand, float maxFreeLand,
	                         float waterHeight);
	void CreateIslaNublar();
	void CreateIslandShape(unsigned int worldWidth, unsigned int worldHeight, float roundness,
	                       GENERATION_ISLAND_SHAPE shape);
	void CreateRivers(unsigned int worldWidth, unsigned int worldHeight, Toshi::TVector2* starts, Toshi::TVector2* ends,
	                  int count, int maxBranches);
	bool GetNewRiverPositions(unsigned int worldWidth, unsigned int worldHeight, Toshi::TVector2& start,
	                          Toshi::TVector2& end, bool started);
	void AddHills(unsigned int worldWidth, unsigned int worldHeight, float hillHeight, float beachHeight, float falloff,
	              Toshi::TVector2* riverStarts, Toshi::TVector2* riverEnds, unsigned int rivers);
	void AddDeepOcean(unsigned int worldWidth, unsigned int worldHeight, float seaLevel);
	void CreateCircle(unsigned int width, unsigned int height, bool filled);
	void ConvertToHeightField(ASimJPRiverGeneration* river, bool thick, float scaleX, float scaleY);
	float CalcPercentageLand(float minHeight);
	bool IsBuildableArea(unsigned int x, unsigned int y);

	void CalcMountainInfo(unsigned int worldWidth, unsigned int worldHeight, Toshi::TVector2* positions, float*& sizes,
	                      int count, int maxSize, float minFreeLand, float maxFreeLand);
	bool DoesMountainFit(unsigned int worldWidth, unsigned int worldHeight, const Toshi::TVector2* positions,
	                     float* sizes, int count, int index, float moveX, float moveY);
	void GetInlandMountainPos(float& x, float unused, int size);
	void CreateMountain(int peaks, int x, int y, int size, float steepness, float roughness, bool tendrils,
	                    bool keepWater);
	void ConvertToHeightField(ASimJPTendrilsGeneration* tendrils, int width, int height, int centerX, int centerY,
	                          bool thick, float strength, float radius);
	// Fills the square whose corners are set with random heights in between.
	bool FastDiamondSquare(unsigned short bottom, unsigned short top, unsigned short left, unsigned short right,
	                       unsigned short depth);

	// Debug checks, empty in the shipped build.
	bool CheckHeight(float, float, unsigned int, unsigned int, unsigned int, unsigned int);
	void CheckSection(unsigned int, unsigned int);
	void CheckAllSections();

	static SIMJPTERRAIN_DATA Toshi::TRandom m_oRand;

private:
	friend class ASimJPHeightField;

	float** m_ppfHeights; // [x][y]
	short m_sWidth;
	short m_sHeight;
	int m_iHeights;
	unsigned int m_uiSeed;
	float** m_ppfScratch;
	float m_fRoughness;  // of the mountain that is made
	bool m_bKeepWater;   // of the mountain that is made
	float m_fWaterLimit; // lower heights are water
	Toshi::TKernelInterface* m_pKernel;
};

JPOG_ASSERT_SIZE(ASimJPHeightFieldGeneration, 0x28);
