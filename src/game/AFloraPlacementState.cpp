#include "game/AFloraPlacementState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ASoundManager.h"
#include "game/ASteerManager.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/ATreeManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AFloraPlacementState, AScrollingState)

bool AFloraPlacementState::sm_TreesPlaced = false;
bool AFloraPlacementState::sm_bPaleo = false;

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x5704B);
constexpr int CELL_SIZE = 8;
constexpr int MAX_SIZE = 3;
constexpr unsigned int MATERIAL_FLORA = 0x10;
constexpr float COST_HEIGHT = 7.0f; // above the ground
constexpr float REPEAT_DELAY = 0.5f;
constexpr float REPEAT_PERIOD = 0.1f;

enum Sound : int
{
	SOUND_BLOCKED = 0xB,
	SOUND_NO_MONEY = 0x21E,
	SOUND_TREE = 0x2DC
};

enum Text : int
{
	TEXT_NO_MONEY = 0x1407,
	TEXT_OBSTRUCTED = 0x1467,
	TEXT_PLACE = 0x2865
};

const Toshi::THeightField& GetHeightField()
{
	return *AParkManager::GetTerrain()->GetHeightField();
}

bool IsTree(unsigned int content)
{
	return content == ASimJPTerrain::s_uiPaleoTree || content == ASimJPTerrain::s_uiModernTree;
}

int GetCost(bool isPaleo)
{
	return AConstants::GetIntConstant(isPaleo ? AConstantTypes::TreePaleoCost : AConstantTypes::TreeModernCost);
}

// Whether a cell of the three by three is used.
bool IsInSize(int size, int column, int row)
{
	if (size == 1)
		return column == 1 && row == 1;
	return size != 2 || (column != 0 && row != 0);
}

// With a bit of chance in how high it sounds.
void PlayTreeSound(const TVector3& position)
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const int channel = sounds.PlaySound3D(SOUND_TREE, position, 1, 1.0f);
	sounds.SetPitch(channel, jpog::GetGameRandom().GetFloat2() * 0.15f + 1.0f);
	sounds.SetPaused(channel, false);
}

} // namespace

AFloraPlacementState::AFloraPlacementState(bool isPaleo)
    : m_vPosition(0.0f, 0.0f), m_oPlaceModern(Toshi::TSystem::GetLocale()->Get(TEXT_PLACE)),
      m_oPlacePaleo(Toshi::TSystem::GetLocale()->Get(TEXT_PLACE))
{
	sm_bPaleo = isPaleo;
	std::fill(std::begin(m_aiDecalsX), std::end(m_aiDecalsX), -1);
	std::fill(std::begin(m_aiDecalsZ), std::end(m_aiDecalsZ), -1);
}

AFloraPlacementState::~AFloraPlacementState() = default;

bool AFloraPlacementState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	using Toshi::TInputInterface;

	if (event->GetEventType() != TInputInterface::EVENT_BUTTON_DOWN &&
	    event->GetEventType() != TInputInterface::EVENT_BUTTON_REPEAT)
		return AScrollingState::ProcessInput(event, map);

	const int doodad = event->GetDoodad();
	const auto place = [&](AGUICommands::eSimJPCommandEnum command)
	{
		PlaceFlora(command);
		event->GetSource()->StartRepeat(doodad, REPEAT_DELAY, REPEAT_PERIOD);
		return true;
	};
	if (IsInput(doodad, AGUICommands::COMMAND_FLORA_TYPE))
	{
		sm_bPaleo = !sm_bPaleo;
		UpdateContextButtons();
	}
	for (const auto command : {AGUICommands::COMMAND_FLORA_PLACE_PALEO, AGUICommands::COMMAND_FLORA_PLACE_MODERN})
		if (IsInput(doodad, command) && !IsInput(doodad, AGUICommands::COMMAND_START))
			return place(command);
	if (IsInput(doodad, AGUICommands::COMMAND_SIZE))
	{
		m_iSize = m_iSize + 1 > MAX_SIZE ? 1 : m_iSize + 1;
		return true;
	}
	if (IsInput(doodad, AGUICommands::COMMAND_NEXT_SELECTION))
	{
		m_iSize = std::min(m_iSize + 1, MAX_SIZE);
		return true;
	}
	if (IsInput(doodad, AGUICommands::COMMAND_PREV_SELECTION))
	{
		m_iSize = std::max(m_iSize - 1, 1);
		return true;
	}
	if (IsInput(doodad, AGUICommands::COMMAND_CLEAR))
		return place(AGUICommands::COMMAND_CLEAR);
	if (IsInput(doodad, AGUICommands::COMMAND_SELECT))
		return place(sm_bPaleo ? AGUICommands::COMMAND_FLORA_PLACE_PALEO : AGUICommands::COMMAND_FLORA_PLACE_MODERN);
	return AScrollingState::ProcessInput(event, map);
}

bool AFloraPlacementState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command != AGUICommands::COMMAND_MENU)
		return AGameState::ProcessCommand(command, widget);
	RemoveSelf();
	return true;
}

bool AFloraPlacementState::OnUpdate(float deltaTime)
{
	AScrollingState::OnUpdate(deltaTime);
	m_vPosition.SetXZFromVector3(jpog::GetTarget()->GetTargettedTerrain());
	UpdateCursor();
	return true;
}

void AFloraPlacementState::OnInsertion()
{
	AGameState::OnInsertion();
	GetHUDState().SetHUD(HUD_COMPONENTS);
	ACameraManager::GetCameraManager()->GetActiveCamera()->GotoMaxHeight();
}

void AFloraPlacementState::OnRemoval()
{
	AGameState::OnRemoval();
}

void AFloraPlacementState::OnActivate()
{
	AScrollingState::OnActivate();
	UpdateContextButtons();
	std::fill(std::begin(m_aiDecalsX), std::end(m_aiDecalsX), -1);
	std::fill(std::begin(m_aiDecalsZ), std::end(m_aiDecalsZ), -1);
	std::fill(std::begin(m_apDecals), std::end(m_apDecals), nullptr);
}

void AFloraPlacementState::OnDeactivate()
{
	AScrollingState::OnDeactivate();
	for (Toshi::TTerrainDecal*& decal : m_apDecals)
	{
		if (decal)
			jpog::DestroyDecal(decal);
		decal = nullptr;
	}
	AParkManager::GetPlayerInfo()->ClearMoneyPreview();
}

void TSTDCALL AFloraPlacementState::ResetPlacedFlag()
{
	sm_TreesPlaced = false;
}

bool TSTDCALL AFloraPlacementState::TreesPlaced()
{
	return sm_TreesPlaced;
}

void TSTDCALL AFloraPlacementState::PlayTreePlacementSound(const TVector3& position)
{
	PlayTreeSound(position);
}

void TSTDCALL AFloraPlacementState::PlayTreeRemovalSound(const TVector3& position)
{
	PlayTreeSound(position);
}

bool AFloraPlacementState::PlaceFlora(AGUICommands::eSimJPCommandEnum command)
{
	const unsigned int sizeX = GetHeightField().GetFieldSizeX();
	const unsigned int sizeZ = GetHeightField().GetFieldSizeZ();
	TMath::Clip(m_vPosition.x, 0.0f, static_cast<float>(sizeX));
	TMath::Clip(m_vPosition.y, 0.0f, static_cast<float>(sizeZ));
	const unsigned int x = static_cast<unsigned int>(static_cast<int>(m_vPosition.x));
	const unsigned int z = static_cast<unsigned int>(static_cast<int>(m_vPosition.y));
	if (x >= sizeX || z >= sizeZ)
		return false;
	const TVector3 position(m_vPosition.x, -GetHeightField().GetHeight(m_vPosition.x, m_vPosition.y), m_vPosition.y);
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const unsigned int content = terrain.GetUIFlags(x, z);
	switch (command)
	{
	case AGUICommands::COMMAND_FLORA_PLACE_PALEO:
		PlaceTrees(x, z, TREETYPE_PALEO);
		return true;
	case AGUICommands::COMMAND_FLORA_PLACE_MODERN:
		PlaceTrees(x, z, TREETYPE_MODERN);
		return true;
	case AGUICommands::COMMAND_CLEAR:
		break;
	default:
		return false;
	}

	if (!IsTree(content))
		return true;
	PlayTreeRemovalSound(position);
	// All nine cells, whatever the size is. Bug of the original: none left of the first 8, nor above, as the places
	// have no sign.
	for (unsigned int treeX = x - CELL_SIZE; treeX <= x + CELL_SIZE; treeX += CELL_SIZE)
		for (unsigned int treeZ = z - CELL_SIZE; treeZ <= z + CELL_SIZE; treeZ += CELL_SIZE)
			if (treeX < sizeX && treeZ < sizeZ && terrain.IsTree(treeX, treeZ))
				AParkManager::GetTreeManager()->RemoveTrees(treeX, treeZ);
	RefreshSteerManager(x, z);
	return true;
}

void AFloraPlacementState::RefreshSteerManager(unsigned int x, unsigned int z)
{
	const auto getFirst = [](unsigned int position)
	{ return std::max(static_cast<int>(position - CELL_SIZE) & ~(CELL_SIZE - 1), 0); };
	const auto getLast = [](unsigned int position, unsigned int size)
	{ return std::min(((position + CELL_SIZE) & ~(CELL_SIZE - 1u)) + CELL_SIZE, size - 1); };
	ASteerManager::GetSteerManager()->UpdatePathfinding(getFirst(x), getFirst(z),
	                                                    getLast(x, GetHeightField().GetFieldSizeX()),
	                                                    getLast(z, GetHeightField().GetFieldSizeZ()), false);
}

bool AFloraPlacementState::PayForTree(int cost)
{
	APlayerInfo& player = *AParkManager::GetPlayerInfo();
	if (cost <= player.GetPlayerMoney())
	{
		player.HaveCost(cost, APlayerInfo::MONEY_BUILDING);
		return true;
	}
	GetHUDState().SetHintMessage(Toshi::TSystem::GetLocale()->Get(TEXT_NO_MONEY), 0.0f);
	ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
	ASoundManager::GetInstance()->PlaySound(SOUND_NO_MONEY);
	return false;
}

void AFloraPlacementState::UpdateCursor()
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int sizeX = static_cast<int>(GetHeightField().GetFieldSizeX());
	const int sizeZ = static_cast<int>(GetHeightField().GetFieldSizeZ());
	const int left = (static_cast<int>(m_vPosition.x) & ~(CELL_SIZE - 1)) - CELL_SIZE;
	const int top = (static_cast<int>(m_vPosition.y) & ~(CELL_SIZE - 1)) - CELL_SIZE;
	const unsigned int sameTree = sm_bPaleo ? ASimJPTerrain::s_uiPaleoTree : ASimJPTerrain::s_uiModernTree;
	Toshi::TMaterial* material = jpog::GetGameMaterial(MATERIAL_FLORA);
	int cost = 0;
	for (int column = 0; column < 3; ++column)
	{
		for (int row = 0; row < 3; ++row)
		{
			const int x = left + column * CELL_SIZE;
			const int z = top + row * CELL_SIZE;
			if (!IsInSize(m_iSize, column, row) || x < 0 || z < 0 || x >= sizeX || z >= sizeZ ||
			    terrain.IsObstructed(x, z))
				continue;
			if (terrain.GetUIFlags(x, z) != sameTree)
				cost += GetCost(sm_bPaleo);
			AParkManager::GetTerrainSelection()->AddUIFootPrint(
			    x + CELL_SIZE / 2, z + CELL_SIZE / 2, ATerrainSelection::UIROT_0, 4.0f,
			    AConstants::GetVector3Constant(AConstantTypes::DecalColourFloraValid), material);
		}
	}
	// The original looks the two texts up only once.
	AParkManager::GetPlayerInfo()->SetMoneyPreview(
	    std::max(cost, 0), APlayerInfo::MONEY_BUILDING,
	    Toshi::TSystem::GetLocale()->Get(sm_bPaleo ? "Menu_ParkManager_PaleoFlora" : "Menu_ParkManager_ModernFlora"));
}

void AFloraPlacementState::PlaceTrees(unsigned int x, unsigned int z, TREETYPE type)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int sizeX = static_cast<int>(GetHeightField().GetFieldSizeX());
	const int sizeZ = static_cast<int>(GetHeightField().GetFieldSizeZ());
	const int cost = GetCost(type == TREETYPE_PALEO);
	const unsigned int sameTree = type == TREETYPE_PALEO ? ASimJPTerrain::s_uiPaleoTree : ASimJPTerrain::s_uiModernTree;
	const bool isSiteB = AMissionController::GetInstance()->IsMissionSiteB(-1);
	const auto getX = [x](int column) { return static_cast<int>(x) + (column - 1) * CELL_SIZE; };
	const auto getZ = [z](int row) { return static_cast<int>(z) + (row - 1) * CELL_SIZE; };

	bool isFree[3][3] = {};
	int count = 0;
	bool isObstructed = true;
	for (int column = 0; column < 3; ++column)
	{
		for (int row = 0; row < 3; ++row)
		{
			const int treeX = getX(column);
			const int treeZ = getZ(row);
			if (!IsInSize(m_iSize, column, row) || treeX < 0 || treeZ < 0 || treeX >= sizeX || treeZ >= sizeZ)
				continue;
			const unsigned int content = terrain.GetUIFlags(treeX, treeZ);
			if (content == ASimJPTerrain::s_uiBuilding || content == ASimJPTerrain::s_uiFreeBuilding ||
			    content == ASimJPTerrain::s_uiFence || content >= ASimJPTerrain::s_uiFreeBuildingHighRectBL ||
			    content == ASimJPTerrain::s_uiRoad || content == ASimJPTerrain::s_uiSafariPoint ||
			    content == ASimJPTerrain::s_uiWater)
				continue;
			isObstructed = false;
			if (content == sameTree)
				continue;
			isFree[column][row] = true;
			++count;
		}
	}
	if (count <= 0)
	{
		if (isObstructed)
		{
			GetHUDState().SetHintMessage(Toshi::TSystem::GetLocale()->Get(TEXT_OBSTRUCTED), 0.0f);
			ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
		}
		return;
	}
	if (!PayForTree(count * cost))
		return;

	for (int column = 0; column < 3; ++column)
	{
		for (int row = 0; row < 3; ++row)
		{
			if (!isFree[column][row])
				continue;
			const int treeX = getX(column);
			const int treeZ = getZ(row);
			sm_TreesPlaced = true;
			AParkManager::GetTreeManager()->PlaceTrees(
			    treeX, treeZ, type == TREETYPE_MODERN ? ATreeManager::TREETYPE_MODERN : ATreeManager::TREETYPE_PALEO);
			if (isSiteB)
				continue; // where nothing costs money
			const float floatX = static_cast<float>(treeX);
			const float floatZ = static_cast<float>(treeZ);
			const float height = -GetHeightField().GetHeight(floatX, floatZ);
			AParkManager::GetPlayerInfo()->AddMoneyChange(TVector3(floatX, -COST_HEIGHT + height, floatZ), -cost,
			                                              false);
		}
	}
	// Bug of the original: the sound's height is that of whatever was in the memory.
	PlayTreePlacementSound(TVector3(static_cast<float>(x), 0.0f, static_cast<float>(z)));
	RefreshSteerManager(x, z);
	GetHUDState().SetHintMessage(TLString(), 0.0f);
}

void AFloraPlacementState::UpdateContextButtons()
{
	const auto command = sm_bPaleo ? AGUICommands::COMMAND_FLORA_PLACE_PALEO : AGUICommands::COMMAND_FLORA_PLACE_MODERN;
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_CANCEL, AGUICommands::COMMAND_CLEAR, command,
	                                 AGUICommands::COMMAND_SIZE);
	GetHUDState().SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_3, command, sm_bPaleo ? m_oPlacePaleo : m_oPlaceModern);
}
