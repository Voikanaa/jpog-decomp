#include "game/AWallAddonPlacementState.h"

#include "game/ABlockPath.h"
#include "game/AParkManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AWallBlockPath.h"
#include "game/AWallUnitNode.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(AWallAddonPlacementState)
JPOG_DEFINE_CLASS_COMMON(AWallAddonPlacementState, ABuildPlacementState)

namespace
{

constexpr int TEXT_NO_WALL = 0x1464;
constexpr int SEARCH_RADIUS = 20;
constexpr int BLOCK_SIZE = 8;

} // namespace

// It needs a type.
TObject* TSTDCALL AWallAddonPlacementState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AWallAddonPlacementState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AWallAddonPlacementState::AWallAddonPlacementState(AWallManager::WALLADDON_TYPE type, const char* unitType)
    : ABuildPlacementState(unitType), m_eType(type), m_vCentreOffset(TVector3::VEC_ZERO)
{
}

AWallAddonPlacementState::~AWallAddonPlacementState() = default;

AUnitBuilding* AWallAddonPlacementState::PlaceThing(bool& isDone)
{
	TVector3 position;
	PrePlaceBuilding(position);
	if (!m_pWall)
	{
		isDone = false;
		return nullptr;
	}
	AWallUnitNode* addon = AParkManager::GetWallManager()->ChangeWallIntoAddon(m_pWall, m_eType, m_bIsTurned, nullptr);
	AUnitBuilding* building = addon->GetAddonUnit();
	PostPlaceBuilding(building, position);
	isDone = true;
	return building;
}

bool AWallAddonPlacementState::DeterminePosition(const TVector3& position)
{
	TVector3 place = position;
	int rotation = 0;
	m_pWall = FindClosestWallPoint(position);
	if (m_pWall)
	{
		place = m_pWall->GetPosition();
		const TVector3& facing = m_pWall->GetFacing();
		if (facing.x > 0.5f)
			rotation = 0;
		else if (facing.x < -0.5f)
			rotation = 2;
		else if (facing.z > 0.5f)
			rotation = 1;
		else
			rotation = 3;
	}
	else
	{
		m_oMessage = Toshi::TSystem::GetLocale()->Get(TEXT_NO_WALL);
	}
	if (m_bIsTurned)
		rotation = (rotation + 2) % 4;
	m_pInfo->m_iRotation = static_cast<signed char>(rotation);

	TVector3 offset = m_vCentreOffset;
	offset.RotateY(-(static_cast<float>(rotation) * TMath::HALF_PI));
	place.Add(offset);
	ABuildPlacementState::DeterminePosition(place);
	return m_pWall != nullptr;
}

void AWallAddonPlacementState::CalculateBlockFlags()
{
	ABuildPlacementState::CalculateBlockFlags();
	// The fence isn't in the way.
	for (int i = 0; i < m_iNumWallPoints; ++i)
	{
		int column = m_aiWallPointX[i];
		int row = m_aiWallPointY[i];
		switch (m_pInfo->m_iRotation)
		{
		case 0:
			break;
		case 1:
			column = m_pInfo->m_iWidth - m_aiWallPointY[i] - 1;
			row = m_aiWallPointX[i];
			break;
		case 2:
			row = m_pInfo->m_iDepth - m_aiWallPointY[i] - 1; // the original doesn't mirror the column
			break;
		default:
			column = m_aiWallPointY[i];
			row = m_aiWallPointX[i];
			break;
		}
		m_pInfo->m_uiBlockFlags &= ~(1u << ((column + m_pInfo->m_iWidth * row) & 31));
	}
	if (m_pInfo->m_uiBlockFlags == 0)
		m_oMessage = Toshi::TLString();
}

bool AWallAddonPlacementState::LoadTraits()
{
	if (!ABuildPlacementState::LoadTraits())
		return false;
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitFactory()->GetUnitType(
	    Toshi::TSystem::GetCStringPool()->Get(m_pInfo->m_sUnitType));
	const PProperties* building = type->GetSubSection("Building");
	if (!building)
		return true;
	AUnitFactoryUnitType::GetUnitAttribute(m_vCentreOffset, "CentreOffset", building);
	AUnitFactoryUnitType::GetUnitAttribute(m_iNumWallPoints, "NumWallPoints", building);
	m_iNumWallPoints =
	    std::min(m_iNumWallPoints, static_cast<int>(std::size(m_aiWallPointX))); // the original doesn't check that
	for (int i = 0; i < m_iNumWallPoints; ++i)
	{
		const PProperties* point = AUnitFactoryUnitType::GetSubSection("WallPoint", i, building);
		AUnitFactoryUnitType::GetUnitAttribute(m_aiWallPointX[i], "PosX", point);
		AUnitFactoryUnitType::GetUnitAttribute(m_aiWallPointY[i], "PosY", point);
	}
	return true;
}

void AWallAddonPlacementState::RotateThing(int)
{
	m_bIsTurned = !m_bIsTurned;
	m_pInfo->m_iRotation = -1; // DeterminePosition gives the new one
}

AWallUnitNode* AWallAddonPlacementState::FindClosestWallPoint(const TVector3& position)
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
	AWallUnitNode* middle = walls.GetWall(x + directionX * half, z + directionZ * half, WALLDIR_POSZ, true);
	return middle && !middle->IsAddon() ? middle : nullptr;
}
