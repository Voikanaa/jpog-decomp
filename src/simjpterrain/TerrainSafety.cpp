// ASimJPTerrain: where buildings can be placed and the ground can be levelled.
#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "simjpterrain/HeightGrid.h"
#include "simjpterrain/Slope.h"
#include "toshi/kernel/math/TVector2.h"

#include <algorithm>
#include <cmath>

using jpog::simjpterrain::Slope;
using jpog::simjpterrain::Truncate;
using Toshi::THeightField;
using Toshi::TVector2;

namespace
{

constexpr unsigned int CELL_SIZE = 8;

unsigned int RoundToCell(int position)
{
	return static_cast<unsigned int>(position) & ~(CELL_SIZE - 1);
}

TVector2 ToVector(unsigned int x, unsigned int z)
{
	return TVector2(static_cast<float>(static_cast<int>(x)), static_cast<float>(static_cast<int>(z)));
}

// Calls `isUnsafe(x, z)` for the corners of a cell until one is.
template <class Test> bool AreCornersSafe(unsigned int x, unsigned int z, const Test& isUnsafe)
{
	const unsigned int left = x & ~(CELL_SIZE - 1);
	const unsigned int top = z & ~(CELL_SIZE - 1);
	const unsigned int right = left + CELL_SIZE - 1;
	const unsigned int bottom = top + CELL_SIZE - 1;
	return !isUnsafe(left, top) && !isUnsafe(left, bottom) && !isUnsafe(right, top) && !isUnsafe(right, bottom);
}

} // namespace

bool ASimJPTerrain::IsSafeToPlaceStructure(unsigned int left, unsigned int top, unsigned int right,
                                           unsigned int bottom) const
{
	if (left > right)
		std::swap(left, right);
	if (top > bottom)
		std::swap(top, bottom);
	if (IsBuildingInRegion(left, top, right, bottom))
		return false;

	constexpr float MAX_DIFFERENCE = 2.0f;
	float min = 1000000.0f;
	float max = -1000000.0f;
	float buildingMin = 1000000.0f;
	float buildingMax = -1000000.0f;
	bool building = false;
	for (unsigned int z = top - 1; z < bottom + 1; z += CELL_SIZE)
	{
		for (unsigned int x = left - 1; x < right + 1; x += CELL_SIZE)
		{
			const float height = GetHeightField()->GetHeight(x, z);
			if (IsBuilding(x, z))
			{
				building = true;
				buildingMin = std::min(buildingMin, height);
				buildingMax = std::max(buildingMax, height);
			}
			min = std::min(min, height);
			max = std::max(max, height);
			// Only the left side of the other rows, as in the original, which wants to go on at the right side but
			// steps over it.
			if (z != top - 1 || z == bottom)
				break;
		}
	}
	return max - min <= MAX_DIFFERENCE && (!building || buildingMax - buildingMin <= MAX_DIFFERENCE);
}

bool ASimJPTerrain::IsSafeToLevelSquareRegion(const TVector2& center, unsigned int width, unsigned int depth,
                                              float height, float slope) const
{
	if (height < -1.0f || height >= 50.0f)
		return false;
	const int halfWidth = static_cast<int>(width / 2);
	const int halfDepth = static_cast<int>(depth / 2);
	const unsigned int left = RoundToCell(Truncate(center.x) - halfWidth);
	const unsigned int right = RoundToCell(Truncate(center.x) + halfWidth);
	const unsigned int top = RoundToCell(Truncate(center.y) - halfDepth);
	const unsigned int bottom = RoundToCell(Truncate(center.y) + halfDepth);
	for (unsigned int z = top; z <= bottom; z += CELL_SIZE)
	{
		for (unsigned int x = left; x <= right; x += CELL_SIZE)
		{
			if (IsBuilding(x, z))
				return false;
		}
	}

	const THeightField& heights = *GetHeightField();
	const float steepness = 1.0f / slope;
	const auto isLower = [&](unsigned int x, unsigned int z) { return heights.GetHeight(x, z) < height; };
	// If the slope from the levelled ground is still above (or below) the old ground at some distance.
	const auto isChanged = [&](unsigned int x, unsigned int z, float distance, bool lower)
	{
		const float oldHeight = heights.GetHeight(x, z);
		return lower ? oldHeight <= distance * -steepness + height : distance * steepness + height <= oldHeight;
	};

	// Straight outwards from each side. The loops end at the edge of the field: positions below 0 are very large.
	unsigned int changedLeft = left;
	unsigned int changedRight = right;
	unsigned int changedTop = top;
	unsigned int changedBottom = bottom;
	for (unsigned int x = left; x <= right; x += CELL_SIZE)
	{
		const bool lower = isLower(x, bottom);
		for (unsigned int z = bottom + CELL_SIZE; isChanged(x, z, static_cast<float>(z - bottom), lower);
		     z += CELL_SIZE)
		{
			changedBottom = std::max(changedBottom, z);
			if (IsBuilding(x, z))
				return false;
		}
	}
	for (unsigned int x = left; x <= right; x += CELL_SIZE)
	{
		const bool lower = isLower(x, top);
		for (unsigned int z = top - CELL_SIZE; z < top && isChanged(x, z, static_cast<float>(top - z), lower);
		     z -= CELL_SIZE)
		{
			changedTop = std::min(changedTop, z);
			if (IsBuilding(x, z))
				return false;
		}
	}
	for (unsigned int z = top; z <= bottom; z += CELL_SIZE)
	{
		const bool lower = isLower(left, z);
		for (unsigned int x = left - CELL_SIZE; x < left && isChanged(x, z, static_cast<float>(left - x), lower);
		     x -= CELL_SIZE)
		{
			changedLeft = std::min(changedLeft, x);
			if (IsBuilding(x, z))
				return false;
		}
	}
	for (unsigned int z = top; z <= bottom; z += CELL_SIZE)
	{
		const bool lower = isLower(right, z);
		for (unsigned int x = right + CELL_SIZE; isChanged(x, z, static_cast<float>(x - right), lower); x += CELL_SIZE)
		{
			changedRight = std::max(changedRight, x);
			if (IsBuilding(x, z))
				return false;
		}
	}

	// Then the corners: one row from `sideX` outwards.
	const auto isRowSafe = [&](unsigned int z, float distanceZ, bool toRight, bool lower)
	{
		for (unsigned int distanceX = CELL_SIZE;; distanceX += CELL_SIZE)
		{
			const unsigned int x = toRight ? right + distanceX : left - distanceX;
			if (toRight ? x > changedRight : distanceX > left || x < changedLeft)
				return true;
			if (!isChanged(x, z, TVector2(static_cast<float>(distanceX), distanceZ).Magnitude(), lower))
				return true;
			if (IsBuilding(x, z))
				return false;
		}
	};
	const bool sides[] = {false, true};
	for (const bool toRight : sides)
	{
		const bool lower = isLower(toRight ? right + CELL_SIZE : left - CELL_SIZE, bottom + CELL_SIZE);
		for (unsigned int z = bottom + CELL_SIZE; z <= changedBottom; z += CELL_SIZE)
		{
			if (!isRowSafe(z, static_cast<float>(z - bottom), toRight, lower))
				return false;
		}
	}
	for (const bool toRight : sides)
	{
		const bool lower = isLower(toRight ? right + CELL_SIZE : left - CELL_SIZE, top - CELL_SIZE);
		// The original never ends here if the ground is changed up to the edge of the field.
		for (unsigned int z = top - CELL_SIZE; z < top && z >= changedTop; z -= CELL_SIZE)
		{
			if (!isRowSafe(z, static_cast<float>(top - z), toRight, lower))
				return false;
		}
	}
	return true;
}

bool ASimJPTerrain::IsSafeToLevelSquareRegionUI(unsigned int x, unsigned int z, const TVector2& center,
                                                unsigned int width, unsigned int depth, float height, float slope) const
{
	const int centerX = Truncate(center.x);
	const int centerZ = Truncate(center.y);
	const int halfWidth = static_cast<int>(width / 2);
	const int halfDepth = static_cast<int>(depth / 2);
	if (x >= RoundToCell(centerX - halfWidth) && x <= RoundToCell(centerX + halfWidth) &&
	    z >= RoundToCell(centerZ - halfDepth) && z <= RoundToCell(centerZ + halfDepth))
		return !IsBuilding(x, z);

	const float maxDifference =
	    std::max(ASimJPHeightField::sm_fMaxHeight - height, height - ASimJPHeightField::sm_fMinHeight);
	const float rangeSquared = maxDifference * slope * maxDifference * slope;
	const float sizeX = static_cast<float>(halfWidth);
	const float sizeZ = static_cast<float>(halfDepth);
	const Slope surroundings = {height, slope};
	return AreCornersSafe(x, z,
	                      [&](unsigned int cornerX, unsigned int cornerZ)
	                      {
		                      TVector2 offset = ToVector(cornerX, cornerZ);
		                      offset.Subtract(center);
		                      offset.Abs();
		                      if (offset.x < sizeX && offset.y < sizeZ && IsBuilding(cornerX, cornerZ))
			                      return true;
		                      offset.x = std::max(offset.x - sizeX, 0.0f);
		                      offset.y = std::max(offset.y - sizeZ, 0.0f);
		                      const float distanceSquared = offset.MagnitudeSq();
		                      if (distanceSquared > rangeSquared)
			                      return false;
		                      const float oldHeight = GetHeightField()->GetHeight(cornerX, cornerZ);
		                      const float reach = slope * std::fabs(height - oldHeight);
		                      if (distanceSquared > reach * reach)
			                      return false;
		                      const float share = surroundings.GetShare(std::sqrt(distanceSquared), oldHeight);
		                      if (!(share > 0.0f))
			                      return false;
		                      const float newHeight = surroundings.Change(oldHeight, share);
		                      return ((oldHeight <= newHeight && newHeight <= height) ||
		                              (newHeight <= oldHeight && height <= newHeight)) &&
		                             IsBuilding(cornerX, cornerZ);
	                      });
}

bool ASimJPTerrain::IsSafeToLevelCircleRegionUI(unsigned int x, unsigned int z, const TVector2& center, float radiusZ,
                                                float radiusX, float height, float slope) const
{
	const float radiusXSquared = radiusX * radiusX;
	const float innerSquared = std::min(radiusXSquared, radiusZ * radiusZ);
	const float ratioSquared = (radiusX / radiusZ) * (radiusX / radiusZ);
	const float maxDistance = (ASimJPHeightField::sm_fMaxHeight - ASimJPHeightField::sm_fMinHeight) * slope;
	const float outerRadius = maxDistance + std::max(radiusX, radiusZ);
	const Slope surroundings = {height, slope};
	return AreCornersSafe(
	    x, z,
	    [&](unsigned int cornerX, unsigned int cornerZ)
	    {
		    TVector2 offset = ToVector(cornerX, cornerZ);
		    offset.Subtract(center);
		    const float distanceSquared = offset.MagnitudeSq();
		    if (distanceSquared < innerSquared)
			    return IsBuilding(cornerX, cornerZ);
		    offset.Multiply(offset);
		    const float edgeSquared = ((offset.x + offset.y) * radiusXSquared) / (offset.y * ratioSquared + offset.x);
		    if (distanceSquared <= edgeSquared)
			    return IsBuilding(cornerX, cornerZ);
		    const float distance = std::sqrt(distanceSquared) - std::sqrt(edgeSquared);
		    if (distanceSquared > outerRadius * outerRadius || distance > maxDistance)
			    return false;
		    const float oldHeight = GetHeightField()->GetHeight(cornerX, cornerZ);
		    const float share = surroundings.GetShare(distance, oldHeight);
		    if (!(share > 0.0f))
			    return false;
		    const float newHeight = surroundings.Change(oldHeight, share);
		    return ((oldHeight < newHeight && newHeight <= height) || (newHeight < oldHeight && height <= newHeight)) &&
		           IsBuilding(cornerX, cornerZ);
	    });
}
