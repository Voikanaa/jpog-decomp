// Building and removing fences (AWallManager).

#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/ATerrainSelection.h"
#include "game/ATreeManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/AWallBlockPath.h"
#include "game/AWallManager.h"
#include "game/Ground.h"
#include "game/WallNodes.h"
#include "game/WallRenderCache.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>
#include <utility>

using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr int CELL_SIZE = 8; // ASimJPTerrain::s_uiTerrainUIBlockSize

eWallDirEnum Turn(eWallDirEnum direction, int eighths)
{
	return static_cast<eWallDirEnum>((direction + eighths) % WALLDIR_COUNT);
}

unsigned int ToUnsigned(float value)
{
	return static_cast<unsigned int>(static_cast<int>(value));
}

// The height of the ground, with y pointing down.
float GetGround(float x, float z)
{
	return -AParkManager::GetTerrain()->GetHeightField()->GetHeight(ToUnsigned(x), ToUnsigned(z));
}

void UpdateWays(const TVector3& position, float halfWidth, bool clearPaths)
{
	ASteerManager::GetSteerManager()->UpdatePathfinding(
	    ToUnsigned(position.x - halfWidth), ToUnsigned(position.z - halfWidth), ToUnsigned(position.x + halfWidth),
	    ToUnsigned(position.z + halfWidth), clearPaths);
}

void UpdateTrees(float left, float top, float right, float bottom, bool flag)
{
	AParkManager::GetTreeManager()->ResetCacheRegion(ToUnsigned(left), ToUnsigned(top), ToUnsigned(right),
	                                                 ToUnsigned(bottom), flag);
}

bool MustPay()
{
	return !AMissionController::GetInstance()->IsMissionSiteB(-1);
}

} // namespace

// Whole fences

bool AWallManager::CreateWall(WALLSIZE size, TVector3 from, TVector3 to, float maxLengthScale)
{
	m_eSize = size;
	m_bHasBrokenPost = false;
	m_bHasStraightPart = false;
	AWallBlockPath path;
	if (!path.Initialise(TVector2(from.x, from.z), TVector2(to.x, to.z), maxLengthScale))
		return false;
	m_uiBlockWidth = static_cast<int>(AWallBlockPath::sm_uiWallBlockSize);
	const TVector2 start = path.GetCurrent();
	path.Pop();
	if (start.IsEqual(path.GetCurrent()))
		return false;

	const bool isPaid = MustPay();
	const auto build = [&](TVector2& place, eWallDirEnum direction, unsigned int exits)
	{
		const bool isSafariPoint = AParkManager::GetTerrain()->IsSafariPoint(ToUnsigned(place.x), ToUnsigned(place.y));
		CreateWallUnit(place, direction, direction, exits, isPaid);
		CreatePostUnit(place, direction, direction, exits);
		if (isSafariPoint) // never: AWallBlockPath goes round those
			PlaceGateOverSafariNetwork(place);
	};
	TVector2 place = start;
	unsigned int exits = 0; // of the next post, back to the last one
	eWallDirEnum direction;
	do
	{
		const TVector2 next = path.GetCurrent();
		direction = GetDirection(place, next);
		for (int distance = 0; distance < m_uiBlockWidth; distance += m_uiWallLength)
		{
			AddExit(exits, direction);
			build(place, direction, exits);
			exits = 0;
			AddExit(exits, Turn(direction, 4));
			place += ABlockPath::m_avDir[direction] * static_cast<float>(m_uiWallLength);
		}
		place = next;
	} while (!path.Pop());
	CreatePostUnit(place, direction, direction, exits);

	path.Reset();
	do
	{
		TVector2 current = path.GetCurrent();
		TVector2 step = path.GetNext() - current;
		AWallUnitNode* post = GetPost(static_cast<int>(current.x), ToUnsigned(current.y));
		SetPostHeight(post);
		TVector2 postPosition(post->m_vPosition.x, post->m_vPosition.z);
		const bool isLast = path.IsLast();
		if (!isLast)
		{
			step *= static_cast<float>(m_uiWallLength) / std::max(std::fabs(step.x), std::fabs(step.y));
			for (int distance = m_uiWallLength; distance < m_uiBlockWidth; distance += m_uiWallLength)
			{
				current += step;
				post = GetPost(static_cast<int>(current.x), ToUnsigned(current.y));
				SetPostHeight(post);
			}
		}
		RecalcPathfinding(postPosition, Turn(post->m_eDir, 6), isLast);
	} while (!path.Pop());

	if (m_bHasBrokenPost)
		jpog::SwitchOffAtBrokenPosts(*this, *m_pNodes);
	return true;
}

void AWallManager::DestroyAllUnits()
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	SetRenderBufDirty(0, 0, terrain.GetSizeX(), terrain.GetSizeZ());
	m_pRenderCache->Clear();
	m_pNodes->DeleteAll();
}

void AWallManager::SafeDestroyAllPosts()
{
	for (int i = 0; i < m_pNodes->GetNumPostLists(); ++i)
	{
		const Toshi::TQList<AWallUnitNode>& posts = m_pNodes->GetPostLists()[i];
		while (AWallUnitNode* post = posts.Head())
		{
			DestroyPost(post, true);
			if (posts.Head() == post) // there was no wall; the original would never end
				DestroyPost(post, false);
		}
	}
}

// Sections and posts

AWallUnitNode* AWallManager::AddWall(WALLTYPE type, const TVector3& position, const TVector3& facing)
{
	auto node = std::make_unique<AWallUnitNode>();
	if (type < WALLTYPE_GATE)
	{
		AUnit* unit = AUnitManager::GetUnitManager()->CreateStandAloneUnit(sm_aszWallNames[type]);
		node->m_pUnit = unit;
		unit->SetPosition(position);
		unit->SetFacing(facing);
		float health = 0.0f;
		unit->GetTypeInfo()->GetUnitAttribute(health, AUnitTraits::GetTraitString(TRAIT_HEALTH), "Traits");
		node->SetHealth(health);
	}
	node->m_eType = type;
	node->SetPosition(position);
	node->SetFacing(facing);
	AWallUnitNode* wall = m_pNodes->AddWall(std::move(node));
	SetRenderBufDirty(ToUnsigned(position.x), ToUnsigned(position.z));
	PrecacheModel(type);
	return wall;
}

AWallUnitNode* AWallManager::AddPost(WALLTYPE type, const TVector3& position, const TVector3& facing)
{
	auto node = std::make_unique<AWallUnitNode>();
	node->m_eType = type;
	node->SetPosition(position);
	node->SetFacing(facing);
	AWallUnitNode* post = m_pNodes->AddPost(std::move(node));
	AParkManager::GetTerrain()->SetUIFlags(ToUnsigned(position.x), ToUnsigned(position.z), ASimJPTerrain::s_uiFence);
	SetRenderBufDirty(ToUnsigned(position.x), ToUnsigned(position.z));
	PrecacheModel(type);
	return post;
}

AWallUnitNode* AWallManager::AddAddon(AUnitBuilding* unit, WALLTYPE type, const TVector3& position,
                                      const TVector3& facing)
{
	SetRenderBufDirty(ToUnsigned(position.x), ToUnsigned(position.z));
	auto node = std::make_unique<AWallUnitNode>();
	node->m_pAddon = unit;
	node->m_eType = type;
	node->SetPosition(position);
	node->SetFacing(facing);
	AWallUnitNode* addon = m_pNodes->AddWall(std::move(node));
	PrecacheModel(type);
	return addon;
}

void AWallManager::DestroyWall(AWallUnitNode* wall, bool removeFromPosts, bool isBroken)
{
	if (!wall)
		return;
	if (wall->m_pAddon)
	{
		const int size =
		    wall->m_eType < WALLTYPE_GATE ? WALLSIZE_LARGE : (wall->m_eType - WALLTYPE_GATE) % WALLSIZE_NONE;
		AWallUnitNode* section =
		    AddWall(static_cast<WALLTYPE>(size * WALLTYPE_COUNT_PER_SIZE), wall->m_vPosition, wall->m_vFacing);
		section->m_eDir = wall->m_eDir;
		section->SetExits(wall->GetExits());
	}
	else
	{
		AWallUnitNode* first;
		AWallUnitNode* second;
		GetJoiningPosts(wall, first, second);
		if (isBroken && (first || second))
			SetSurroundingElectricity(first ? first : second, false);
		for (AWallUnitNode* post : {first, second})
		{
			if (!post)
				continue;
			if (isBroken)
				post->SetBroken(true);
			if (!removeFromPosts)
				continue;
			RemoveWallDirFromPost(wall->m_eDir, wall->m_vPosition, post);
			if (post->GetNumExits() == 0)
				DestroyPost(post, false);
		}
	}
	SetRenderBufDirty(ToUnsigned(wall->m_vPosition.x), ToUnsigned(wall->m_vPosition.z));
	m_pRenderCache->Forget(*wall);
	m_pNodes->DeleteWall(wall);
}

void AWallManager::DestroyPost(AWallUnitNode* post, bool withWalls)
{
	const TVector3 position = post->m_vPosition;
	SetRenderBufDirty(ToUnsigned(position.x), ToUnsigned(position.z));
	if (withWalls)
	{
		// The post goes with its last wall.
		const unsigned int exits = post->GetExits();
		for (int direction = 0; direction < WALLDIR_COUNT; ++direction)
		{
			if (exits & 1u << direction)
				DestroyWall(GetWall(static_cast<int>(position.x), static_cast<int>(position.z),
				                    static_cast<eWallDirEnum>(direction), false),
				            true, false);
		}
		return;
	}
	AParkManager::GetTerrain()->SetUIFlags(ToUnsigned(position.x), ToUnsigned(position.z), 0);
	UpdateTrees(position.x - 12.0f, position.z - 12.0f, position.x + 12.0f, position.z + 12.0f, true);
	UpdateWays(position, 4.0f, false);
	m_pRenderCache->Forget(*post);
	m_pNodes->DeletePost(post);
}

AWallUnitNode* AWallManager::ChangeWallIntoAddon(AWallUnitNode* wall, WALLADDON_TYPE type, bool isTurned, AUnit* unit)
{
	TVector3 wallFacing = wall->m_vFacing;
	if (isTurned)
		wallFacing.RotateY(TMath::PI);
	TVector3 unitFacing = wallFacing;
	unitFacing.RotateY(TMath::PI / 180.0f * 90.0f);

	TVector3 position = wall->m_vPosition;
	if (type == WALLADDON_VENT || type == WALLADDON_SAFARI)
		position.y = -AParkManager::GetParkManager()->GetBuildingFlattenHeight();
	else
		position.y = -AParkManager::GetTerrain()->GetHeightField()->GetHeight(position.x, position.z);

	unsigned int length = 3 * CELL_SIZE; // across the fence
	if (type == WALLADDON_GATE)
		length = CELL_SIZE;
	else if (type == WALLADDON_SAFARI)
		length = 4 * CELL_SIZE;
	const TVector2 centre(position.x, position.z);
	if (wall->m_eDir % 4 == WALLDIR_POSZ)
	{
		jpog::LevelGround(centre, length, 2 * CELL_SIZE, -position.y);
		UpdateTrees(position.x - 4.0f, position.z - 8.0f, position.x + 4.0f, position.z + 8.0f, false);
	}
	else
	{
		jpog::LevelGround(centre, 2 * CELL_SIZE, length, -position.y);
		UpdateTrees(position.x - 8.0f, position.z - 4.0f, position.x + 8.0f, position.z + 4.0f, false);
	}
	AParkManager::GetTerrainSelection()->RefreshTerrainObjects();

	if (!unit)
	{
		static constexpr const char* UNIT_TYPES[] = {"gate", "vent", "hatchery", "safari"};
		unit = AUnitManager::GetUnitManager()->CreateUnit(UNIT_TYPES[type], position, unitFacing);
	}
	int addonType = WALLTYPE_GATE;
	if (wall->m_eType < WALLTYPE_GATE)
		addonType = (type == WALLADDON_VENT ? WALLTYPE_VENT : WALLTYPE_GATE) + wall->m_eType / WALLTYPE_COUNT_PER_SIZE;
	const unsigned char exits = wall->GetExits();
	DestroyWall(wall, false, false);
	position.y = unit->GetSteer().GetPosition().y;
	AWallUnitNode* addon =
	    AddAddon(static_cast<AUnitBuilding*>(unit), static_cast<WALLTYPE>(addonType), position, wallFacing);
	addon->SetExits(exits);
	return addon;
}

AWallUnitNode* AWallManager::CreateWallUnit(const TVector2& start, eWallDirEnum, eWallDirEnum direction,
                                            unsigned int exits, bool isPaid)
{
	if (AWallUnitNode* wall = GetWall(static_cast<int>(start.x), static_cast<int>(start.y), direction, false))
		return wall;
	TVector3 facing;
	ConvertEnumDirToVector(direction, facing);
	const auto getSign = [](float value) { return value > 0.5f ? 1.0f : value < -0.5f ? -1.0f : 0.0f; };
	TVector3 position(getSign(facing.x) * 4.0f + start.x, 0.0f, getSign(facing.z) * 4.0f + start.y);
	if (AWallUnitNode* addon = GetAddonAtPos(static_cast<int>(position.x), static_cast<int>(position.z)))
		return addon;

	Toshi::TCString name;
	const WALLTYPE type = CalcTypeOfFence(direction, name);
	facing.Normalise();
	facing.Abs();
	AWallUnitNode* wall = AddWall(type, position, facing);
	wall->SetExits(static_cast<unsigned char>(exits));
	SetFenceHeight(wall);
	if (isPaid)
	{
		position.y = wall->m_vPosition.y - 5.0f;
		AParkManager::GetPlayerInfo()->AddMoneyChange(position, -m_aiBuildCost[static_cast<std::size_t>(m_eSize)],
		                                              false);
	}
	return wall;
}

AWallUnitNode* AWallManager::CreatePostUnit(const TVector2& position, eWallDirEnum, eWallDirEnum, unsigned int exits)
{
	if (AWallUnitNode* post = GetPost(static_cast<int>(position.x), ToUnsigned(position.y)))
	{
		if (exits != post->GetExits())
		{
			post->AddExits(static_cast<unsigned char>(exits));
			RecalcPost(post);
		}
		return post;
	}
	TVector3 facing;
	Toshi::TCString name;
	const WALLTYPE type = GetPostType(exits, facing, name);
	AWallUnitNode* post = AddPost(type, position.GetVector3XZ(), facing);
	post->SetExits(static_cast<unsigned char>(exits));
	return post;
}

void AWallManager::PlaceGateOverSafariNetwork(TVector2& position)
{
	SetRenderBufDirty(ToUnsigned(position.x), ToUnsigned(position.y));
	AParkManager::GetSafariNetworkManager()->PlaceGate(ToUnsigned(position.x), ToUnsigned(position.y));
}

void AWallManager::RemoveWallDirFromPost(eWallDirEnum direction, const TVector3& wallPosition, AWallUnitNode* post)
{
	SetRenderBufDirty(ToUnsigned(post->m_vPosition.x), ToUnsigned(post->m_vPosition.z));
	// `direction` or its opposite: the one from the post to the wall.
	const bool isAlongZ = direction % 4 == WALLDIR_POSZ;
	const bool isBehind = isAlongZ ? post->m_vPosition.z > wallPosition.z : post->m_vPosition.x > wallPosition.x;
	const eWallDirEnum first = static_cast<eWallDirEnum>(direction % 4); // to a smaller x, except along z
	const eWallDirEnum exit = isAlongZ == isBehind ? Turn(first, 4) : first;
	post->DelExits(static_cast<unsigned char>(1 << exit));
	if (post->GetNumExits() == 0)
		return;
	m_eSize = static_cast<WALLSIZE>(post->m_eType / WALLTYPE_COUNT_PER_SIZE);
	TVector3 facing;
	Toshi::TCString name;
	const WALLTYPE type = GetPostType(post->GetExits(), facing, name);
	post->SetFacing(facing);
	post->m_eType = type;
}

void AWallManager::RecalcPost(AWallUnitNode* post)
{
	SetRenderBufDirty(ToUnsigned(post->m_vPosition.x), ToUnsigned(post->m_vPosition.z));
	TVector3 facing;
	Toshi::TCString name;
	post->m_eType = GetPostType(post->GetExits(), facing, name);
	post->SetFacing(facing);
	if (post->IsBroken())
	{
		m_bHasBrokenPost = true;
		SetSurroundingElectricity(post, true);
		post->SetBroken(false);
	}
}

// `name` is without the size.
WALLTYPE AWallManager::GetPostType(unsigned int exits, TVector3& facing, Toshi::TCString& name)
{
	exits &= 0xFF;
	int last = std::bit_width(exits) - 1;
	const auto hasExit = [&](int eighths) { return (exits & 1u << (last + eighths) % WALLDIR_COUNT) != 0; };
	int type = WALLTYPE_POST;
	name = "pst";
	switch (std::popcount(exits))
	{
	case 1:
		break;
	case 2:
		if (hasExit(4))
			break;
		type = WALLTYPE_CORNER;
		name = "crn90";
		if (hasExit(6))
			break;
		if (hasExit(2))
			last += 2;
		else // no such corner
		{
			type = WALLTYPE_SECTION;
			name = "pst";
		}
		break;
	case 3:
	case 4:
		type = WALLTYPE_CROSSING;
		name = "crs90";
		break;
	default:
		type = WALLTYPE_SECTION;
		break;
	}
	ConvertEnumDirToVector(static_cast<eWallDirEnum>((last + 2) % WALLDIR_COUNT), facing);
	return static_cast<WALLTYPE>(static_cast<int>(m_eSize) * WALLTYPE_COUNT_PER_SIZE + type);
}

WALLTYPE AWallManager::CalcTypeOfFence(eWallDirEnum direction, Toshi::TCString& name)
{
	name = direction % 2 == 0 ? "sct90" : "sct45"; // there are no parts for 45 degrees
	return static_cast<WALLTYPE>(static_cast<int>(m_eSize) * WALLTYPE_COUNT_PER_SIZE);
}

// Heights. y points down, so the smallest one is the highest.

// As high as the highest of its walls and the ground.
void AWallManager::SetPostHeight(AWallUnitNode* post)
{
	TVector3 position = post->m_vPosition;
	position.y = GetGround(position.x, position.z);
	for (AWallUnitNode* wall = GetWall(static_cast<int>(position.x), static_cast<int>(position.z), post->m_eDir, true);
	     wall; wall = GetNextWall())
		position.y = std::min(position.y, wall->m_vPosition.y);
	post->SetPosition(position);
}

// On the highest ground of its middle and its ends.
void AWallManager::SetFenceHeight(AWallUnitNode* wall)
{
	TVector3 position = wall->m_vPosition;
	const TVector2 half = ABlockPath::m_avDir[wall->m_eDir] * 4.0f;
	position.y = std::min({GetGround(position.x, position.z), GetGround(position.x + half.x, position.z + half.y),
	                       GetGround(position.x - half.x, position.z - half.y)});
	wall->SetPosition(position);
}

void AWallManager::ResetAllPostHeights()
{
	for (AWallUnitNode* post : m_pNodes->GetAllPosts())
		SetPostHeight(post);
}

void AWallManager::RefreshWallHeights(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	constexpr int WALL_BORDER = 10;
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const auto toStart = [](unsigned int value)
	{ return static_cast<unsigned int>(std::max(static_cast<int>(value) - WALL_BORDER, 0)); };
	const auto toEnd = [](unsigned int value, unsigned int size)
	{ return static_cast<unsigned int>(std::min(static_cast<int>(value) + WALL_BORDER, static_cast<int>(size) - 1)); };
	SetRenderBufDirty(toStart(left), toStart(top), toEnd(right, terrain.GetSizeX()), toEnd(bottom, terrain.GetSizeZ()));

	const auto isNear = [&](const TVector3& position, float border)
	{
		return position.x >= static_cast<float>(left) - border && position.z >= static_cast<float>(top) - border &&
		       position.x <= static_cast<float>(right) + border && position.z <= static_cast<float>(bottom) + border;
	};
	for (AWallUnitNode* post : m_pNodes->GetAllPosts())
	{
		TVector3 position = post->m_vPosition;
		if (!isNear(position, 4.0f))
			continue;
		position.y = GetGround(position.x, position.z);
		post->SetPosition(position);
	}

	for (const std::unique_ptr<AWallUnitNode>& wall : m_pNodes->GetWalls())
	{
		TVector3 position = wall->m_vPosition;
		if (!isNear(position, static_cast<float>(WALL_BORDER)))
			continue;
		AWallUnitNode* first;
		AWallUnitNode* second;
		GetJoiningPosts(wall.get(), first, second);
		if (!first || !second)
			continue;
		position.y = std::max(first->m_vPosition.y, second->m_vPosition.y); // the lower one
		wall->SetPosition(position);
		if (wall->m_pAddon)
		{
			TVector3 addonPosition = wall->m_pAddon->GetSteer().GetPosition();
			addonPosition.y = position.y;
			wall->m_pAddon->GetSteer().SetPosition(addonPosition);
		}
	}
}

// Ways of units

void AWallManager::RecalcPathfinding(TVector2& position, eWallDirEnum direction, bool isLast)
{
	const auto update = [](float left, float top, float right, float bottom)
	{
		ASteerManager::GetSteerManager()->UpdatePathfinding(ToUnsigned(left), ToUnsigned(top), ToUnsigned(right),
		                                                    ToUnsigned(bottom), true);
		UpdateTrees(left, top, right, bottom, true);
	};
	if (!m_bHasStraightPart)
	{
		m_bHasStraightPart = true;
		m_eStraightDir = direction;
		m_oStraightStart = position;
	}
	const bool wasDiagonal = m_eStraightDir % 2 != 0;
	if (wasDiagonal)
	{
		const float size = static_cast<float>(m_uiBlockWidth);
		m_oStraightStart = position;
		update(position.x + 4.0f, position.y + 4.0f, position.x + size - 4.0f, position.y + size - 4.0f);
	}
	if (direction == m_eStraightDir && !isLast)
		return;
	if (!wasDiagonal)
	{
		update(std::min(m_oStraightStart.x, position.x) - 4.0f, std::min(m_oStraightStart.y, position.y) - 4.0f,
		       std::max(m_oStraightStart.x, position.x) + 4.0f, std::max(m_oStraightStart.y, position.y) + 4.0f);
	}
	m_eStraightDir = direction;
	m_oStraightStart = position;
}

// Directions

eWallDirEnum AWallManager::GetDirection(const TVector2& from, const TVector2& to)
{
	constexpr float COS_22_5 = 0.923879504f;
	constexpr float COS_67_5 = 0.382683426f;
	const float width = static_cast<float>(m_uiBlockWidth);
	const float scale = 1.0f / width;
	const float diagonalScale = 1.0f / (width * std::sqrt(2.0f));
	TVector2 way = to - from;
	if (std::fabs(way.x) != width)
		way.y *= scale;
	else if (std::fabs(way.y) != width)
		way.x *= scale;
	else
		way *= diagonalScale;

	const float cosine = TVector2::DotProduct(way, TVector2(1.0f, 0.0f));
	if (cosine >= COS_22_5)
		return WALLDIR_POSX;
	if (cosine <= -COS_22_5)
		return WALLDIR_NEGX;
	const bool isDown = way.y >= 0.0f;
	if (cosine >= COS_67_5)
		return isDown ? WALLDIR_POSX_POSZ : WALLDIR_POSX_NEGZ;
	if (cosine >= -COS_67_5)
		return isDown ? WALLDIR_POSZ : WALLDIR_NEGZ;
	return isDown ? WALLDIR_NEGX_POSZ : WALLDIR_NEGX_NEGZ;
}

void AWallManager::AddExit(unsigned int& exits, eWallDirEnum direction)
{
	if (direction >= 0 && direction < WALLDIR_COUNT)
		exits |= 1u << direction;
}

bool AWallManager::IsValidJoin(unsigned int exits, unsigned int newExits) const
{
	const unsigned int all = (exits | newExits) & 0xFF;
	const int last = std::bit_width(all) - 1;
	const auto hasExit = [&](int eighths) { return (all & 1u << (last + eighths) % WALLDIR_COUNT) != 0; };
	switch (std::popcount(all))
	{
	case 1:
		return true;
	case 2: // at least a right angle
		return hasExit(4) || hasExit(6) || hasExit(2) || hasExit(5) || hasExit(3);
	case 3:
		return hasExit(4) ? hasExit(6) || hasExit(2) : hasExit(6) && hasExit(2);
	case 4:
		return hasExit(4) && hasExit(2) && hasExit(6);
	default:
		return false;
	}
}

bool AWallManager::IsWallOn45DegAngle(unsigned int exits) const
{
	return (exits & 0x55) != 0;
}

void AWallManager::ConvertEnumDirToVector(eWallDirEnum direction, TVector3& vector)
{
	vector.y = 0.0f;
	if (direction < 0 || direction >= WALLDIR_COUNT)
		return;
	const float length = direction % 2 == 0 ? 1.0f : 0.707106769f;
	vector.x = ABlockPath::m_avDir[direction].x * length;
	vector.z = ABlockPath::m_avDir[direction].y * length;
}

unsigned char AWallManager::RotateExitsFromTop(unsigned char exits, eWallDirEnum direction)
{
	return std::rotl(exits, direction);
}
