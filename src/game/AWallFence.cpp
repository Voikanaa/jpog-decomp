// What AWallManager does with whole fences: all that is connected to a post.

#include "game/AActiveUnit.h"
#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ASteerManager.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitTraits.h"
#include "game/AWallBlockPath.h"
#include "game/AWallManager.h"
#include "game/WallNodes.h"
#include "simjpterrain/ASimJPTerrain.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <limits>

using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr int GRID_SIZE = 24; // AWallBlockPath::sm_uiWallBlockSize
constexpr int CELL_SIZE = 8;  // ASimJPTerrain::s_uiTerrainUIBlockSize
constexpr std::array<eWallDirEnum, 4> DIRECTIONS = {WALLDIR_POSZ, WALLDIR_NEGX, WALLDIR_NEGZ, WALLDIR_POSX};

struct Fence
{
	std::vector<AWallUnitNode*> aWalls;
	std::vector<AWallUnitNode*> aPosts;
};

// The parts in the order in which the original visits them: those that are closest to the post first.
Fence GetConnectedFence(const AWallManager& walls, AWallUnitNode* start)
{
	Fence fence;
	const auto add = [](std::vector<AWallUnitNode*>& nodes, AWallUnitNode* node)
	{
		if (!node || node->HasBeenChecked())
			return;
		node->SetChecked(true);
		nodes.push_back(node);
	};
	add(fence.aPosts, start);
	for (std::size_t i = 0; i < fence.aPosts.size(); ++i)
	{
		const TVector3& position = fence.aPosts[i]->GetPosition();
		for (AWallUnitNode* wall =
		         walls.GetWall(static_cast<int>(position.x), static_cast<int>(position.z), WALLDIR_POSZ, true);
		     wall; wall = walls.GetNextWall())
		{
			add(fence.aWalls, wall);
			AWallUnitNode* first;
			AWallUnitNode* second;
			walls.GetJoiningPosts(wall, first, second);
			add(fence.aPosts, first);
			add(fence.aPosts, second);
		}
	}
	for (AWallUnitNode* wall : fence.aWalls)
		wall->SetChecked(false);
	for (AWallUnitNode* post : fence.aPosts)
		post->SetChecked(false);
	return fence;
}

// Where fences can have a corner.
bool IsOnGrid(const TVector3& position)
{
	return static_cast<int>(position.x) % GRID_SIZE == CELL_SIZE / 2 &&
	       static_cast<int>(position.z) % GRID_SIZE == CELL_SIZE / 2;
}

int GetSize(AWallUnitNode& post)
{
	return post.GetType() / WALLTYPE_COUNT_PER_SIZE;
}

AWallUnitNode* GetPostInDirection(const AWallManager& walls, const TVector3& position, eWallDirEnum direction,
                                  int distance)
{
	const TVector2& offset = ABlockPath::m_avDir[direction];
	return walls.GetPost(
	    static_cast<int>(position.x) + static_cast<int>(offset.x) * distance,
	    static_cast<unsigned int>(static_cast<int>(position.z) + static_cast<int>(offset.y) * distance));
}

float GetMaxHealth(const AUnit& unit)
{
	float health = 0.0f;
	unit.GetTypeInfo()->GetUnitAttribute(health, AUnitTraits::GetTraitString(TRAIT_HEALTH), "Traits");
	return health;
}

// Of one section, by the costs of the three sizes.
int GetUpgradeCost(const std::array<int, 3>& buildCost, int size, bool toLargest)
{
	const int newSize = size == 0 && toLargest ? 2 : size + 1;
	return newSize < 3 ? buildCost[static_cast<std::size_t>(newSize)] - buildCost[static_cast<std::size_t>(size)] : 0;
}

void SetDirty(AWallManager& walls, const TVector3& position)
{
	walls.SetRenderBufDirty(static_cast<unsigned int>(static_cast<int>(position.x)),
	                        static_cast<unsigned int>(static_cast<int>(position.z)));
}

} // namespace

void jpog::SwitchOffAtBrokenPosts(AWallManager& walls, const WallNodes& nodes)
{
	for (AWallUnitNode* post : nodes.GetAllPosts())
	{
		if (post->IsBroken())
			walls.SetSurroundingElectricity(post, false);
	}
}

AWallUnitNode* AWallManager::FindWeakestWall(AWallUnitNode* post, bool stopAtBroken)
{
	const Fence fence = GetConnectedFence(*this, post);
	const auto setMissingWall = [&](AWallUnitNode& neighbour, eWallDirEnum direction)
	{
		const TVector2& offset = ABlockPath::m_avDir[direction];
		TVector3 position = neighbour.m_vPosition;
		position.x += offset.x * 4.0f;
		position.z += offset.y * 4.0f;
		AParkManager::GetTerrain()->SafeGetHeight(position);
		m_oMissingWall.SetPosition(position);
		m_oMissingWall.SetFacing(TVector3(offset.x, 0.0f, offset.y));
		m_oMissingWall.SetType(static_cast<WALLTYPE>(GetSize(neighbour) * WALLTYPE_COUNT_PER_SIZE));
		m_oMissingWall.SetHealth(0.0f);
	};
	for (AWallUnitNode* brokenPost : fence.aPosts)
	{
		if (!brokenPost->IsBroken())
			continue;
		if (stopAtBroken)
			return brokenPost;

		// The missing section is between this post and one on the other side of the gap.
		for (int distance = CELL_SIZE; distance <= GRID_SIZE; distance += CELL_SIZE)
		{
			for (const eWallDirEnum direction : DIRECTIONS)
			{
				const unsigned int opposite = (static_cast<unsigned int>(direction) + 4) % WALLDIR_COUNT;
				if (brokenPost->GetExits() & 1 << direction || !(brokenPost->GetExits() & 1 << opposite))
					continue;
				if (!GetPostInDirection(*this, brokenPost->m_vPosition, direction, distance))
					continue;
				m_oMissingWall.SetExits(
				    static_cast<unsigned char>(2 * direction)); // no exits, in fact; nothing uses it
				setMissingWall(*brokenPost, direction);
				return &m_oMissingWall;
			}
		}

		// Or the fence ends where it can't.
		if (IsOnGrid(brokenPost->m_vPosition))
			brokenPost->SetBroken(false);
		else if (brokenPost->GetNumExits() == 1)
		{
			m_oMissingWall.SetExits(0);
			for (const eWallDirEnum direction : DIRECTIONS)
			{
				if (brokenPost->GetExits() & 1 << direction)
					setMissingWall(*brokenPost, static_cast<eWallDirEnum>((direction + 4) % WALLDIR_COUNT));
			}
			return &m_oMissingWall;
		}
	}

	AWallUnitNode* weakest = nullptr;
	float lowestHealth = std::numeric_limits<float>::max();
	for (AWallUnitNode* wall : fence.aWalls)
	{
		const float health = wall->GetHealth();
		if (health < lowestHealth)
		{
			lowestHealth = health;
			weakest = wall;
		}
	}
	return weakest;
}

void AWallManager::UpgradeWall(AWallUnitNode* post, bool onlyElectricity, bool isElectric, bool isPaid, bool toLargest)
{
	sm_bUpgradeDone = true;
	const int cost = ::GetUpgradeCost(m_aiBuildCost, GetSize(*post), toLargest);
	const Fence fence = GetConnectedFence(*this, post);
	const auto upgrade = [&](AWallUnitNode& node)
	{
		if (onlyElectricity)
			node.SetElectric(isElectric);
		else
			node.UpgradeNode(toLargest);
	};
	for (AWallUnitNode* node : fence.aPosts)
		upgrade(*node);
	for (AWallUnitNode* wall : fence.aWalls)
	{
		upgrade(*wall);
		TVector3 position = wall->m_vPosition;
		if (!onlyElectricity && isPaid)
		{
			position.y -= 5.0f; // above the wall
			AParkManager::GetPlayerInfo()->AddMoneyChange(position, -cost, false);
		}
		SetDirty(*this, position);
	}
}

int AWallManager::GetUpgradeCost(AWallUnitNode* post, bool toLargest)
{
	return static_cast<int>(GetConnectedFence(*this, post).aWalls.size()) *
	       ::GetUpgradeCost(m_aiBuildCost, GetSize(*post), toLargest);
}

void AWallManager::PerformMaitenence(AWallUnitNode* wall)
{
	const bool isPaid = !AMissionController::GetInstance()->IsMissionSiteB(-1);
	if (wall == &m_oMissingWall)
	{
		const TVector3 position = wall->m_vPosition;
		const TVector3 facing = wall->m_vFacing;
		m_eSize = GetWallSectionSize(wall->m_pUnit->GetTypeInfo()->GetTypeName());
		eWallDirEnum direction = facing.z >= 0.0f ? WALLDIR_POSZ : WALLDIR_NEGZ;
		if (facing.x != 0.0f)
			direction = facing.x > 0.0f ? WALLDIR_POSX : WALLDIR_NEGX;
		const int opposite = (direction + 4) % WALLDIR_COUNT;
		const TVector2 start(position.x - facing.x * 4.0f, position.z - 4.0f * facing.z);
		const TVector2 end(start.x + facing.x * 8.0f, start.y + 8.0f * facing.z);

		// Both sides get the larger size.
		AWallUnitNode* first = GetPost(static_cast<int>(start.x), static_cast<unsigned int>(static_cast<int>(start.y)));
		AWallUnitNode* second = GetPost(static_cast<int>(end.x), static_cast<unsigned int>(static_cast<int>(end.y)));
		if (first && second)
		{
			const int firstSize = GetSize(*first);
			const int secondSize = GetSize(*second);
			if (firstSize != secondSize)
			{
				UpgradeWall(firstSize < secondSize ? first : second, false, isPaid, true,
				            std::abs(firstSize - secondSize) >= 2);
				m_eSize = static_cast<WALLSIZE>(std::max(firstSize, secondSize));
			}
		}
		else if (first || second)
			m_eSize = static_cast<WALLSIZE>(GetSize(first ? *first : *second));

		CreateWallUnit(start, direction, direction, 1u << direction | 1u << opposite, isPaid);
		first = CreatePostUnit(start, WALLDIR_POSZ, WALLDIR_POSZ, 1u << direction);
		second = CreatePostUnit(end, WALLDIR_POSZ, WALLDIR_POSZ, 1u << opposite);
		for (AWallUnitNode* post : {first, second})
		{
			SetPostHeight(post);
			if (post->GetNumExits() != 1)
				continue;
			// There is still a gap if this isn't the end of a fence.
			if (!IsOnGrid(post->m_vPosition))
			{
				post->SetBroken(true);
				continue;
			}
			const int back = (std::countr_zero(post->GetExits()) + 4) % WALLDIR_COUNT;
			AWallUnitNode* other = nullptr;
			for (int distance = CELL_SIZE; distance <= GRID_SIZE && !other; distance += CELL_SIZE)
				other = GetPostInDirection(*this, post->m_vPosition, static_cast<eWallDirEnum>(back), distance);
			if (other && other->IsBroken())
				post->SetBroken(true);
		}

		const int x = static_cast<int>(position.x);
		const int z = static_cast<int>(position.z);
		const int halfX = static_cast<int>(facing.x * 4.0f);
		const int halfZ = static_cast<int>(4.0f * facing.z);
		AParkManager::GetSteerManager()->UpdatePathfinding(
		    static_cast<unsigned int>(x - halfX), static_cast<unsigned int>(z - halfZ),
		    static_cast<unsigned int>(x + halfX), static_cast<unsigned int>(z + halfZ), true);
		jpog::SwitchOffAtBrokenPosts(*this, *m_pNodes);
		SetDirty(*this, position);
	}
	if (!wall->m_pUnit)
		return;
	if (wall->GetHealth() <= 0.0f)
	{
		wall->SetElectric(true);
		SetDirty(*this, wall->m_vPosition);
	}
	wall->SetHealth(GetMaxHealth(*wall->m_pUnit));
}

int AWallManager::GetMaintenenceCost(AWallUnitNode* wall)
{
	AWallUnitNode* first;
	AWallUnitNode* second;
	GetJoiningPosts(wall, first, second);
	int cost = 0;
	if (first && second)
	{
		const int firstSize = GetSize(*first);
		const int secondSize = GetSize(*second);
		if (firstSize != secondSize)
			cost = GetUpgradeCost(firstSize < secondSize ? first : second, std::abs(firstSize - secondSize) >= 2);
	}
	int buildCost = 0;
	wall->m_pUnit->GetTypeInfo()->GetUnitAttribute(buildCost, "BuildCost", "Traits");
	return cost + static_cast<int>(static_cast<float>(buildCost) * (-wall->GetHealthRatio() + 1.0f));
}

void AWallManager::SetSurroundingElectricity(AWallUnitNode* post, bool isOn)
{
	// Fences are switched on a little further away than off.
	const int border = isOn ? CELL_SIZE : 0;
	const auto isNear = [&](float position, float centre)
	{
		const int start = static_cast<int>(centre) / GRID_SIZE * GRID_SIZE;
		return position > static_cast<float>(start - GRID_SIZE - border) &&
		       position < static_cast<float>(start + 2 * GRID_SIZE + border);
	};
	const Fence fence = GetConnectedFence(*this, post);
	for (AWallUnitNode* node : fence.aPosts)
	{
		if (node == post ||
		    (isNear(node->m_vPosition.x, post->m_vPosition.x) && isNear(node->m_vPosition.z, post->m_vPosition.z)))
			node->SetElectric(isOn);
	}
	for (AWallUnitNode* wall : fence.aWalls)
	{
		if (!isNear(wall->m_vPosition.x, post->m_vPosition.x) || !isNear(wall->m_vPosition.z, post->m_vPosition.z))
			continue;
		if (wall->GetHealth() > 0.0f)
			wall->SetElectric(isOn);
		SetDirty(*this, wall->m_vPosition);
	}
}

void AWallManager::SetAllSizes(WALLSIZE size)
{
	if (size < WALLSIZE_SMALL || size > WALLSIZE_LARGE)
		return;
	const int newSize = size;
	const auto setSize = [&](AWallUnitNode& node)
	{
		int type = node.GetType() % WALLTYPE_COUNT_PER_SIZE + newSize * WALLTYPE_COUNT_PER_SIZE;
		if (node.GetType() >= WALLTYPE_GATE)
			type = (node.GetType() < WALLTYPE_VENT ? WALLTYPE_GATE : WALLTYPE_VENT) + newSize;
		node.SetType(static_cast<WALLTYPE>(type));
	};
	for (const std::unique_ptr<AWallUnitNode>& wall : m_pNodes->GetWalls())
		setSize(*wall);
	for (AWallUnitNode* post : m_pNodes->GetAllPosts())
		setSize(*post);
}
