#include "game/AGatePlacementState.h"

#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ATarget.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitSelection.h"
#include "game/AWallUnitNode.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/WallSearch.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(AGatePlacementState)
JPOG_DEFINE_CLASS_COMMON(AGatePlacementState, AScrollingState)

namespace
{

constexpr int CELL_SIZE = 8;
constexpr int NUM_DIRECTIONS = 8;
constexpr unsigned int NUM_CURSOR_DECALS = 40;
constexpr int MAX_SQUARES = 16;
constexpr float STRAIGHT = 0.9f; // a part of a direction over this means that it goes along an axis
constexpr auto SELECTION_TYPE = static_cast<AUnitSelection::UnitSelectionType>(2);
constexpr auto NO_SELECTION = static_cast<AUnitSelection::UnitSelectionType>(0);

enum Material : unsigned int
{
	MATERIAL_CELL = 2,
	MATERIAL_ROAD_POINT = 4
};

// The middles of the cells that a building in a fence needs. The first are where the fence is now.
struct Squares
{
	void Add(float x, float z) { points[count++] = TVector2(x, z); }

	TVector2 points[MAX_SQUARES];
	int count = 0;
	int numAtFence = 2;
};

int GetCellCentre(float position)
{
	return (static_cast<int>(position) & ~(CELL_SIZE - 1)) + CELL_SIZE / 2;
}

float GetSign(float value)
{
	return value > 0.5f ? 1.0f : -1.0f;
}

bool IsDiagonal(const TVector3& facing)
{
	return (facing.x > 0.5f && facing.x < 0.8f) || (facing.x < -0.5f && facing.x > -0.8f);
}

// Two cells of a row beside the fence, `distance` from it. `across` is how outer they are from the gate's middle.
void AddRow(Squares& squares, const TVector3& position, const TVector3& facing, float distance, float across)
{
	if (facing.x > 0.5f)
	{
		squares.Add(position.x - across, position.z + distance);
		squares.Add(position.x + across, position.z + distance);
	}
	else if (facing.x < -0.5f)
	{
		squares.Add(position.x - across, position.z - distance);
		squares.Add(position.x + across, position.z - distance);
	}
	else if (facing.z > 0.5f)
	{
		squares.Add(position.x - distance, position.z - across);
		squares.Add(position.x - distance, position.z + across);
	}
	else
	{
		squares.Add(position.x + distance, position.z - across);
		squares.Add(position.x + distance, position.z + across);
	}
}

// Beside a fence that goes diagonally.
void AddHatcheryAtDiagonal(Squares& squares, const TVector3& position, const TVector3& facing)
{
	TVector3 side = facing;
	side.RotateY(TMath::PI * -0.5f);
	const float sideX = GetSign(side.x);
	const float sideZ = GetSign(side.z);
	const float alongX = GetSign(facing.x);
	const float alongZ = GetSign(facing.z);
	for (int row = 0; row < 3; ++row)
	{
		const float inner = static_cast<float>(row) * 8.0f;
		squares.Add(position.x + 4.0f * alongX + sideX * inner, position.z + 4.0f * alongZ + sideZ * inner);
		squares.Add(position.x - 4.0f * alongX + sideX * inner, position.z - 4.0f * alongZ + sideZ * inner);
		const float outer = inner + 4.0f;
		squares.Add(position.x + alongX * 8.0f + sideX * outer, position.z + alongZ * 8.0f + sideZ * outer);
		squares.Add(sideX * outer + position.x, sideZ * outer + position.z);
		squares.Add(position.x - alongX * 8.0f + sideX * outer, position.z - alongZ * 8.0f + sideZ * outer);
	}
}

Squares GetSquares(AWallManager::WALLADDON_TYPE type, const TVector3& position, const TVector3& facing)
{
	Squares squares;
	const bool isDiagonal = IsDiagonal(facing);
	if (type == AWallManager::WALLADDON_HATCHERY)
	{
		if (isDiagonal)
		{
			// The original also takes five squares that it never set.
			AddHatcheryAtDiagonal(squares, position, facing);
			return squares;
		}
		for (int row = 1; row <= 4; ++row)
		{
			AddRow(squares, position, facing, static_cast<float>(row) * 8.0f, 4.0f);
			AddRow(squares, position, facing, static_cast<float>(row) * 8.0f, 12.0f);
		}
		squares.numAtFence = 4;
		return squares;
	}

	const float x = facing.x * 4.0f;
	const float z = facing.z * 4.0f;
	squares.Add(x + position.x, z + position.z);
	squares.Add(-x + position.x, -z + position.z);
	if (type == AWallManager::WALLADDON_GATE)
		return squares;
	if (isDiagonal)
	{
		squares.Add(-x + position.x, z + position.z);
		squares.Add(x + position.x, -z + position.z);
		return squares; // for the safari, the original also takes four squares that it never set
	}
	AddRow(squares, position, facing, 8.0f, 4.0f);
	if (type == AWallManager::WALLADDON_SAFARI)
	{
		AddRow(squares, position, facing, 16.0f, 4.0f);
		AddRow(squares, position, facing, -8.0f, 4.0f);
	}
	return squares;
}

Toshi::TTerrainDecal* CreateSquare(const TVector2& middle, float halfWidth, Material material, const TVector3& colour)
{
	TVector2 corners[4] = {
	    TVector2(middle.x - halfWidth, middle.y - halfWidth), TVector2(middle.x + halfWidth, middle.y - halfWidth),
	    TVector2(middle.x + halfWidth, middle.y + halfWidth), TVector2(middle.x - halfWidth, middle.y + halfWidth)};
	TVector2 uvs[4] = {TVector2(0.0f, 0.0f), TVector2(1.0f, 0.0f), TVector2(1.0f, 1.0f), TVector2(0.0f, 1.0f)};
	return jpog::CreateDecal(corners, uvs, jpog::GetGameMaterial(material), colour, 4, 1.0f);
}

void DestroyDecals(Toshi::TTerrainDecal** decals, unsigned int count)
{
	for (unsigned int i = 0; i < count; ++i)
	{
		jpog::DestroyDecal(decals[i]);
		decals[i] = nullptr;
	}
}

void ShowRoadPoints(const TVector2* points, Toshi::TTerrainDecal** decals, unsigned int count)
{
	DestroyDecals(decals, count);
	const float halfWidth = AConstants::GetFloatConstant(AConstantTypes::DecalRoadPointSingularHalfWidth);
	for (unsigned int i = 0; i < count; ++i)
	{
		const bool isObstructed =
		    AParkManager::GetTerrain()->IsObstructed(static_cast<int>(points[i].x), static_cast<int>(points[i].y));
		decals[i] =
		    CreateSquare(points[i], halfWidth, MATERIAL_ROAD_POINT,
		                 AConstants::GetVector3Constant(isObstructed ? AConstantTypes::DecalColourRoadPointInvalid
		                                                             : AConstantTypes::DecalColourRoadPointValid));
	}
}

} // namespace

// It needs a type.
TObject* TSTDCALL AGatePlacementState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AGatePlacementState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AGatePlacementState::AGatePlacementState(AWallManager::WALLADDON_TYPE type)
    : m_eType(type), m_vTarget(TVector3::VEC_ZERO), m_vWallFacing(TVector3::VEC_POSX),
      m_uiNumRoadPoints(type == AWallManager::WALLADDON_SAFARI ? 1 : 2),
      m_pRoadPoints(std::make_unique<TVector2[]>(m_uiNumRoadPoints)),
      m_ppRoadPointDecals(std::make_unique<Toshi::TTerrainDecal*[]>(m_uiNumRoadPoints)),
      m_vGateFacing(TVector3::VEC_ZERO), m_vGatePosition(TVector3::VEC_ZERO), m_uiNumCursorDecals(NUM_CURSOR_DECALS),
      m_ppCursorDecals(std::make_unique<Toshi::TTerrainDecal*[]>(m_uiNumCursorDecals))
{
}

AGatePlacementState::~AGatePlacementState()
{
	DestroyDecals(m_ppRoadPointDecals.get(), m_uiNumRoadPoints);
	DestroyDecals(m_ppCursorDecals.get(), m_uiNumCursorDecals);
}

bool AGatePlacementState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_PLACE)
	{
		if (m_pWall && m_bCanPlace)
		{
			TVector3 position = jpog::GetTarget()->GetTargettedTerrain();
			PlaceGate(position);
			RemoveSelf();
		}
		return true;
	}
	if (command == AGUICommands::COMMAND_FACING_ROTATE)
	{
		m_bIsTurned = !m_bIsTurned;
		if (m_eType == AWallManager::WALLADDON_VENT)
			MakeViewingVentRoadPointCursors();
		else if (m_eType == AWallManager::WALLADDON_SAFARI)
			MakeSafariDepotRoadPointCursors();
		m_vGateFacing.RotateY(TMath::PI);
		CreatePlacementCursor(m_vGatePosition, m_vGateFacing, m_bIsValid);
		return true;
	}
	return AGameState::ProcessCommand(command, widget);
}

bool AGatePlacementState::OnUpdate(float deltaTime)
{
	m_vTarget = jpog::GetTarget()->GetTargettedTerrain();
	const int cellX = GetCellCentre(m_vTarget.x);
	const int cellZ = GetCellCentre(m_vTarget.z);
	if (cellX == m_iCellX && cellZ == m_iCellZ)
		return AScrollingState::OnUpdate(deltaTime);
	m_iCellX = cellX;
	m_iCellZ = cellZ;

	AUnitSelection& selection = *AParkManager::GetUnitSelection();
	m_pWall = jpog::FindClosestWallMiddle(m_vTarget);
	if (m_pWall)
	{
		m_vGatePosition = m_pWall->GetPosition();
		m_vGateFacing = m_pWall->GetFacing();
		if (m_bIsTurned)
			m_vGateFacing.RotateY(TMath::PI);
		if (CanPlace(cellX, cellZ, WALLDIR_POSZ))
		{
			m_aiUnused[0] = m_aiUnused[2] = cellX;
			m_aiUnused[1] = m_aiUnused[3] = cellZ;
			m_vTarget.x = static_cast<float>(cellX);
			m_vTarget.z = static_cast<float>(cellZ);
			m_bIsValid = true;
		}
		else
		{
			selection.SetSelectionType(SELECTION_TYPE);
			selection.SetSelectionColour(AUnitSelection::COLOUR_RED_TOO);
			m_bIsValid = false;
			m_pWall = nullptr;
		}
		CreatePlacementCursor(m_vGatePosition, m_vGateFacing, m_bIsValid);
	}
	else
	{
		selection.SetSelectionType(NO_SELECTION);
	}

	if (m_pWall)
	{
		selection.SetSelectionType(SELECTION_TYPE);
		selection.SetSelectionColour(AUnitSelection::COLOUR_BLUE);
		m_vWallFacing = m_pWall->GetFacing();
		if (m_eType == AWallManager::WALLADDON_VENT)
			MakeViewingVentRoadPointCursors();
		else if (m_eType == AWallManager::WALLADDON_SAFARI)
			MakeSafariDepotRoadPointCursors();
	}
	return AScrollingState::OnUpdate(deltaTime);
}

void AGatePlacementState::OnActivate()
{
	AScrollingState::OnActivate();
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_CANCEL, AGUICommands::COMMAND_FACING_ROTATE,
	                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_NONE);
}

void AGatePlacementState::OnDeactivate()
{
	AScrollingState::OnDeactivate();
}

bool AGatePlacementState::CanPlace(int, int, eWallDirEnum)
{
	AWallUnitNode* first = nullptr;
	AWallUnitNode* second = nullptr;
	AParkManager::GetWallManager()->GetJoiningPosts(m_pWall, first, second);
	return (!first || CanGateBePlacedBesideThisPost(first)) && (!second || CanGateBePlacedBesideThisPost(second));
}

void AGatePlacementState::PlaceGate(TVector3&)
{
	AWallManager& walls = *AParkManager::GetWallManager();
	int cost = 0;
	walls.GetTypeInfoForAddon(m_eType)->GetUnitAttribute(cost, "BuildCost", "Traits");
	if (cost > 0)
	{
		APlayerInfo* player = AParkManager::GetPlayerInfo();
		if (cost > player->GetPlayerMoney())
			return;
		player->HaveCost(cost, APlayerInfo::MONEY_BUILDING);
	}
	walls.ChangeWallIntoAddon(m_pWall, m_eType, m_bIsTurned, nullptr);
}

void AGatePlacementState::MakeViewingVentRoadPointCursors()
{
	if (!m_pWall)
		return;
	TVector3 direction = m_vWallFacing;
	if (m_bIsTurned)
		direction.RotateY(TMath::PI + -(0.5f * TMath::PI));
	else
		direction.RotateY(-(TMath::PI * 0.5f));

	const TVector3& wall = m_pWall->GetPosition();
	TVector2& first = m_pRoadPoints[0];
	TVector2& second = m_pRoadPoints[1];
	if (std::fabs(direction.x) > STRAIGHT || std::fabs(direction.z) > STRAIGHT)
	{
		first = TVector2(direction.x * 16.0f + wall.x, 16.0f * direction.z + wall.z);
		second = first;
		if (std::fabs(direction.z) > STRAIGHT)
		{
			first.x += -4.0f;
			second.x += 4.0f;
		}
		else
		{
			first.y += -4.0f;
			second.y += 4.0f;
		}
	}
	else
	{
		const auto toWhole = [](float value) { return value > 0.5f ? 1.0f : value < -0.5f ? -1.0f : value; };
		const float x = toWhole(direction.x);
		const float z = toWhole(direction.z);
		first = TVector2(x * 12.0f + wall.x, 12.0f * z + wall.z);
		second = first;
		first.x += x <= 0.0f ? 8.0f : -8.0f;
		if (z > 0.5f)
			second.y += -8.0f;
		else if (z < -0.5f)
			second.y += 8.0f;
	}
	ShowRoadPoints(m_pRoadPoints.get(), m_ppRoadPointDecals.get(), m_uiNumRoadPoints);
}

void AGatePlacementState::MakeSafariDepotRoadPointCursors()
{
	if (!m_pWall)
		return;
	TVector3 direction = m_vWallFacing;
	if (m_bIsTurned)
		direction.RotateY(TMath::PI + -(0.5f * TMath::PI));
	else
		direction.RotateY(-(TMath::PI * 0.5f));

	const TVector3 place = m_pWall->GetPosition() + direction * 24.0f;
	TVector2& point = m_pRoadPoints[0];
	point = TVector2(place.x, place.z);
	const float offset = m_bIsTurned ? -4.0f : 4.0f;
	if (std::fabs(direction.z) > STRAIGHT)
		point.x += offset;
	else
		point.y += offset;
	ShowRoadPoints(m_pRoadPoints.get(), m_ppRoadPointDecals.get(), m_uiNumRoadPoints);
}

void AGatePlacementState::CreatePlacementCursor(const TVector3& position, const TVector3& facing, bool isValid)
{
	DestroyDecals(m_ppCursorDecals.get(), m_uiNumCursorDecals);
	const Squares squares = GetSquares(m_eType, position, facing);
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	m_bCanPlace = true;
	for (int i = 0; i < squares.count; ++i)
	{
		const int x = static_cast<int>(squares.points[i].x);
		const int z = static_cast<int>(squares.points[i].y);
		const bool isFree = isValid && (i < squares.numAtFence || !(terrain.IsBuilding(x, z) || terrain.IsRoad(x, z)));
		if (!isFree)
			m_bCanPlace = false;
		m_ppCursorDecals[i] =
		    CreateSquare(squares.points[i], 4.0f, MATERIAL_CELL,
		                 AConstants::GetVector3Constant(isFree ? AConstantTypes::DecalColourBuildingSquareValid
		                                                       : AConstantTypes::DecalColourBuildingSquareInvalid));
	}
}

bool AGatePlacementState::CanGateBePlacedBesideThisPost(AWallUnitNode* post)
{
	const unsigned int exits = post->GetExits();
	int numExits = 0;
	int last = -1;
	for (int i = 0; i < NUM_DIRECTIONS; ++i)
	{
		if (exits & 1u << i)
		{
			++numExits;
			last = i;
		}
	}
	if (numExits == 1)
		return false;
	if (numExits == 2 && !(exits & 1u << (last + NUM_DIRECTIONS / 2) % NUM_DIRECTIONS))
		return false;
	return !AParkManager::GetWallManager()->GetAddonConnectedToPost(post);
}
