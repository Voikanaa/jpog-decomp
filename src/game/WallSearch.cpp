#include "game/WallSearch.h"

#include "game/ABlockPath.h"
#include "game/AParkManager.h"
#include "game/AWallBlockPath.h"
#include "game/AWallManager.h"
#include "game/AWallUnitNode.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

#include <cstdlib>

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr int SEARCH_RADIUS = 20;
constexpr int BLOCK_SIZE = 8;

} // namespace

AWallUnitNode* jpog::FindClosestWallMiddle(const TVector3& position)
{
	AWallManager& walls = *AParkManager::GetWallManager();
	const AWallUnitNode* post = walls.GetClosestPost(
	    (static_cast<int>(position.x) & ~(BLOCK_SIZE - 1)) + BLOCK_SIZE / 2,
	    (static_cast<int>(position.z) & ~(BLOCK_SIZE - 1)) + BLOCK_SIZE / 2, SEARCH_RADIUS, false, false);
	if (!post)
		return nullptr;

	// Bug of the original: of the sections at the post, it takes that closest to the corner of the map, not to
	// `position`.
	AWallUnitNode* closest = nullptr;
	float closestDistance = TMath::MAXFLOAT;
	for (AWallUnitNode* wall = walls.GetWall(static_cast<int>(post->GetPosition().x),
	                                         static_cast<int>(post->GetPosition().z), WALLDIR_POSZ, true);
	     wall; wall = walls.GetNextWall())
	{
		const float distance = wall->GetPosition().MagnitudeSq();
		if (distance < closestDistance)
		{
			closest = wall;
			closestDistance = distance;
		}
	}
	if (!closest)
		return nullptr;

	// The section in the middle of its block.
	const Toshi::TVector2& direction = ABlockPath::m_avDir[closest->GetDir()];
	const int directionX = std::abs(static_cast<int>(direction.x * 8.0f));
	const int directionZ = std::abs(static_cast<int>(direction.y * 8.0f));
	const int blockSize = static_cast<int>(AWallBlockPath::sm_uiWallBlockSize);
	int x = static_cast<int>(closest->GetPosition().x);
	int z = static_cast<int>(closest->GetPosition().z);
	if (directionX != 0)
		x = x / blockSize * blockSize + BLOCK_SIZE;
	if (directionZ != 0)
		z = z / blockSize * blockSize + BLOCK_SIZE;
	const int half = (blockSize >> ASimJPTerrain::s_uiTerrainUIShift) >> 1;
	return walls.GetWall(x + directionX * half, z + directionZ * half, WALLDIR_POSZ, true);
}
