// ATreeManager::GenererateTreeRegions: where trees grow on a new island.
#include "game/AParkManager.h"
#include "game/ATreeManager.h"
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cstdlib>

using namespace Toshi;

namespace
{

// The ground of the park, or that of a preview, which has fewer heights.
class Ground
{
public:
	Ground(const ATreeManager::ATreeRegionsPreview* preview, int width, int depth) : m_pPreview(preview)
	{
		if (preview == nullptr)
			return;
		m_fScaleX = static_cast<float>(preview->m_pHeights->GetWidth()) / static_cast<float>(width);
		m_fScaleZ = static_cast<float>(preview->m_pHeights->GetWidth()) / static_cast<float>(depth);
	}

	float GetHeight(int x, int z) const
	{
		if (m_pPreview != nullptr)
			return m_pPreview->m_pHeights->GetData(static_cast<int>(static_cast<float>(x) * m_fScaleX),
			                                       static_cast<int>(static_cast<float>(z) * m_fScaleZ));
		return AParkManager::GetTerrain()->GetHeightField()->GetHeight(static_cast<unsigned int>(x),
		                                                               static_cast<unsigned int>(z));
	}

	// Of a cell of 8x8 metres, in the direction in which it is steeper.
	float GetSteepness(int left, int top) const
	{
		const int size = static_cast<int>(ASimJPTerrain::s_uiTerrainUIBlockSize);
		const float scale = 1.0f / static_cast<float>(size * size);
		float sumX = 0.0f;
		float sumZ = 0.0f;
		if (m_pPreview != nullptr)
		{
			ASimJPHeightFieldGeneration& heights = *m_pPreview->m_pHeights;
			for (int i = 0; i < size - 1; i += static_cast<int>(1.0f / m_fScaleX))
			{
				for (int j = 0; j < size - 1; j += static_cast<int>(1.0f / m_fScaleZ))
				{
					const int x = TMath::RoundToInt(static_cast<float>(left + i) * m_fScaleX);
					const int z = TMath::RoundToInt(static_cast<float>(top + j) * m_fScaleX);
					const float height = heights.GetData(x, z);
					if (x < heights.GetWidth() - 1)
						sumX += height - heights.GetData(x + 1, z);
					if (z < heights.GetHeight() - 1)
						sumZ += height - heights.GetData(x, z + 1);
				}
			}
		}
		else
		{
			for (int i = 0; i < size - 1; ++i)
			{
				for (int j = 0; j < size - 1; ++j)
				{
					const float height = GetHeight(left + i, top + j);
					sumX += height - GetHeight(left + i + 1, top + j);
					sumZ += height - GetHeight(left + i, top + j + 1);
				}
			}
		}
		return std::max(TMath::Abs(sumX * scale), TMath::Abs(sumZ * scale));
	}

private:
	const ATreeManager::ATreeRegionsPreview* m_pPreview;
	float m_fScaleX = 1.0f;
	float m_fScaleZ = 1.0f;
};

void ClearPreview(ATreeManager::ATreeRegionsPreview& preview)
{
	std::fill_n(preview.m_pBits, preview.m_iWidth * preview.m_iHeight, static_cast<unsigned short>(0));
}

void AddToPreview(ATreeManager::ATreeRegionsPreview& preview, int x, int z)
{
	const int cellX = x >> preview.m_iCellShift;
	const int cellZ = z >> preview.m_iCellShift;
	const int groupX = cellX >> preview.m_iGroupShift;
	const int groupZ = cellZ >> preview.m_iGroupShift;
	const int bit = cellX - (groupX << preview.m_iGroupShift) + (cellZ - (groupZ << preview.m_iGroupShift)) * 4;
	unsigned short& bits = preview.m_pBits[groupX + groupZ * preview.m_iWidth];
	bits = static_cast<unsigned short>(bits | 1 << bit);
}

} // namespace

void ATreeManager::GenererateTreeRegions(ATreeManager* manager, unsigned int seed, int width, int depth,
                                         ATreeRegionsPreview* preview, int clumpingPoints, int clumpingDistance,
                                         float chanceOutsideClump, float chanceOnFlatGround, float chanceOnSteepGround,
                                         float, float noise)
{
	constexpr int MAX_POINTS = 256;
	constexpr float BORDER = 0.05f;
	constexpr float MIN_HEIGHT = 0.5f;
	constexpr float MAX_HEIGHT = 3.0f;
	constexpr float STEEP = 0.8f;
	constexpr int FAR_AWAY = 1000;
	struct Point
	{
		int x;
		int z;
	};

	if (manager != nullptr)
		preview = nullptr;
	else
		ClearPreview(*preview);
	const Ground ground(preview, width, depth);
	TRandom random;
	random.SetSeed(seed);

	// The trees are close to some points on land. Never ends if there is no land, as in the original.
	Point points[MAX_POINTS];
	const int numPoints = std::min(clumpingPoints, MAX_POINTS);
	const int borderX = static_cast<int>(static_cast<float>(width) * BORDER);
	const int borderZ = static_cast<int>(static_cast<float>(depth) * BORDER);
	for (int i = 0; i < numPoints;)
	{
		points[i].x = random.GetInt(width - 2 * borderX) + borderX;
		points[i].z = random.GetInt(depth - 2 * borderZ) + borderZ;
		if (ground.GetHeight(points[i].x, points[i].z) > 0.0f)
			++i;
	}

	const int size = static_cast<int>(ASimJPTerrain::s_uiTerrainUIBlockSize);
	for (int x = 0; x < width; x += size)
	{
		for (int z = 0; z < depth; z += size)
		{
			const float height = ground.GetHeight(x + size / 2, z + size / 2);
			if (height <= MIN_HEIGHT)
				continue;
			bool hasTrees = false;
			if (height <= MAX_HEIGHT)
			{
				int distance = FAR_AWAY;
				for (int i = 0; i < numPoints; ++i)
					distance = std::min(distance, std::abs(points[i].x - x) + std::abs(points[i].z - z));
				hasTrees = distance > clumpingDistance ? random.GetFloat() <= chanceOutsideClump
				                                       : distance < random.GetInt(2 * clumpingDistance);
				if (hasTrees)
				{
					const bool isSteep = ground.GetSteepness(x, z) > STEEP;
					hasTrees = random.GetFloat() <= (isSteep ? chanceOnSteepGround : chanceOnFlatGround);
				}
			}
			if (random.GetFloat() < noise)
				hasTrees = random.GetInt(1) != 0; // never
			if (!hasTrees)
				continue;
			if (preview != nullptr)
				AddToPreview(*preview, x, z);
			else
				AParkManager::GetTerrain()->PlaceTreeRegion(static_cast<unsigned int>(x), static_cast<unsigned int>(z),
				                                            static_cast<unsigned int>(x + size - 1),
				                                            static_cast<unsigned int>(z + size - 1), false);
		}
	}
}
