#include "game/APathLayingState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ADemolishState.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ASoundManager.h"
#include "game/ATacMapState.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainDecal.h"

#include <cmath>
#include <limits>

using jpog::PathDecal;
using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

enum APathLayingState::PATHDIR : int
{
	PATHDIR_POSZ,
	PATHDIR_NEGZ,
	PATHDIR_NEGX,
	PATHDIR_POSX
};

JPOG_DEFINE_CLASS(APathLayingState, AScrollingState)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x5704B);
constexpr int CELL_SIZE = 8;
constexpr int NUM_DECALS = 25;
constexpr float CAMERA_RADIUS = 100.0f;
constexpr float MAX_LINE_LENGTH_SQ = 100.0f * 100.0f;
constexpr float COST_HEIGHT = 5.0f; // above the ground
constexpr float MAX_HEIGHT = 1.5f;  // above that of buildings
constexpr unsigned int MATERIAL_ROAD_POINT = 4;

enum Flag : unsigned short
{
	FLAG_HAS_START = 1,
	FLAG_IS_VALID = 2,     // there is a way
	FLAG_IS_FREE = 4,      // the place for the start
	FLAG_IS_AFFORDABLE = 8 // checked only for ways to another place
};

enum Sound : int
{
	SOUND_BUILT = 0xA,
	SOUND_BLOCKED = 0xB,
	SOUND_NO_MONEY = 0x21E
};

enum Text : int
{
	TEXT_NO_MONEY = 0x1407,
	TEXT_ROADS = 0x146B,
	TEXT_TOO_MANY_ROADS = 0x203C
};

void PlaySound(Sound sound)
{
	ASoundManager::GetInstance()->PlaySound(sound);
}

const TVector3& GetFocalPoint()
{
	return ACameraManager::GetCameraManager()->GetActiveCamera()->GetFocalPoint();
}

int GetPathCost()
{
	return AConstants::GetIntConstant(AConstantTypes::PathCost);
}

bool ShowCost(int cost)
{
	return AParkManager::GetPlayerInfo()->SetMoneyPreview(cost, APlayerInfo::MONEY_BUILDING,
	                                                      Toshi::TSystem::GetLocale()->Get(TEXT_ROADS));
}

ARoadPoint* GetRoadPoint(const TVector2& position)
{
	return ARoadNetwork::GetRoadNetwork()->GetRoadPoint(static_cast<int>(position.x), static_cast<int>(position.y));
}

void KeepInside(float& position, unsigned int size)
{
	if (static_cast<unsigned int>(static_cast<int>(position)) >= size)
		position = static_cast<float>(size - 1);
}

bool CanStartAt(const TVector2& position)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.y);
	if ((terrain.IsBuilding(x, z) && !GetRoadPoint(position)) || terrain.IsWater(x, z) || terrain.IsFence(x, z))
		return false;
	return terrain.GetLODHeight(static_cast<float>(x), static_cast<float>(z)) <
	       AParkManager::GetParkManager()->GetBuildingFlattenHeight() + MAX_HEIGHT;
}

} // namespace

PathDecal::PathDecal()
    : m_iX(static_cast<short>(std::numeric_limits<int>::max())),
      m_iZ(static_cast<short>(std::numeric_limits<int>::max()))
{
}

APathLayingState::APathLayingState(ARoadPoint* start) : m_vEnd(0.0f, 0.0f), m_vStart(0.0f, 0.0f)
{
	for (int i = 0; i < NUM_DECALS; ++i)
		m_oFreeDecals.InsertHead(new PathDecal);
	if (!start)
		return;
	m_vStart = start->GetPosition2D();
	m_uiFlags |= FLAG_HAS_START;
}

APathLayingState::~APathLayingState()
{
	DestroyAllPathDecals();
	m_oDecals.DeleteAll();
	m_oFreeDecals.DeleteAll();
}

bool APathLayingState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	return AScrollingState::ProcessInput(event, map);
}

bool APathLayingState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_TAC_MAP_ACTIVATE:
		TransferControl(new ATacMapState);
		return true;
	case AGUICommands::COMMAND_MENU:
		RemoveSelf();
		return true;
	case AGUICommands::COMMAND_DELETE:
		m_uiFlags &= ~FLAG_HAS_START;
		DestroyAllPathDecals();
		TransferControl(new ADemolishState(ADemolishState::DEMOLISH_ROADS, false));
		return true;
	case AGUICommands::COMMAND_PLACE_NEW:
		m_uiFlags &= ~FLAG_HAS_START;
		DestroyAllPathDecals();
		return true;
	case AGUICommands::COMMAND_PLACE:
		break;
	default:
		return AGameState::ProcessCommand(command, widget);
	}

	if (!ARoadNetwork::AreUnderRoadLimit())
	{
		GetHUDState().SetHintMessage(Toshi::TSystem::GetLocale()->Get(TEXT_TOO_MANY_ROADS), 0.0f);
		PlaySound(SOUND_BLOCKED);
		return true;
	}
	if (!(m_uiFlags & FLAG_HAS_START))
	{
		if (m_uiFlags & FLAG_IS_FREE)
		{
			m_vStart = m_vEnd;
			m_uiFlags |= FLAG_HAS_START;
		}
		else
		{
			PlaySound(SOUND_BLOCKED);
		}
		return true;
	}

	ARoadNetwork& network = *ARoadNetwork::GetRoadNetwork();
	APlayerInfo& player = *AParkManager::GetPlayerInfo();
	const bool isOnePoint = m_vEnd.IsEqual(m_vStart);
	if ((m_uiFlags & (FLAG_IS_VALID | FLAG_IS_AFFORDABLE)) == (FLAG_IS_VALID | FLAG_IS_AFFORDABLE))
	{
		// Bug of the original: if the player pointed at another place before, no single point can be built.
		if (isOnePoint && !GetRoadPoint(m_vEnd))
		{
			PlaySound(SOUND_BLOCKED);
			return true;
		}
		PlaySound(SOUND_BUILT);
		player.HaveCost(m_iCost, APlayerInfo::MONEY_BUILDING);
		network.CreateRoad(m_vStart, m_vEnd);
		m_vStart = m_vEnd;
		m_uiFlags = FLAG_HAS_START | FLAG_IS_FREE;
		DestroyAllPathDecals();
		LockToCenter(GetFocalPoint(), CAMERA_RADIUS);
		if (m_bIsFirstRoad)
		{
			m_bIsFirstRoad = false;
			GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_DELETE,
			                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_PLACE_NEW);
		}
		return true;
	}
	if (m_iCost > player.GetPlayerMoney())
	{
		GetHUDState().SetHintMessage(Toshi::TSystem::GetLocale()->Get(TEXT_NO_MONEY), 3.0f);
		PlaySound(SOUND_BLOCKED);
		PlaySound(SOUND_NO_MONEY);
		return true;
	}
	if (!isOnePoint || GetRoadPoint(m_vEnd))
	{
		PlaySound(SOUND_BLOCKED);
		return true;
	}
	PlaySound(SOUND_BUILT);
	player.HaveCost(GetPathCost(), APlayerInfo::MONEY_BUILDING);
	ARoadPoint* point = network.CreateRoadPoint(m_vStart, true);
	jpog::LevelGround(point->GetPosition2D(), CELL_SIZE, CELL_SIZE,
	                  AParkManager::GetParkManager()->GetBuildingFlattenHeight());
	network.ConnectRoadPointToNeighbours(point);
	point->BuildDecals();
	m_uiFlags = FLAG_HAS_START | FLAG_IS_FREE;
	DestroyAllPathDecals();
	LockToCenter(GetFocalPoint(), CAMERA_RADIUS);
	return true;
}

bool APathLayingState::OnUpdate(float deltaTime)
{
	if (!ARoadNetwork::AreUnderRoadLimit())
		return true;
	const bool result = AScrollingState::OnUpdate(deltaTime);
	if (!(m_uiFlags & FLAG_HAS_START))
		LockToCenter(GetFocalPoint(), CAMERA_RADIUS);

	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	m_vEnd.SetXZFromVector3(jpog::GetTarget()->GetTargettedTerrain());
	ABlockPath::MakePositionValid(m_vEnd, ABlockPath::sm_uiRoadBlockSize);
	KeepInside(m_vEnd.x, terrain.GetHeightField()->GetFieldSizeX());
	KeepInside(m_vEnd.y, terrain.GetHeightField()->GetFieldSizeZ());

	const auto setFlag = [this](Flag flag, bool isSet)
	{ m_uiFlags = static_cast<unsigned short>(isSet ? m_uiFlags | flag : m_uiFlags & ~flag); };
	bool hasPath = false;
	if (!(m_uiFlags & FLAG_HAS_START))
	{
		setFlag(FLAG_IS_FREE, CanStartAt(m_vEnd));
		ShowCost(0);
	}
	else
	{
		TVector2 start = m_vStart;
		TVector2 end = m_vEnd;
		ABlockPath::MakePositionValid(start, ABlockPath::BlockSize());
		ABlockPath::MakePositionValid(end, ABlockPath::BlockSize());
		if (terrain.IsWater(static_cast<int>(m_vEnd.x), static_cast<int>(m_vEnd.y)))
		{
			setFlag(FLAG_IS_VALID, false);
			m_iCost = 0;
			ShowCost(0);
		}
		else if ((start - end).MagnitudeSq() < TMath::FLOATEPSILON)
		{
			const bool isAffordable = ShowCost(GetPathCost());
			const bool isObstructed = m_oPath.IsPositionObstructed(end, 8, 8, false);
			setFlag(FLAG_IS_VALID, isAffordable);
			m_iCost = static_cast<short>(isObstructed ? 0 : GetPathCost());
			ShowCost(m_iCost);
		}
		else if (!m_oPath.Initialise(m_vStart, m_vEnd, ARoadNetwork::s_fMaxLengthScale))
		{
			setFlag(FLAG_IS_VALID, false);
			ShowCost(0);
		}
		else
		{
			hasPath = true;
			setFlag(FLAG_IS_VALID, true);
			m_iCost = 0;
			TVector2 position(-1.0f, -1.0f);
			do
			{
				const TVector2 previous = position;
				position = m_oPath.GetCurrent();
				if (!previous.IsEqual(position) && !GetRoadPoint(position))
					m_iCost = static_cast<short>(m_iCost + GetPathCost());
			} while (!m_oPath.Pop());
			setFlag(FLAG_IS_AFFORDABLE, ShowCost(m_iCost));
		}
	}

	ResetAddPos();
	const TVector3& validColour = AConstants::GetVector3Constant(AConstantTypes::DecalColourRoadPointValid);
	const TVector3& invalidColour = AConstants::GetVector3Constant(AConstantTypes::DecalColourRoadPointInvalid);
	if (!(m_uiFlags & FLAG_HAS_START) || m_vStart.IsEqual(m_vEnd))
	{
		if (!(m_uiFlags & FLAG_IS_FREE))
		{
			AddDecal(m_vEnd.x, m_vEnd.y, PATHDIR_POSZ, invalidColour, false);
			return result;
		}
		if (m_oDecals.Count() > 0)
		{
			const PathDecal& first = *m_oDecals.Begin();
			if (first.m_iX == static_cast<int>(m_vEnd.x) && first.m_iZ == static_cast<int>(m_vEnd.y))
			{
				if (first.m_pDecal)
					first.m_pDecal->SetColour(validColour);
				return result;
			}
			DestroyAllPathDecals();
		}
		AddDecal(m_vEnd.x, m_vEnd.y, PATHDIR_POSZ, validColour, false);
		return result;
	}

	if (!(m_uiFlags & FLAG_IS_VALID))
	{
		// A straight line.
		TVector2 step = m_vEnd - m_vStart;
		step.Normalise();
		step.Multiply(static_cast<float>(CELL_SIZE));
		TVector2 position = m_vStart;
		while ((std::fabs(-m_vEnd.x + position.x) >= CELL_SIZE || std::fabs(-m_vEnd.y + position.y) >= CELL_SIZE) &&
		       TVector2::DistanceSq(m_vStart, position) < MAX_LINE_LENGTH_SQ)
		{
			AddDecal(position.x, position.y, PATHDIR_POSZ, invalidColour, false);
			position.Add(step);
		}
		return result;
	}

	// For a place outside the park, in the same cell as the start after all, the original draws the last way, or
	// crashes.
	if (!hasPath)
		return result;
	m_oPath.Reset();
	const TVector3 colour = m_uiFlags & FLAG_IS_AFFORDABLE ? validColour : invalidColour;
	PATHDIR direction = PATHDIR_POSZ;
	TVector2 previous;
	bool isFirst = true;
	do
	{
		const TVector2 position = m_oPath.GetCurrent();
		if (!isFirst)
		{
			const TVector2 way = position - previous;
			if (way.x > 0.5f)
				direction = PATHDIR_POSX;
			else if (way.x < -0.5f)
				direction = PATHDIR_NEGX;
			else if (way.y > 0.5f)
				direction = PATHDIR_POSZ;
			else if (way.y < -0.5f)
				direction = PATHDIR_NEGZ;
		}
		isFirst = false;
		AddDecal(position.x, position.y, direction, colour, true);
		previous = position;
	} while (!m_oPath.Pop());
	return result;
}

void APathLayingState::OnInsertion()
{
	AGameState::OnInsertion();
	ACameraManager::GetCameraManager()->GetActiveCamera()->GotoMaxHeight();
}

void APathLayingState::OnActivate()
{
	AScrollingState::OnActivate();
	LockToCenter(GetFocalPoint(), CAMERA_RADIUS);
	const bool isFirstRoad = AParkManager::GetRoadNetwork()->GetRoadCount() == 0;
	if (isFirstRoad)
		m_bIsFirstRoad = true;
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK,
	                                 isFirstRoad ? AGUICommands::COMMAND_NONE : AGUICommands::COMMAND_DELETE,
	                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_PLACE_NEW);
	GetHUDState().SetHUD(HUD_COMPONENTS);
	ShowCost(0);
}

void APathLayingState::OnDeactivate()
{
	DestroyAllPathDecals();
	AScrollingState::OnDeactivate();
	AParkManager::GetPlayerInfo()->ClearMoneyPreview();
}

void APathLayingState::Render()
{
	ARootState::Render();
}

void APathLayingState::DestroyAllPathDecals()
{
	while (!m_oDecals.IsEmpty())
	{
		PathDecal* decal = m_oDecals.Begin();
		jpog::DestroyDecal(decal->m_pDecal);
		decal->m_pDecal = nullptr;
		decal->m_iX = static_cast<short>(std::numeric_limits<int>::max());
		decal->m_iZ = static_cast<short>(std::numeric_limits<int>::max());
		m_oDecals.Remove(decal);
		m_oFreeDecals.InsertTail(decal);
	}
	ResetAddPos();
}

void APathLayingState::AddDecal(float x, float z, PATHDIR direction, const TVector3& colour, bool)
{
	ATerrainSelection::eUIRot rotation = ATerrainSelection::UIROT_0;
	if (direction == PATHDIR_NEGZ)
		rotation = ATerrainSelection::UIROT_2;
	else if (direction == PATHDIR_NEGX)
		rotation = ATerrainSelection::UIROT_1;
	else if (direction == PATHDIR_POSX)
		rotation = ATerrainSelection::UIROT_3;
	AParkManager::GetTerrainSelection()->AddUIFootPrint(static_cast<int>(x), static_cast<int>(z), rotation, 2.0f,
	                                                    colour, jpog::GetGameMaterial(MATERIAL_ROAD_POINT));
}

// Nothing uses it.
void APathLayingState::DrawCosts(int amount)
{
	m_oPath.Reset();
	do
	{
		const TVector2 position = m_oPath.GetCurrent();
		const float height = -AParkManager::GetTerrain()->GetHeightField()->GetHeight(position.x, position.y);
		AParkManager::GetPlayerInfo()->AddMoneyChange(TVector3(position.x, -COST_HEIGHT + height, position.y), -amount,
		                                              false);
	} while (!m_oPath.Pop());
}

void APathLayingState::ResetAddPos()
{
	m_pAddPosition = m_oDecals.Begin();
}
