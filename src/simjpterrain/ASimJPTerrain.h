#pragma once

#include "simjpterrain/APerlinNoise.h"
#include "simjpterrain/ATerrainFootprintObstructionData.h"
#include "toshi/terrain/TTerrainInterface.h"

namespace Toshi
{
class TCString;
class TKernelInterface;
} // namespace Toshi

class ASimJPHeightFieldGeneration;

namespace jpog
{
struct StrataValues;
}

// The game's terrain (SimJPTerrain.dll): what the ground looks like, and what stands on it. Things are placed in "UI
// cells" of 8 x 8 heights, four in each section, with 5 bits each in the section's flags. Positions are those of
// heights; regions end before `right` and `bottom`.
class ASimJPTerrain : public Toshi::TTerrainInterface
{
public:
	ASimJPTerrain();
	~ASimJPTerrain() override;

	Toshi::TClass& GetClass() const override;
	void Destroy() override;
	using TTerrainInterface::GetShadow;
	// How much sunlight falls on the ground.
	float GetShadow(unsigned int x, unsigned int z) const override;
	void ComputeStrataBuffer(Toshi::TStrataFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
	                         unsigned int lod, unsigned int) override;
	void ComputeShadowBuffer(Toshi::TShadowFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
	                         unsigned int lod, unsigned int) override;
	unsigned int ComputeGrassMask(Toshi::TTerrainSection* section) override;
	virtual void Create(unsigned int sectionsX, unsigned int sectionsZ, Toshi::TRenderInterface* renderer,
	                    const char* name);
	// Draws the textures of all sections.
	virtual void Precache();

	void SetKernel(Toshi::TKernelInterface* kernel);
	Toshi::TKernelInterface* GetKernel();
	APerlinNoise& GetNoiseTexture();
	void LoadTerrainTextures(); // empty in the original, like UnloadTerrainTextures and SaveUIDataAsPPM
	void UnloadTerrainTextures();
	void SaveUIDataAsPPM(const Toshi::TCString& path);
	bool Serialise(Toshi::TFile* file);
	// Always returns false.
	bool Deserialise(Toshi::TFile* file);

	// New islands (see ASimJPHeightField).
	void GenerateIslaNublar();
	void GenerateCustom(unsigned int seed, float beachHeight, float falloff, float roundness, float hillHeight,
	                    int mountains, int maxMountainSize, int mountainHeight, int rivers, int maxBranches,
	                    float minFreeLand, float maxFreeLand, float waterHeight);
	void Copy(ASimJPHeightFieldGeneration* heights);

	int GetFieldUIBlocksX();
	int GetFieldUIBlocksZ();
	bool IsPositionValid(unsigned int x, unsigned int z) const;
	// To the middle of the cell.
	void ConvertUISquareCoordsToPos(unsigned char cellX, unsigned char cellZ, int& x, int& z) const;
	void ConvertPosToUISquareCoords(int x, int z, unsigned char& cellX, unsigned char& cellZ) const;
	// Return true if the position was outside.
	bool ClampPositionToTerrain(int& x, int& z) const;
	bool ClampPositionToTerrain(Toshi::TVector2& position) const;
	bool ClampPositionToTerrain(Toshi::TVector3& position) const;
	// Set the position's height to the ground's, or to the top of the platforms of high buildings.
	void GetHeightWithOffset(Toshi::TVector3& position);
	void GetLODHeightWithOffset(Toshi::TVector3& position);
	// How far a ray goes until it hits the ground, or -1.
	float CalcTerrainIntersectDist(const Toshi::TVector3& start, const Toshi::TVector3& direction,
	                               float maxDistance) const;

	// Flags of the section at a position, and what is in the cell there.
	unsigned int GetFlags(unsigned int x, unsigned int z) const;
	void SetFlags(unsigned int x, unsigned int z, unsigned int flags);
	void AddFlags(unsigned int x, unsigned int z, unsigned int flags);
	unsigned int GetUIFlags(unsigned int x, unsigned int z) const;
	void SetUIFlags(unsigned int x, unsigned int z, unsigned int content);
	void RefreshGrassFlags(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);

	bool IsLand(unsigned int x, unsigned int z) const;
	bool IsCoast(unsigned int x, unsigned int z) const;
	bool IsGrass(unsigned int x, unsigned int z) const;
	bool IsWater(unsigned int x, unsigned int z) const;
	bool IsRoad(unsigned int x, unsigned int z) const;
	bool IsFence(unsigned int x, unsigned int z) const;
	bool IsTree(unsigned int x, unsigned int z) const;
	bool IsSafariPoint(unsigned int x, unsigned int z) const;
	bool IsBuilding(unsigned int x, unsigned int z) const;
	bool IsObstructedBuilding(unsigned int x, unsigned int z) const;
	// By anything but trees.
	bool IsObstructed(unsigned int x, unsigned int z) const;
	bool IsRoadInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const;
	bool IsRoadInRegionFast(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const;
	bool IsBuildingInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const;
	bool IsObstructedInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const;
	// `visibility` gets 0 behind buildings and less than 1 behind trees.
	bool IsLineObstructed(unsigned int startX, unsigned int startZ, unsigned int endX, unsigned int endZ,
	                      float* visibility, bool skipFirst, bool skipLast) const;
	bool IsSafeToPlaceStructure(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const;
	// If levelling the ground (see ASimJPHeightField) would change it under a building: anywhere, or in one cell.
	bool IsSafeToLevelSquareRegion(const Toshi::TVector2& center, unsigned int width, unsigned int depth, float height,
	                               float slope) const;
	bool IsSafeToLevelSquareRegionUI(unsigned int x, unsigned int z, const Toshi::TVector2& center, unsigned int width,
	                                 unsigned int depth, float height, float slope) const;
	bool IsSafeToLevelCircleRegionUI(unsigned int x, unsigned int z, const Toshi::TVector2& center, float radiusZ,
	                                 float radiusX, float height, float slope) const;
	// How interesting the terrain is, up to 1: slopes and trees.
	float GetTerrainScore() const;
	float GetTerrainScore(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const;

	void PlaceBuilding(unsigned int x, unsigned int z);
	void PlaceRoad(unsigned int x, unsigned int z);
	void PlaceSafariPoint(unsigned int x, unsigned int z);
	void PlaceBuildingRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
	                         ATerrainFootprintObstructionData& footprint);
	void PlaceBuildingRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
	                         bool replaceFences);
	void PlaceBuildingRegionFreeHigh(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
	                                 int shape); // 1: rectangle, 2: plus
	// Leaves fences as they are.
	void PlaceBuildingOverFence(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	void PlaceTreeRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, bool paleo);
	void ClearRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	void ClearRegionLeaveFence(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	void ClearTreesInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);

	// The cells in a section's flags: bottom is lower z.
	static unsigned int TSTDCALL GetTLUIFromFlags(unsigned int flags);
	static unsigned int TSTDCALL GetTRUIFromFlags(unsigned int flags);
	static unsigned int TSTDCALL GetBLUIFromFlags(unsigned int flags);
	static unsigned int TSTDCALL GetBRUIFromFlags(unsigned int flags);
	// About what is in a cell.
	static bool TSTDCALL IsBuildingFlag(unsigned int content);
	static bool TSTDCALL IsBuildingOrFenceFlag(unsigned int content);
	static bool TSTDCALL IsFreeBuildingFlag(unsigned int content);
	static bool TSTDCALL IsUIFlagABuilding(unsigned int content);
	static bool TSTDCALL IsUIFlagAObstructedBuilding(unsigned int content);
	static bool TSTDCALL IsUIFlagAPartiallyObstructedBuilding(unsigned int content);
	static bool TSTDCALL IsUIFlagATree(unsigned int content);
	static bool TSTDCALL IsUIFlagRoad(unsigned int content);
	static bool TSTDCALL IsUIFlagWater(unsigned int content);

	SIMJPTERRAIN_DATA static Toshi::TClass m_sClass;
	SIMJPTERRAIN_DATA static const Toshi::TVector3 s_vSunlight;
	// The bits of a cell in a section's flags.
	SIMJPTERRAIN_DATA static const unsigned int s_uiNumBitsPerUI;
	SIMJPTERRAIN_DATA static const unsigned int s_uiUIMask;
	SIMJPTERRAIN_DATA static const unsigned int s_uiTLUIShift;
	SIMJPTERRAIN_DATA static const unsigned int s_uiTRUIShift;
	SIMJPTERRAIN_DATA static const unsigned int s_uiBLUIShift;
	SIMJPTERRAIN_DATA static const unsigned int s_uiBRUIShift;
	// What is in a cell. 0 is nothing; things can be driven through "free" buildings.
	SIMJPTERRAIN_DATA static const unsigned int s_uiBuilding;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFreeBuilding;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFence;
	SIMJPTERRAIN_DATA static const unsigned int s_uiPaleoTree;
	SIMJPTERRAIN_DATA static const unsigned int s_uiModernTree;
	SIMJPTERRAIN_DATA static const unsigned int s_uiRoad;
	SIMJPTERRAIN_DATA static const unsigned int s_uiWater;
	SIMJPTERRAIN_DATA static const unsigned int s_uiSafariPoint;
	SIMJPTERRAIN_DATA static const unsigned int s_uiDirtyRoad;
	SIMJPTERRAIN_DATA static const unsigned int s_uiRoadWithBench;
	SIMJPTERRAIN_DATA static const unsigned int s_uiDirtyRoadWithBench;
	SIMJPTERRAIN_DATA static const unsigned int s_uiRoadWithBin;
	SIMJPTERRAIN_DATA static const unsigned int s_uiDirtyRoadWithBin;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFreeBuildingHighRectBL;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFreeBuildingHighRectBR;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFreeBuildingHighRectTL;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFreeBuildingHighRectTR;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFreeBuildingHighPlusBL;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFreeBuildingHighPlusBR;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFreeBuildingHighPlusTL;
	SIMJPTERRAIN_DATA static const unsigned int s_uiFreeBuildingHighPlusTR;
	SIMJPTERRAIN_DATA static const unsigned int s_uiPartialObstructedBuilding;
	SIMJPTERRAIN_DATA static const unsigned int s_uiRoad4Mask;      // the bits of roads in all four cells
	SIMJPTERRAIN_DATA static const unsigned int s_uiSerialise4Mask; // the bits kept when a game is loaded
	// Other flags of a section.
	SIMJPTERRAIN_DATA static const unsigned int TerrainSectionGrass;
	SIMJPTERRAIN_DATA static const unsigned int TerrainSectionIsActive;
	SIMJPTERRAIN_DATA static const unsigned int s_uiTerrainUIBlockSize;
	SIMJPTERRAIN_DATA static const unsigned int s_uiTerrainUIShift;

private:
	friend struct jpog::StrataValues; // the tool AGfxTuneStrata

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void ComputeAuxBuffer(unsigned int sectionX, unsigned int sectionZ) override;

	bool IsOnLand(float height);
	bool IsUnderWater(float height);
	bool IsCloseToWater(float height);
	bool IsBetweenDeepWaterAndHills(float height);
	bool IsHillsHeight(float height, float hills, float mountains);
	bool IsEdgeOfHills(float height, float hills, float range);
	bool IsMountainHeight(float height, float mountains);
	bool IsEdgeOfMountain(float height, float mountains, float range);
	bool IsSteep(float slope, float limit);

	void PlaceRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, unsigned int content,
	                 bool redraw);
	bool IsInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
	                unsigned int content) const;
	bool IsInRegionFast(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, unsigned int mask,
	                    unsigned int content) const;
	void InitializeGrass();
	void InitializeUIFlags();
	// The ground at a position, as in ComputeStrataBuffer.
	float ComputeStrataPoint(unsigned int x, unsigned int z);
	void ApplyOffsetToPos(Toshi::TVector3& position);

	APerlinNoise m_oNoise; // not used
	APerlinNoise m_oNoiseTexture;

protected:
	// The ground between 0 and 1: sea floor, sand, grass, rock. Heights in metres.
	float m_fDeepWaterEnd = -3.0f;
	float m_fEndWaterBlend = 1.0f;
	float m_fUnused670 = 6.0f;
	float m_fHillStartingHeight = 0.3f;
	float m_fUnused678 = 0.3f;
	float m_fMountainStartingHeight = 5.0f;
	float m_fPureMountainHeight = 21.18f; // from grass to rock
	float m_fUnused684 = 0.0f;
	float m_fDeepWaterScale = 0.00019607844f;
	float m_fDeepWaterTranslate = 0.0f;
	float m_fBeach = 0.1f;
	float m_fUnused694 = 0.25f;
	float m_fHillScale = 0.0018039217f;
	float m_fHillTranslate = 0.12f;
	float m_fUnused6A0 = 0.15f;
	float m_fUnused6A4 = 0.32f;
	float m_fMountainScale = 0.0015686275f;
	float m_fMountainTranslate = 0.7f;
	float m_fUnused6B0 = 0.8f;
	float m_fUnused6B4 = 3.6f;
	float m_fUnused6B8 = 0.2f;
	unsigned int m_uiSeed = 1234;
	int m_iUnused6C0 = 0;
	float m_fDetailBegin = 0.1f; // the detail texture fades out below this height
	int m_iUnused6C8 = 0;
	Toshi::TKernelInterface* m_pKernel = nullptr;
};

JPOG_ASSERT_SIZE(ASimJPTerrain, 0x6D0);
