// What stands on the terrain. This part doesn't draw anything, so it works on all platforms.

#include "simjpterrain/ASimJPTerrain.h"
#include "simjpterrain/HeightGrid.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using jpog::simjpterrain::Truncate;
using Toshi::THeightField;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr unsigned int SECTION_SIZE = Toshi::THeightFieldBuffer::SIZE;

// The bits of the cell at a position in its section's flags.
unsigned int GetCellShift(unsigned int x, unsigned int z)
{
	const bool left = x % SECTION_SIZE < ASimJPTerrain::s_uiTerrainUIBlockSize;
	const bool bottom = z % SECTION_SIZE < ASimJPTerrain::s_uiTerrainUIBlockSize;
	if (bottom)
		return left ? ASimJPTerrain::s_uiBLUIShift : ASimJPTerrain::s_uiBRUIShift;
	return left ? ASimJPTerrain::s_uiTLUIShift : ASimJPTerrain::s_uiTRUIShift;
}

unsigned int GetCell(unsigned int flags, unsigned int shift)
{
	return flags >> shift & ASimJPTerrain::s_uiUIMask;
}

unsigned int SetCell(unsigned int flags, unsigned int shift, unsigned int content)
{
	return (flags & ~(ASimJPTerrain::s_uiUIMask << shift)) | content << shift;
}

// Calls `action(x, z)` for the middle of each cell, row by row.
template <class Action>
void ForEachCellMiddle(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                       const Action& action)
{
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	for (unsigned int z = top / size * size + size / 2; z < bottom; z += size)
	{
		for (unsigned int x = left / size * size + size / 2; x < right; x += size)
			action(x, z);
	}
}

// True if `test(content)` is for any cell of a region, whose sides may be swapped.
template <class Test>
bool AnyInRegion(const ASimJPTerrain& terrain, unsigned int left, unsigned int top, unsigned int right,
                 unsigned int bottom, const Test& test)
{
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	for (unsigned int z = std::min(top, bottom); z < std::max(top, bottom); z += size)
	{
		for (unsigned int x = std::min(left, right); x < std::max(left, right); x += size)
		{
			if (test(GetCell(terrain.GetSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE), GetCellShift(x, z))))
				return true;
		}
	}
	return false;
}

bool ClampCoordinate(float& value, unsigned int size)
{
	if (!(value >= 0.0f))
	{
		value = 0.0f;
		return true;
	}
	if (value > static_cast<float>(size))
	{
		value = static_cast<float>(size);
		return true;
	}
	return false;
}

bool ClampCoordinate(int& value, unsigned int size)
{
	const int clamped = std::clamp(value, 0, static_cast<int>(size));
	const bool changed = clamped != value;
	value = clamped;
	return changed;
}

} // namespace

bool ASimJPTerrain::ClampPositionToTerrain(int& x, int& z) const
{
	const bool changedX = ClampCoordinate(x, GetHeightField()->GetFieldSizeX());
	return ClampCoordinate(z, GetHeightField()->GetFieldSizeZ()) || changedX;
}

bool ASimJPTerrain::ClampPositionToTerrain(TVector2& position) const
{
	const bool changedX = ClampCoordinate(position.x, GetHeightField()->GetFieldSizeX());
	return ClampCoordinate(position.y, GetHeightField()->GetFieldSizeZ()) || changedX;
}

bool ASimJPTerrain::ClampPositionToTerrain(TVector3& position) const
{
	const bool changedX = ClampCoordinate(position.x, GetHeightField()->GetFieldSizeX());
	return ClampCoordinate(position.z, GetHeightField()->GetFieldSizeZ()) || changedX;
}

APerlinNoise& ASimJPTerrain::GetNoiseTexture()
{
	return m_oNoiseTexture;
}

const unsigned int ASimJPTerrain::s_uiNumBitsPerUI = 5;
const unsigned int ASimJPTerrain::s_uiUIMask = 0x1F;
const unsigned int ASimJPTerrain::s_uiTLUIShift = 10;
const unsigned int ASimJPTerrain::s_uiTRUIShift = 15;
const unsigned int ASimJPTerrain::s_uiBLUIShift = 20;
const unsigned int ASimJPTerrain::s_uiBRUIShift = 25;
const unsigned int ASimJPTerrain::s_uiBuilding = 1;
const unsigned int ASimJPTerrain::s_uiFreeBuilding = 2;
const unsigned int ASimJPTerrain::s_uiFence = 3;
const unsigned int ASimJPTerrain::s_uiPaleoTree = 4;
const unsigned int ASimJPTerrain::s_uiModernTree = 5;
const unsigned int ASimJPTerrain::s_uiRoad = 6;
const unsigned int ASimJPTerrain::s_uiWater = 7;
const unsigned int ASimJPTerrain::s_uiSafariPoint = 8;
const unsigned int ASimJPTerrain::s_uiDirtyRoad = 9;
const unsigned int ASimJPTerrain::s_uiRoadWithBench = 10;
const unsigned int ASimJPTerrain::s_uiDirtyRoadWithBench = 11;
const unsigned int ASimJPTerrain::s_uiRoadWithBin = 12;
const unsigned int ASimJPTerrain::s_uiDirtyRoadWithBin = 13;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighRectBL = 14;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighRectBR = 15;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighRectTL = 16;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighRectTR = 17;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighPlusBL = 18;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighPlusBR = 19;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighPlusTL = 20;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighPlusTR = 21;
const unsigned int ASimJPTerrain::s_uiPartialObstructedBuilding = 22;
const unsigned int ASimJPTerrain::s_uiRoad4Mask = 0x0C631800;
const unsigned int ASimJPTerrain::s_uiSerialise4Mask = 0xF9CE73FF;
const unsigned int ASimJPTerrain::TerrainSectionGrass = 0x40000000;
const unsigned int ASimJPTerrain::TerrainSectionIsActive = 0x80000000;
const unsigned int ASimJPTerrain::s_uiTerrainUIBlockSize = 8;
const unsigned int ASimJPTerrain::s_uiTerrainUIShift = 3;

int ASimJPTerrain::GetFieldUIBlocksX()
{
	return static_cast<int>(GetHeightField()->GetFieldSizeX() >> s_uiTerrainUIShift);
}

int ASimJPTerrain::GetFieldUIBlocksZ()
{
	return static_cast<int>(GetHeightField()->GetFieldSizeZ() >> s_uiTerrainUIShift);
}

bool ASimJPTerrain::IsPositionValid(unsigned int x, unsigned int z) const
{
	return x / SECTION_SIZE < GetHeightField()->GetFieldSectionsX() &&
	       z / SECTION_SIZE < GetHeightField()->GetFieldSectionsZ();
}

void ASimJPTerrain::ConvertUISquareCoordsToPos(unsigned char cellX, unsigned char cellZ, int& x, int& z) const
{
	x = static_cast<int>(s_uiTerrainUIBlockSize / 2 + cellX * 8);
	z = static_cast<int>(s_uiTerrainUIBlockSize / 2 + cellZ * 8);
}

void ASimJPTerrain::ConvertPosToUISquareCoords(int x, int z, unsigned char& cellX, unsigned char& cellZ) const
{
	cellX = static_cast<unsigned char>(static_cast<unsigned int>(x) / 8);
	cellZ = static_cast<unsigned char>(static_cast<unsigned int>(z) / 8);
}

unsigned int ASimJPTerrain::GetFlags(unsigned int x, unsigned int z) const
{
	return GetSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE);
}

void ASimJPTerrain::SetFlags(unsigned int x, unsigned int z, unsigned int flags)
{
	SetSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE, flags);
	GetSection(x / SECTION_SIZE, z / SECTION_SIZE)->SetDirty(true);
}

void ASimJPTerrain::AddFlags(unsigned int x, unsigned int z, unsigned int flags)
{
	AddSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE, flags);
}

unsigned int ASimJPTerrain::GetUIFlags(unsigned int x, unsigned int z) const
{
	if (x >= GetHeightField()->GetFieldSizeX() || z >= GetHeightField()->GetFieldSizeZ())
		return 0;
	return GetCell(GetFlags(x, z), GetCellShift(x, z));
}

void ASimJPTerrain::SetUIFlags(unsigned int x, unsigned int z, unsigned int content)
{
	if (!IsPositionValid(x, z))
		return; // the original writes over other memory
	SetFlags(x, z, SetCell(GetFlags(x, z), GetCellShift(x, z), content));
}

float ASimJPTerrain::GetTerrainScore() const
{
	return GetTerrainScore(0, 0, GetHeightField()->GetFieldSizeX(), GetHeightField()->GetFieldSizeZ());
}

float ASimJPTerrain::GetTerrainScore(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const
{
	const THeightField& heights = *GetHeightField();
	float differences = 0.0f;
	for (unsigned int z = top; z < bottom; ++z)
	{
		for (unsigned int x = left; x < right; ++x)
		{
			const float height = heights.GetHeight(x, z);
			differences = std::fabs(height - heights.GetHeight(x + 1, z)) + differences;
			differences = std::fabs(height - heights.GetHeight(x, z + 1)) + differences;
		}
	}
	const float averageDifference = differences / static_cast<float>((bottom - top) * (right - left));

	float trees = 0.0f;
	const unsigned int firstX = left / SECTION_SIZE;
	const unsigned int firstZ = top / SECTION_SIZE;
	const unsigned int endX = right / SECTION_SIZE;
	const unsigned int endZ = bottom / SECTION_SIZE;
	for (unsigned int z = firstZ; z < endZ; ++z)
	{
		for (unsigned int x = firstX; x < endX; ++x)
		{
			const unsigned int flags = GetSectionFlags(x, z);
			for (const unsigned int shift : {s_uiTLUIShift, s_uiTRUIShift, s_uiBLUIShift, s_uiBRUIShift})
			{
				if (IsUIFlagATree(GetCell(flags, shift)))
					trees = trees + 0.25f;
			}
		}
	}
	const float treeShare = (1.0f / static_cast<float>((endZ - firstZ) * (endX - firstX))) * trees;
	const float score = ((averageDifference + averageDifference) + (treeShare + treeShare)) * 0.5f;
	return score < 1.0f ? score : 1.0f;
}

bool ASimJPTerrain::IsLand(unsigned int x, unsigned int z) const
{
	return GetHeightField()->GetHeight(x, z) > 0.0f;
}

bool ASimJPTerrain::IsCoast(unsigned int x, unsigned int z) const
{
	// The width is used for z too, as in the original; the game's fields are square.
	const unsigned int last = GetHeightField()->GetFieldSizeX() - 1;
	return IsLand(x, z) && ((z > 0 && !IsLand(x, z - 1)) || (x < last && !IsLand(x + 1, z)) ||
	                        (z < last && !IsLand(x, z + 1)) || (x > 0 && !IsLand(x - 1, z)));
}

bool ASimJPTerrain::IsGrass(unsigned int x, unsigned int z) const
{
	if (x >= GetHeightField()->GetFieldSizeX() || z >= GetHeightField()->GetFieldSizeZ())
		return false;
	const unsigned int flags = GetFlags(x, z);
	const unsigned int content = GetCell(flags, GetCellShift(x, z));
	return (flags & TerrainSectionGrass) != 0 && !IsBuildingOrFenceFlag(content) && content != s_uiRoad &&
	       content != s_uiWater;
}

bool ASimJPTerrain::IsWater(unsigned int x, unsigned int z) const
{
	return GetUIFlags(x, z) == s_uiWater;
}

bool ASimJPTerrain::IsRoad(unsigned int x, unsigned int z) const
{
	return GetUIFlags(x, z) == s_uiRoad;
}

bool ASimJPTerrain::IsFence(unsigned int x, unsigned int z) const
{
	return GetUIFlags(x, z) == s_uiFence;
}

bool ASimJPTerrain::IsTree(unsigned int x, unsigned int z) const
{
	return IsUIFlagATree(GetUIFlags(x, z));
}

bool ASimJPTerrain::IsSafariPoint(unsigned int x, unsigned int z) const
{
	return GetUIFlags(x, z) == s_uiSafariPoint;
}

bool ASimJPTerrain::IsBuilding(unsigned int x, unsigned int z) const
{
	return IsUIFlagABuilding(GetUIFlags(x, z));
}

bool ASimJPTerrain::IsObstructedBuilding(unsigned int x, unsigned int z) const
{
	return IsUIFlagAObstructedBuilding(GetUIFlags(x, z));
}

bool ASimJPTerrain::IsObstructed(unsigned int x, unsigned int z) const
{
	const unsigned int content = GetUIFlags(x, z);
	return content != 0 && !IsUIFlagATree(content);
}

bool ASimJPTerrain::IsRoadInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const
{
	return IsInRegion(left, top, right, bottom, s_uiRoad);
}

bool ASimJPTerrain::IsRoadInRegionFast(unsigned int left, unsigned int top, unsigned int right,
                                       unsigned int bottom) const
{
	return IsInRegionFast(left, top, right, bottom, s_uiRoad4Mask, s_uiRoad);
}

bool ASimJPTerrain::IsBuildingInRegion(unsigned int left, unsigned int top, unsigned int right,
                                       unsigned int bottom) const
{
	return AnyInRegion(*this, left, top, right, bottom, &IsBuildingOrFenceFlag);
}

bool ASimJPTerrain::IsObstructedInRegion(unsigned int left, unsigned int top, unsigned int right,
                                         unsigned int bottom) const
{
	return AnyInRegion(*this, left, top, right, bottom, &IsUIFlagAObstructedBuilding);
}

bool ASimJPTerrain::IsInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                               unsigned int content) const
{
	return AnyInRegion(*this, left, top, right, bottom, [content](unsigned int cell) { return cell == content; });
}

bool ASimJPTerrain::IsInRegionFast(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                   unsigned int mask, unsigned int content) const
{
	if (right - left < 32 || bottom - top < 32)
		return IsInRegion(left, top, right, bottom, content);
	// Whole sections, with some errors of the original: anything with one of the bits counts, and which cells are in
	// the region is found from the wrong bit of `left` and `top` alone.
	const bool evenX = (left >> 7 & 1) == 0;
	const bool evenZ = (top >> 7 & 1) == 0;
	const unsigned int firstX = left / SECTION_SIZE;
	const unsigned int firstZ = top / SECTION_SIZE;
	const unsigned int lastX = right / SECTION_SIZE;
	const unsigned int lastZ = bottom / SECTION_SIZE;
	for (unsigned int x = firstX; x <= lastX; ++x)
	{
		const bool withLeft = evenX || x != firstX;
		const bool withRight = !evenX || x != lastX;
		for (unsigned int z = firstZ; z <= lastZ; ++z)
		{
			const unsigned int flags = GetSectionFlags(x, z);
			if ((flags & mask) == 0)
				continue;
			const bool withBottom = evenZ || z != firstZ;
			const bool withTop = !evenZ || z != lastZ;
			if (x != firstX && x != lastX && z != firstZ && z != lastZ)
				return true;
			const auto hasContent = [&](unsigned int shift) { return (GetCell(flags, shift) & content) != 0; };
			if ((withTop && ((withLeft && hasContent(s_uiTLUIShift)) || (withRight && hasContent(s_uiTRUIShift)))) ||
			    (withBottom && ((withLeft && hasContent(s_uiBLUIShift)) || (withRight && hasContent(s_uiBRUIShift)))))
				return true;
		}
	}
	return false;
}

bool ASimJPTerrain::IsLineObstructed(unsigned int startX, unsigned int startZ, unsigned int endX, unsigned int endZ,
                                     float* visibility, bool skipFirst, bool skipLast) const
{
	const int cellSize = static_cast<int>(s_uiTerrainUIBlockSize);
	const int distanceX = std::abs(static_cast<int>(endX - startX));
	const int distanceZ = std::abs(static_cast<int>(endZ - startZ));
	const int stepX = startX < endX ? cellSize : -cellSize;
	const int stepZ = startZ < endZ ? cellSize : -cellSize;
	const bool alongZ = distanceX < distanceZ;
	const int length = std::max(distanceX, distanceZ);
	const int width = std::min(distanceX, distanceZ);
	const int steps = length / cellSize;
	const int last = skipLast ? steps : steps + 1;

	// Cell by cell in the longer direction, and in the other one when it is time (Bresenham's algorithm).
	unsigned int x = startX;
	unsigned int z = startZ;
	int error = length / 2;
	const auto advance = [&]()
	{
		error += width;
		if (error >= length)
		{
			error -= length;
			x += static_cast<unsigned int>(alongZ ? stepX : 0);
			z += static_cast<unsigned int>(alongZ ? 0 : stepZ);
		}
		x += static_cast<unsigned int>(alongZ ? 0 : stepX);
		z += static_cast<unsigned int>(alongZ ? stepZ : 0);
	};
	int buildings = 0;
	int water = 0;
	int trees = 0;
	if (skipFirst)
		advance();
	for (int i = skipFirst ? 1 : 0; i <= last; ++i)
	{
		const unsigned int content = GetUIFlags(x, z);
		if (IsUIFlagAObstructedBuilding(content))
			++buildings;
		else if (IsUIFlagWater(content))
			++water;
		else if (IsUIFlagATree(content))
			++trees;
		advance();
	}

	if (visibility != nullptr)
	{
		*visibility = buildings > 0 ? 0.0f : 1.0f;
		if (trees > 1)
		{
			const float behindTrees = (static_cast<float>(trees) / static_cast<float>(last)) * -0.5f + 0.75f;
			*visibility = std::min(*visibility, behindTrees);
		}
	}
	return water > 0 || buildings > 0;
}

void ASimJPTerrain::PlaceBuilding(unsigned int x, unsigned int z)
{
	SetUIFlags(x, z, s_uiBuilding);
}

void ASimJPTerrain::PlaceRoad(unsigned int x, unsigned int z)
{
	SetUIFlags(x, z, s_uiRoad);
}

void ASimJPTerrain::PlaceSafariPoint(unsigned int x, unsigned int z)
{
	SetUIFlags(x, z, s_uiSafariPoint);
}

void ASimJPTerrain::PlaceRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                unsigned int content, bool redraw)
{
	for (unsigned int z = std::min(top, bottom); z < std::max(top, bottom); z += s_uiTerrainUIBlockSize)
	{
		for (unsigned int x = std::min(left, right); x < std::max(left, right); x += s_uiTerrainUIBlockSize)
		{
			if (!IsPositionValid(x, z))
				continue; // the original writes over other memory
			const unsigned int flags = SetCell(GetFlags(x, z), GetCellShift(x, z), content);
			if (redraw)
				SetFlags(x, z, flags);
			else
				SetSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE, flags);
		}
	}
}

void ASimJPTerrain::PlaceBuildingRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                        ATerrainFootprintObstructionData& footprint)
{
	const unsigned int size = s_uiTerrainUIBlockSize;
	const unsigned int firstX = left / size;
	const unsigned int firstZ = top / size;
	ForEachCellMiddle(left, top, right, bottom,
	                  [&](unsigned int x, unsigned int z)
	                  {
		                  const unsigned int column = (x / size - firstX) * 2;
		                  const unsigned int row = (z / size - firstZ) * 2;
		                  const auto& obstructed = footprint.m_aucObstructed;
		                  if (row + 1 >= std::size(obstructed[0]) || column + 1 >= std::size(obstructed))
			                  return; // the original reads on
		                  const int quarters = obstructed[column][row] + obstructed[column + 1][row] +
		                                       obstructed[column][row + 1] + obstructed[column + 1][row + 1];
		                  SetUIFlags(x, z,
		                             quarters == 0   ? s_uiFreeBuilding
		                             : quarters >= 4 ? s_uiBuilding
		                                             : s_uiPartialObstructedBuilding);
	                  });
}

void ASimJPTerrain::PlaceBuildingRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                        bool replaceFences)
{
	if (replaceFences)
		PlaceRegion(left, top, right, bottom, s_uiBuilding, true);
	else
		PlaceBuildingOverFence(left, top, right, bottom);
}

void ASimJPTerrain::PlaceBuildingRegionFreeHigh(unsigned int left, unsigned int top, unsigned int right,
                                                unsigned int bottom, int shape)
{
	unsigned int content = shape == 1 ? s_uiFreeBuildingHighRectBL : shape == 2 ? s_uiFreeBuildingHighPlusBL : 0;
	ForEachCellMiddle(left, top, right, bottom, [&](unsigned int x, unsigned int z) { SetUIFlags(x, z, content++); });
}

void ASimJPTerrain::PlaceBuildingOverFence(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	ForEachCellMiddle(left, top, right, bottom,
	                  [&](unsigned int x, unsigned int z)
	                  {
		                  if (!IsFence(x, z))
			                  SetUIFlags(x, z, s_uiBuilding);
	                  });
}

void ASimJPTerrain::PlaceTreeRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                    bool paleo)
{
	PlaceRegion(left, top, right, bottom, paleo ? s_uiPaleoTree : s_uiModernTree, false);
}

void ASimJPTerrain::ClearRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	PlaceRegion(left, top, right, bottom, 0, true);
}

void ASimJPTerrain::ClearRegionLeaveFence(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	ForEachCellMiddle(left, top, right, bottom,
	                  [&](unsigned int x, unsigned int z)
	                  {
		                  if (!IsFence(x, z))
			                  SetUIFlags(x, z, 0);
	                  });
}

void ASimJPTerrain::ClearTreesInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	ForEachCellMiddle(left, top, right, bottom,
	                  [&](unsigned int x, unsigned int z)
	                  {
		                  if (IsTree(x, z))
			                  SetUIFlags(x, z, 0);
	                  });
}

unsigned int ASimJPTerrain::GetTLUIFromFlags(unsigned int flags)
{
	return GetCell(flags, s_uiTLUIShift);
}

unsigned int ASimJPTerrain::GetTRUIFromFlags(unsigned int flags)
{
	return GetCell(flags, s_uiTRUIShift);
}

unsigned int ASimJPTerrain::GetBLUIFromFlags(unsigned int flags)
{
	return GetCell(flags, s_uiBLUIShift);
}

unsigned int ASimJPTerrain::GetBRUIFromFlags(unsigned int flags)
{
	return GetCell(flags, s_uiBRUIShift);
}

bool ASimJPTerrain::IsBuildingFlag(unsigned int content)
{
	return content == s_uiBuilding || content == s_uiFreeBuilding || content >= s_uiFreeBuildingHighRectBL;
}

bool ASimJPTerrain::IsBuildingOrFenceFlag(unsigned int content)
{
	return IsBuildingFlag(content) || content == s_uiFence;
}

bool ASimJPTerrain::IsFreeBuildingFlag(unsigned int content)
{
	return content == s_uiFreeBuilding ||
	       (content >= s_uiFreeBuildingHighRectBL && content <= s_uiFreeBuildingHighPlusTR);
}

bool ASimJPTerrain::IsUIFlagABuilding(unsigned int content)
{
	return IsBuildingOrFenceFlag(content);
}

bool ASimJPTerrain::IsUIFlagAObstructedBuilding(unsigned int content)
{
	return content == s_uiBuilding || content == s_uiFence || content == s_uiPartialObstructedBuilding;
}

bool ASimJPTerrain::IsUIFlagAPartiallyObstructedBuilding(unsigned int content)
{
	return content == s_uiPartialObstructedBuilding;
}

bool ASimJPTerrain::IsUIFlagATree(unsigned int content)
{
	return content == s_uiPaleoTree || content == s_uiModernTree;
}

bool ASimJPTerrain::IsUIFlagRoad(unsigned int content)
{
	return content == s_uiRoad;
}

bool ASimJPTerrain::IsUIFlagWater(unsigned int content)
{
	return content == s_uiWater;
}

bool ASimJPTerrain::IsOnLand(float height)
{
	return height > 0.0f;
}

bool ASimJPTerrain::IsUnderWater(float height)
{
	return height < 0.0f;
}

bool ASimJPTerrain::IsCloseToWater(float height)
{
	return height > -1.0f && height <= 1.0f;
}

bool ASimJPTerrain::IsBetweenDeepWaterAndHills(float height)
{
	return height > m_fDeepWaterEnd && height < m_fHillStartingHeight;
}

bool ASimJPTerrain::IsHillsHeight(float height, float hills, float mountains)
{
	return height >= hills && height < 0.1f + mountains;
}

bool ASimJPTerrain::IsEdgeOfHills(float height, float hills, float range)
{
	return height > hills - range && height <= range + hills;
}

bool ASimJPTerrain::IsMountainHeight(float height, float mountains)
{
	return height >= mountains;
}

bool ASimJPTerrain::IsEdgeOfMountain(float height, float mountains, float range)
{
	return height > mountains - range && height <= range + mountains;
}

bool ASimJPTerrain::IsSteep(float slope, float limit)
{
	return slope > limit;
}

float ASimJPTerrain::CalcTerrainIntersectDist(const TVector3& start, const TVector3& direction, float maxDistance) const
{
	float step = 10.0f;
	for (float distance = 0.0f; distance < maxDistance;)
	{
		const TVector3 position = start + direction * distance;
		const float height = GetHeightField()->GetHeight(static_cast<unsigned int>(Truncate(position.x)),
		                                                 static_cast<unsigned int>(Truncate(position.z)));
		if (-position.y < height) // go back and take smaller steps
		{
			distance = distance - step;
			step = step * 0.5f;
		}
		distance = distance + step;
		if (distance < maxDistance && step < 1.0f)
			return distance;
	}
	return -1.0f;
}

void ASimJPTerrain::RefreshGrassFlags(unsigned int left, unsigned int, unsigned int right, unsigned int bottom)
{
	const THeightField& heights = *GetHeightField();
	const unsigned int lastX = std::min(right / SECTION_SIZE, heights.GetFieldSectionsX() - 1);
	const unsigned int lastZ = std::min(bottom / SECTION_SIZE, heights.GetFieldSectionsZ() - 1);
	// Quirk `cells-start`: the original starts at `left` instead of `top` too. That changes what the player sees, so it
	// stays.
	for (unsigned int sectionZ = left / SECTION_SIZE; sectionZ <= lastZ; ++sectionZ)
	{
		for (unsigned int sectionX = left / SECTION_SIZE; sectionX <= lastX; ++sectionX)
		{
			const unsigned int x = sectionX * SECTION_SIZE + SECTION_SIZE / 2;
			const unsigned int z = sectionZ * SECTION_SIZE + SECTION_SIZE / 2;
			const float strata = ComputeStrataPoint(x, z);
			const unsigned int flags = GetFlags(x, z);
			if (strata > 0.25f && strata < 0.6f)
				AddFlags(x, z, TerrainSectionGrass);
			else if ((flags & TerrainSectionGrass) != 0)
				SetFlags(x, z, flags & ~TerrainSectionGrass);
		}
	}
}

float ASimJPTerrain::ComputeStrataPoint(unsigned int x, unsigned int z)
{
	const THeightField& heights = *GetHeightField();
	if (x >= heights.GetFieldSizeX() || z >= heights.GetFieldSizeZ())
		return 0.0f;
	const float height = heights.GetHeight(x, z);
	const auto sectionX = static_cast<int>(x / SECTION_SIZE);
	const auto sectionZ = static_cast<int>(z / SECTION_SIZE);
	// As in the original, not the position in the section, so the noise is another than in ComputeStrataBuffer.
	const int offsetX = static_cast<int>(x) - sectionX;
	const int offsetZ = static_cast<int>(z) - sectionZ;
	const float noise =
	    static_cast<float>(m_oNoiseTexture.GetCurSectionTextureValue(sectionX, sectionZ, offsetX, offsetZ));
	if (height < m_fDeepWaterEnd)
		return m_fDeepWaterScale * noise + m_fDeepWaterTranslate;
	if (!(height >= m_fHillStartingHeight))
		return m_fBeach;
	if (height > m_fMountainStartingHeight)
	{
		const float share = (height - m_fMountainStartingHeight) / m_fPureMountainHeight;
		const float mountainNoise = static_cast<float>(
		    m_oNoiseTexture.GetCurSectionTextureValue(sectionX * 2, sectionZ * 2, offsetX * 2, offsetZ * 2));
		if (share < 1.0f)
			return std::min((1.0f - share) * (m_fHillScale * noise + m_fHillTranslate) + m_fMountainTranslate +
			                    mountainNoise * m_fMountainScale * share,
			                1.0f);
		return std::min(mountainNoise * m_fMountainScale + m_fMountainTranslate, 1.0f);
	}
	const float type = m_fHillScale * noise + m_fHillTranslate;
	return height < m_fEndWaterBlend ? std::max((1.0f - (m_fEndWaterBlend - height)) * type, m_fBeach) : type;
}
