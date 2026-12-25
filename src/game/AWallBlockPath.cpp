#include "game/AWallBlockPath.h"

#include "game/AParkManager.h"
#include "game/AWallManager.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/render/DefineClass.h"

#include <cmath>
#include <cstdlib>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;

JPOG_DEFINE_CLASS(AWallBlockPath, ABlockPath)

const unsigned int AWallBlockPath::sm_uiWallBlockSize = 24;
const float AWallBlockPath::sm_WallSteepnessMultiplier = 0.0f;

namespace
{

constexpr unsigned int NUM_DIRECTIONS = 8;

unsigned int GetOpposite(unsigned int direction)
{
	return (direction + 4) % NUM_DIRECTIONS;
}

bool IsSameLine(unsigned int a, unsigned int b)
{
	return a == b || a == GetOpposite(b);
}

} // namespace

AWallBlockPath::AWallBlockPath() : m_oMin(0.0f, 0.0f), m_oMax(1008.0f, 1008.0f)
{
	Allow45DegreeTurns(false);
	sm_uiBlockSize = sm_uiWallBlockSize;
	if (const ASimJPTerrain* terrain = AParkManager::GetTerrain())
	{
		const float border = static_cast<float>(sm_uiWallBlockSize);
		m_oMin.Set(border, border);
		m_oMax.Set(static_cast<float>(terrain->GetSizeX()) - border, static_cast<float>(terrain->GetSizeZ()) - border);
	}
}

AWallBlockPath::~AWallBlockPath() = default;

const TVector2& AWallBlockPath::GetMaxPos()
{
	return m_oMax;
}

const TVector2& AWallBlockPath::GetMinPos()
{
	return m_oMin;
}

bool AWallBlockPath::IsPositionObstructed(TVector2& position, unsigned int from, unsigned int to, bool ignoreDirections)
{
	const bool isEnd = position.IsEqual(m_oStart) || position.IsEqual(m_oEnd);
	// The original compares x with the largest z; all terrains are square.
	if (isEnd && (position.x < m_oMin.x || position.y < m_oMin.y || position.x >= m_oMax.y || position.y >= m_oMax.y))
		return true;
	const int turn = std::abs(static_cast<int>(from) - static_cast<int>(to));
	if (!ignoreDirections && turn > 2 && turn < 6)
		return true; // back to where it came from

	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.y);
	const unsigned int content = AParkManager::GetTerrain()->GetUIFlags(x, z);
	if (content != ASimJPTerrain::s_uiFence)
	{
		return content == ASimJPTerrain::s_uiBuilding || content == ASimJPTerrain::s_uiFreeBuilding ||
		       content >= ASimJPTerrain::s_uiFreeBuildingHighRectBL || content == ASimJPTerrain::s_uiRoad ||
		       content == ASimJPTerrain::s_uiDirtyRoad || content == ASimJPTerrain::s_uiRoadWithBench ||
		       content == ASimJPTerrain::s_uiDirtyRoadWithBench || content == ASimJPTerrain::s_uiRoadWithBin ||
		       content == ASimJPTerrain::s_uiDirtyRoadWithBin || content == ASimJPTerrain::s_uiSafariPoint;
	}

	// Fences can join others of the same size, but not where a gate is.
	const AWallManager& walls = *AParkManager::GetWallManager();
	AWallUnitNode* post = walls.GetPost(x, static_cast<unsigned int>(z));
	if (!post || post->GetType() / WALLTYPE_COUNT_PER_SIZE != walls.GetCurWallSize())
		return true;
	if (ignoreDirections)
		return false;
	if (AWallUnitNode* addon = walls.GetAddonConnectedToPost(post))
	{
		const unsigned int direction = static_cast<unsigned int>(addon->GetDir());
		if (!IsSameLine(from, to) || !IsSameLine(direction, to))
			return true;
	}
	const unsigned int back = isEnd ? to : GetOpposite(from);
	return !walls.IsValidJoin(post->GetExits(),
	                          GetExits(static_cast<eBlockDirEnum>(back)) | GetExits(static_cast<eBlockDirEnum>(to)));
}

bool AWallBlockPath::IsDiagonalPositionValid(TVector2& position)
{
	const int difference = static_cast<int>(position.y) - static_cast<int>(position.x);
	return static_cast<unsigned int>(difference) % (2 * sm_uiBlockSize) == 0;
}

float AWallBlockPath::SteepnessMultiplier()
{
	return sm_WallSteepnessMultiplier;
}

float AWallBlockPath::StraightLineDistance(const TVector2&, const TVector2&)
{
	return TVector2::Distance(m_oStart, m_oEnd);
}

unsigned int AWallBlockPath::GetExits(eBlockDirEnum direction)
{
	return static_cast<unsigned int>(direction) < NUM_DIRECTIONS ? 1u << direction : 0;
}
