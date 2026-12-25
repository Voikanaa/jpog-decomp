#include "game/ADemolishState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AFloraPlacementState.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARoadIntersection.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ARootStateController.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/ATacMapState.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/ATreeManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitSelection.h"
#include "game/AWallBlockPath.h"
#include "game/AWallManager.h"
#include "game/AWallUnitNode.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainDecal.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(ADemolishState)
JPOG_DEFINE_CLASS_COMMON(ADemolishState, AScrollingState)

Toshi::TListener<ADemolishState, AMessagePopupState, AMessagePopupState::ResponseEvent>
    ADemolishState::sm_oPopupListener;

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x5704B);
constexpr int CELL_SIZE = 8;
constexpr unsigned int MATERIAL_CURSOR = 0xF;
constexpr float REFUND = 0.5f;
constexpr float REFUND_HEIGHT = 2.0f; // of the text above the ground
constexpr float DAMAGE = 0.1f;
constexpr auto SELECTION_TYPE = static_cast<AUnitSelection::UnitSelectionType>(2);
constexpr auto NO_SELECTION = static_cast<AUnitSelection::UnitSelectionType>(0);

enum Sound : int
{
	SOUND_DESTROYED = 5,
	SOUND_ROAD_REMOVED = 0xA,
	SOUND_BLOCKED = 0xB
};

enum Text : int
{
	TEXT_HEADING = 0x1061,
	TEXT_QUESTION = 0x1062
};

void PlaySound(Sound sound)
{
	ASoundManager::GetInstance()->PlaySound(sound);
}

TPCString GetString(const char* text)
{
	return Toshi::TSystem::GetCStringPool()->Get(text);
}

int GetMiddle(int cell)
{
	return cell * CELL_SIZE + CELL_SIZE / 2;
}

bool IsTree(unsigned int content)
{
	return content == ASimJPTerrain::s_uiPaleoTree || content == ASimJPTerrain::s_uiModernTree;
}

bool IsBuilding(unsigned int content)
{
	return content == ASimJPTerrain::s_uiBuilding || content == ASimJPTerrain::s_uiFreeBuilding ||
	       content >= ASimJPTerrain::s_uiFreeBuildingHighRectBL;
}

bool IsNothing(unsigned int content)
{
	return content == ASimJPTerrain::s_uiWater || content == 0;
}

void Select(AUnitBuilding* building)
{
	AUnitSelection& selection = *AParkManager::GetUnitSelection();
	selection.SetSelectedUnit(building);
	selection.SetSelectionType(SELECTION_TYPE);
	selection.SetSelectionColour(AUnitSelection::COLOUR_RED);
}

void SelectNothing()
{
	AParkManager::GetUnitSelection()->SetSelectedUnit(nullptr);
	AParkManager::GetUnitSelection()->SetSelectionType(NO_SELECTION);
}

// A place at least 4 away from the edge.
int KeepInside(int position, int size)
{
	return position < 4 ? 4 : position < size - 4 ? position : size - 5;
}

void Refund(TVector3 position, int amount)
{
	APlayerInfo& player = *AParkManager::GetPlayerInfo();
	position.y = -REFUND_HEIGHT + position.y;
	player.AddMoneyChange(position, amount, false);
	player.HaveCost(-amount, APlayerInfo::MONEY_BUILDING);
}

AMessagePopupState* CreateQuestion(AUnitBuilding& building)
{
	const TLString heading = ALocale::FormatTags(TEXT_HEADING, PPropertyValue(building.GetScreenName()));
	const TLString question = ALocale::FormatTags(TEXT_QUESTION, PPropertyValue(building.GetScreenName()));
	return new AMessagePopupState(heading, question, true, AGUICommands::COMMAND_YES, AGUICommands::COMMAND_NO,
	                              AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, 60.0f);
}

} // namespace

// It needs to know what to remove.
TObject* TSTDCALL ADemolishState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL ADemolishState::CreateObjectInPlace(void*)
{
	return nullptr;
}

ADemolishState::ADemolishState(unsigned int types, bool raisesCamera)
    : m_uiTypes(types), m_iFieldSizeX(static_cast<int>(AParkManager::GetTerrain()->GetHeightField()->GetFieldSizeX())),
      m_iFieldSizeZ(static_cast<int>(AParkManager::GetTerrain()->GetHeightField()->GetFieldSizeZ())),
      m_iWallBlockSize(static_cast<int>(AWallBlockPath::sm_uiWallBlockSize)),
      m_iNumWalls(static_cast<int>(AWallBlockPath::sm_uiWallBlockSize / CELL_SIZE)), m_pBuilding(nullptr),
      m_aWallTypes{GetString("wt1pst"), GetString("wt2pst"), GetString("wt3pst")}, m_sWallTraits(GetString("Traits")),
      m_sBuildCost(GetString("BuildCost")), m_sTraits(GetString("Traits"))
{
	if (raisesCamera)
		ACameraManager::GetCameraManager()->GetActiveCamera()->GotoMaxHeight();
}

ADemolishState::~ADemolishState() = default;

bool ADemolishState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	using Toshi::TInputInterface;

	const int doodad = event->GetDoodad();
	const bool isPlace = IsInput(doodad, AGUICommands::COMMAND_PLACE);
	const bool isUsed = isPlace && !IsInput(doodad, AGUICommands::COMMAND_START);
	if (event->GetEventType() == TInputInterface::EVENT_BUTTON_DOWN)
	{
		if (!(m_uiTypes & DAMAGE_BUILDINGS))
		{
			if (isUsed)
			{
				DestroySelection(false);
				event->GetSource()->StartRepeat(doodad, 1.0f, 0.0f);
				m_bCanRepeat = false;
				return true;
			}
		}
		else if (IsBuilding(m_uiContent) && (isPlace || IsInput(doodad, AGUICommands::COMMAND_REPAIR)))
		{
			if (AUnit* unit = AParkManager::GetUnitSelection()->GetSelectedUnit())
			{
				const int health = static_cast<AUnitBuilding*>(unit)->GetCommonBuildingComponent()->GetMaxHealth();
				const float amount = static_cast<float>(health) * DAMAGE;
				if (isPlace)
					unit->HurtUnit(amount, static_cast<AUnit::UnitHurtType>(0), nullptr);
				else
					unit->HealUnit(amount, static_cast<AUnit::UnitHealType>(0), nullptr);
			}
			return true;
		}
	}
	else if (event->GetEventType() == TInputInterface::EVENT_BUTTON_REPEAT && isUsed)
	{
		if (m_bCanRepeat)
			DestroySelection(true);
		m_bCanRepeat = false;
		return true;
	}
	return AScrollingState::ProcessInput(event, map);
}

bool ADemolishState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_MENU)
	{
		RemoveSelf();
		return true;
	}
	if (command == AGUICommands::COMMAND_TAC_MAP_ACTIVATE)
	{
		TransferControl(new ATacMapState);
		return true;
	}
	return AGameState::ProcessCommand(command, widget);
}

bool ADemolishState::OnUpdate(float deltaTime)
{
	AScrollingState::OnUpdate(deltaTime);
	const TVector3& target = jpog::GetTarget()->GetTargettedTerrain();
	const int targetX = std::clamp(TMath::RoundToInt(target.x), 0, m_iFieldSizeX - 1);
	const int targetZ = std::clamp(TMath::RoundToInt(target.z), 0, m_iFieldSizeZ - 1);
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	AParkManager::GetTerrainSelection()->AddUIFootPrint(
	    KeepInside(targetX, static_cast<int>(terrain.GetHeightField()->GetFieldSizeX())),
	    KeepInside(targetZ, static_cast<int>(terrain.GetHeightField()->GetFieldSizeZ())), ATerrainSelection::UIROT_0,
	    4.0f, ATerrainSelection::sm_vInvalidCol, jpog::GetGameMaterial(MATERIAL_CURSOR));

	m_iTargetX = targetX >> ASimJPTerrain::s_uiTerrainUIShift;
	m_iTargetZ = targetZ >> ASimJPTerrain::s_uiTerrainUIShift;
	m_bCanRepeat = true;

	// The cell itself, or the first one next to it with something. The last one counts even without.
	static constexpr int PLACES[][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, 1}, {0, -1}, {-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
	unsigned int content = 0;
	int x = 0;
	int z = 0;
	for (const auto& place : PLACES)
	{
		const unsigned int left = static_cast<unsigned int>((m_iTargetX + place[0]) * CELL_SIZE);
		const unsigned int top = static_cast<unsigned int>((m_iTargetZ + place[1]) * CELL_SIZE);
		content = terrain.GetUIFlags(left, top);
		x = static_cast<int>(left >> ASimJPTerrain::s_uiTerrainUIShift);
		z = static_cast<int>(top >> ASimJPTerrain::s_uiTerrainUIShift);
		if (content != 0)
			break;
	}
	if (m_uiContent != content || m_iX != x || m_iZ != z || content == ASimJPTerrain::s_uiBuilding)
	{
		DeinitializeSelection();
		m_uiContent = content;
		m_iX = x;
		m_iZ = z;
		InitializeSelection();
	}
	return true;
}

void ADemolishState::OnInsertion()
{
	AGameState::OnInsertion();
	GetHUDState().SetHUD(HUD_COMPONENTS);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK,
	                                 m_uiTypes & DAMAGE_BUILDINGS ? AGUICommands::COMMAND_REPAIR
	                                                              : AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_NONE);
}

void ADemolishState::OnRemoval()
{
	DeinitializeSelection();
	AParkManager::GetTerrainSelection()->Activate(false);
	AGameState::OnRemoval();
	Toshi::TTerrainDecal::ClearPolyFreeList();
	AParkManager::GetSafariNetworkManager()->RefreshTerrainFlags();
}

void ADemolishState::OnActivate()
{
	AScrollingState::OnActivate();
}

void ADemolishState::OnDeactivate()
{
	AScrollingState::OnDeactivate();
}

bool TSTDCALL ADemolishState::OnDemolishBuilding(ADemolishState* state, AMessagePopupState*,
                                                 AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand == AGUICommands::COMMAND_YES)
	{
		state->DemolishBuildingRefund(state->m_pBuilding);
		AUnitManager::GetUnitManager()->DestroyUnit(state->m_pBuilding);
		PlaySound(SOUND_DESTROYED);
		state->DeinitializeSelection();
	}
	state->m_pBuilding = nullptr;
	return false;
}

bool TSTDCALL ADemolishState::OnDemolishWallAddon(ADemolishState* state, AMessagePopupState*,
                                                  AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand == AGUICommands::COMMAND_YES)
	{
		state->DestroySelectedWallRegion();
		state->DeinitializeSelection();
	}
	state->m_pBuilding = nullptr;
	return false;
}

void ADemolishState::DemolishBuildingRefund(AUnitBuilding* building)
{
	int cost = 0;
	building->GetTypeInfo()->GetUnitAttribute(cost, m_sBuildCost, m_sTraits);
	const float health = building->GetCommonBuildingComponent()->GetHealthRatio();
	TVector3 position;
	building->GetSteer().GetPosition(position);
	Refund(position, static_cast<int>(static_cast<float>(cost) * REFUND * health));
}

void ADemolishState::DemolishWallRefund(AWallUnitNode* wall)
{
	const int size = std::min(wall->GetType() / WALLTYPE_COUNT_PER_SIZE, 2);
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitFactory()->GetUnitType(m_aWallTypes[size]);
	int cost = 0;
	type->GetUnitAttribute(cost, m_sBuildCost, m_sWallTraits);
	Refund(wall->GetPosition(), static_cast<int>(wall->GetHealthRatio() * (static_cast<float>(cost) * REFUND)));
}

void ADemolishState::InitializeSelection()
{
	if (IsNothing(m_uiContent))
		return;
	AUnit* unit = jpog::GetTarget()->GetTargettedUnit(nullptr, nullptr, nullptr);
	if (m_uiContent == ASimJPTerrain::s_uiRoad && (m_uiTypes & DEMOLISH_ROADS))
	{
		m_pRoadPoint = ARoadNetwork::GetRoadNetwork()->GetRoadPoint(GetMiddle(m_iX), GetMiddle(m_iZ));
		if (!m_pRoadPoint)
			return; // the original doesn't check that
		// A road in front of a building stands for the building.
		ARoadIntersection* intersection = m_pRoadPoint->m_pIntersection;
		if (intersection && intersection->GetNumBuildings() > 0)
		{
			for (int i = 0; i < 4; ++i)
			{
				AUnitBuilding* building = intersection->GetBuilding(i);
				if (!building)
					continue;
				m_uiContent = ASimJPTerrain::s_uiBuilding;
				if (building->m_bIsOnFence)
				{
					const TVector3 position = building->GetSteer().GetPosition();
					m_iX = static_cast<int>(position.x) >> 3;
					m_iZ = static_cast<int>(position.z) >> 3;
					InitializeSelection();
					return;
				}
				Select(building);
				building->SetLightingNode(jpog::GetSceneLights(jpog::LIGHTS_INVALID));
				return;
			}
		}
		m_pRoadPoint->SetSelectionInvalid();
		return;
	}
	if ((m_uiTypes & DEMOLISH_TREES) && IsTree(m_uiContent))
	{
		AParkManager::GetTreeManager()->SetInvalidColour(GetMiddle(m_iX), GetMiddle(m_iZ));
		return;
	}

	bool isOnFence = false;
	if (IsBuilding(m_uiContent) && (m_uiTypes & DEMOLISH_BUILDINGS) && unit && unit->IsBuilding())
	{
		AUnitBuilding* building = static_cast<AUnitBuilding*>(unit);
		if (!building->m_bIsOnFence || (m_uiTypes & DAMAGE_BUILDINGS))
		{
			Select(building);
			if (!(m_uiTypes & DAMAGE_BUILDINGS))
				building->SetLightingNode(jpog::GetSceneLights(jpog::LIGHTS_INVALID));
			return;
		}
		isOnFence = true;
	}
	if (!isOnFence && !(m_uiContent == ASimJPTerrain::s_uiFence && (m_uiTypes & DEMOLISH_FENCES)))
		return;
	m_uiContent = ASimJPTerrain::s_uiFence;
	GetSelectedWallRegion();
	const bool hasAddon = HasSelectedWallAddon();
	for (int i = 0; i < m_iNumWalls; ++i)
		if (!hasAddon || (m_apWalls[i] && m_apWalls[i]->IsAddon()))
			AParkManager::GetWallManager()->SetSelectedWall(m_apWalls[i], i);
}

void ADemolishState::DeinitializeSelection()
{
	if (IsNothing(m_uiContent))
		return;
	if (m_uiContent == ASimJPTerrain::s_uiRoad)
	{
		if (m_pRoadPoint)
		{
			m_pRoadPoint->SetSelectionNone();
			m_pRoadPoint = nullptr;
		}
	}
	else if (IsTree(m_uiContent))
	{
		AParkManager::GetTreeManager()->ResetInvalidColour();
	}
	else if (IsBuilding(m_uiContent))
	{
		AUnit* unit = AParkManager::GetUnitSelection()->GetSelectedUnit();
		if (unit && unit->IsBuilding())
			static_cast<AUnitBuilding*>(unit)->SetLightingNode(jpog::GetSceneLights(jpog::LIGHTS_MODELS));
		SelectNothing();
	}
	else if (m_uiContent == ASimJPTerrain::s_uiFence)
	{
		SelectNothing();
		for (int i = 0; i < m_iNumWalls; ++i)
		{
			AParkManager::GetWallManager()->SetSelectedWall(nullptr, i);
			m_apWalls[i] = nullptr;
		}
	}
}

void ADemolishState::DestroySelection(bool isRepeated)
{
	if (IsNothing(m_uiContent))
	{
		if (!isRepeated)
			PlaySound(SOUND_BLOCKED);
		return;
	}

	const unsigned int left = static_cast<unsigned int>(m_iX) << ASimJPTerrain::s_uiTerrainUIShift;
	const unsigned int top = static_cast<unsigned int>(m_iZ) << ASimJPTerrain::s_uiTerrainUIShift;
	if (m_uiContent == ASimJPTerrain::s_uiRoad && (m_uiTypes & DEMOLISH_ROADS))
	{
		if (m_pRoadPoint)
			m_pRoadPoint->SetSelectionNone();
		AParkManager::GetParkManager()->ClearUIFlags(left, top, left + 1, top + 1, 0xFFFFFFFF);
		m_pRoadPoint = nullptr;
		PlaySound(SOUND_ROAD_REMOVED);
	}
	else if (IsTree(m_uiContent) && (m_uiTypes & DEMOLISH_TREES))
	{
		AParkManager::GetTreeManager()->ApplyAnimation(left, top, ATreeManager::TREEANIMATION_REMOVE, -1.0f,
		                                               TVector3::VEC_ZERO, TVector3::VEC_POSZ, 0.0f);
		ASteerManager::GetSteerManager()->UpdatePathfinding(left - 4, top - 4, left + 4, top + 4, false);
		AFloraPlacementState::PlayTreeRemovalSound(jpog::GetTarget()->GetTargettedTerrain());
	}
	else if (IsBuilding(m_uiContent) && (m_uiTypes & DEMOLISH_BUILDINGS))
	{
		m_uiContent = ASimJPTerrain::s_uiBuilding;
		AUnit* unit = AParkManager::GetUnitSelection()->GetSelectedUnit();
		if (!unit || !unit->IsA(AUnitBuilding::m_sClass))
		{
			if (!isRepeated)
				PlaySound(SOUND_BLOCKED);
			return;
		}
		AUnitBuilding* building = static_cast<AUnitBuilding*>(unit);
		if (building->m_bIsOnFence)
			return;
		m_pBuilding = building;
		AMessagePopupState* popup = CreateQuestion(*building);
		sm_oPopupListener.Connect(&popup->GetResponseEmitter(), this, &ADemolishState::OnDemolishBuilding, 0);
		jpog::GetRootStateController().GetCurrentGameState().TransferControl(popup);
		return;
	}
	else if (m_uiContent == ASimJPTerrain::s_uiFence && (m_uiTypes & DEMOLISH_FENCES))
	{
		if (!HasValidSelectedWall())
		{
			PlaySound(SOUND_BLOCKED);
			return;
		}
		if (AUnitBuilding* addon = GetSelectedWallAddon())
		{
			m_pBuilding = addon;
			AMessagePopupState* popup = CreateQuestion(*addon);
			sm_oPopupListener.Connect(&popup->GetResponseEmitter(), this, &ADemolishState::OnDemolishWallAddon, 0);
			jpog::GetRootStateController().GetCurrentGameState().TransferControl(popup);
			return;
		}
		DestroySelectedWallRegion();
	}
	DeinitializeSelection();
}

void ADemolishState::GetSelectedWallRegion()
{
	AWallManager& walls = *AParkManager::GetWallManager();
	AWallUnitNode* selected = walls.GetWall(GetMiddle(m_iX), GetMiddle(m_iZ), WALLDIR_POSZ, true);
	if (!selected)
	{
		for (int i = 0; i < m_iNumWalls; ++i)
			m_apWalls[i] = nullptr;
		return;
	}

	const int directionX = std::abs(TMath::RoundToInt(selected->GetFacing().x * 8.0f));
	const int directionZ = std::abs(TMath::RoundToInt(selected->GetFacing().z * 8.0f));
	const int selectedX = TMath::RoundToInt(selected->GetPosition().x);
	const int selectedZ = TMath::RoundToInt(selected->GetPosition().z);
	const auto getFirst = [this](int position) { return (position - 4) / m_iWallBlockSize * m_iWallBlockSize + 8; };
	const int firstX = directionX != 0 ? getFirst(selectedX) : selectedX;
	const int firstZ = directionZ != 0 ? getFirst(selectedZ) : selectedZ;
	const int direction = directionX != 0 ? WALLDIR_POSX : WALLDIR_POSZ;
	for (int i = 0; i < m_iNumWalls; ++i)
	{
		const int x = directionX * i + firstX;
		const int z = directionZ * i + firstZ;
		if (x == selectedX && z == selectedZ)
		{
			m_apWalls[i] = selected;
			continue;
		}
		// At most five others can be at the same place.
		AWallUnitNode* wall = walls.GetWall(x, z, WALLDIR_POSZ, true);
		for (int tries = 0; wall && wall->GetDir() != direction && ((wall->GetDir() + 4) & 7) != direction; ++tries)
		{
			wall = walls.GetNextWall();
			if (tries >= 4)
				wall = nullptr;
		}
		m_apWalls[i] = wall;
	}
}

void ADemolishState::DestroySelectedWallRegion()
{
	AWallManager& walls = *AParkManager::GetWallManager();
	const bool hasAddon = HasSelectedWallAddon();
	int left = std::numeric_limits<int>::max();
	int right = std::numeric_limits<int>::min();
	int top = std::numeric_limits<int>::max();
	int bottom = std::numeric_limits<int>::min();
	for (int i = 0; i < m_iNumWalls; ++i)
	{
		walls.SetSelectedWall(nullptr, i);
		AWallUnitNode* wall = m_apWalls[i];
		m_apWalls[i] = nullptr;
		if (!wall || (hasAddon && !wall->IsAddon()))
			continue;
		if (hasAddon)
			DemolishBuildingRefund(wall->GetAddonUnit());
		else
			DemolishWallRefund(wall);
		const int x = static_cast<int>(wall->GetPosition().x);
		const int z = static_cast<int>(wall->GetPosition().z);
		walls.DestroyWall(wall, true, false);
		left = std::min(left, x);
		right = std::max(right, x);
		top = std::min(top, z);
		bottom = std::max(bottom, z);
	}
	const auto getCell = [](int position) { return position & ~(CELL_SIZE - 1); };
	AParkManager::GetSteerManager()->UpdatePathfinding(getCell(left), getCell(top), getCell(right) + CELL_SIZE,
	                                                   getCell(bottom) + CELL_SIZE, false);
	PlaySound(SOUND_DESTROYED);
}

AUnitBuilding* ADemolishState::GetSelectedWallAddon()
{
	for (int i = 0; i < m_iNumWalls; ++i)
		if (m_apWalls[i] && m_apWalls[i]->IsAddon())
			return m_apWalls[i]->GetAddonUnit();
	return nullptr;
}

bool ADemolishState::HasValidSelectedWall()
{
	for (int i = 0; i < m_iNumWalls; ++i)
		if (m_apWalls[i])
			return true;
	return false;
}

bool ADemolishState::HasSelectedWallAddon()
{
	return GetSelectedWallAddon() != nullptr;
}
