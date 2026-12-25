#include "game/AWallLayingState.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectCreateData.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ADemolishState.h"
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASafariSteer.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ATacMapState.h"
#include "game/ATarget.h"
#include "game/AUnit.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitMaintenanceState.h"
#include "game/AUnitManager.h"
#include "game/AUnitProxy.h"
#include "game/AUnitSelection.h"
#include "game/AUnitStaff.h"
#include "game/AUnitTraits.h"
#include "game/AWallUnitNode.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(AWallLayingState)
JPOG_DEFINE_CLASS_COMMON(AWallLayingState, AScrollingState)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x5704B);
constexpr int CELL_SIZE = 8;
constexpr float SECTION_LENGTH = 8.0f;
constexpr int NUM_POSTS = 34;
constexpr int NUM_SECTIONS = 33;
constexpr unsigned int MAX_UNITS = 10;
constexpr int VEHICLE_PARKED = 3; // ASafariSteer's state
constexpr auto SELECTION_TYPE = static_cast<AUnitSelection::UnitSelectionType>(2);
constexpr auto NO_SELECTION = static_cast<AUnitSelection::UnitSelectionType>(0);
constexpr const char* POST_TYPES[] = {"wt1pst", "wt2pst", "wt3pst"};

enum Sound : int
{
	SOUND_BUILT = 9,
	SOUND_BLOCKED = 0xB,
	SOUND_NO_MONEY = 0x21E
};

enum Text : int
{
	TEXT_FENCE_TESTED = 0x1406,
	TEXT_NO_MONEY = 0x1407,
	TEXT_OBSTRUCTED = 0x1467, // by a unit
	TEXT_TOO_MANY = 0x203C
};

void PlaySound(Sound sound)
{
	ASoundManager::GetInstance()->PlaySound(sound);
}

AWallManager::WALLSIZE GetPostSize(AWallUnitNode& post)
{
	if (post.GetType() < WALLTYPE_COUNT_PER_SIZE)
		return AWallManager::WALLSIZE_SMALL;
	return post.GetType() < 2 * WALLTYPE_COUNT_PER_SIZE ? AWallManager::WALLSIZE_MEDIUM : AWallManager::WALLSIZE_LARGE;
}

bool IsBuildingOrRoad(const TVector3& position)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.z);
	return terrain.IsBuilding(x, z) || terrain.IsRoad(x, z);
}

// Fences of different sizes can't be joined.
bool IsPostOfOtherSize(const TVector3& position, AWallManager::WALLSIZE size)
{
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.z);
	if (!AParkManager::GetTerrain()->IsFence(x, z))
		return false;
	AWallUnitNode* post = AParkManager::GetWallManager()->GetPost(x, z);
	return post && GetPostSize(*post) != size;
}

float KeepInside(float value, float min, float max)
{
	if (!(value < max))
		return max + -1.0f;
	return value < min ? min : value;
}

// The way that one goes along a path from one place to the next, in steps of 1.
TVector3 GetDirection(const TVector3& from, const TVector3& to)
{
	TVector3 direction(to.x - from.x, 0.0f, to.z - from.z);
	direction.Divide(std::max(std::abs(direction.x), std::abs(direction.z)));
	return direction;
}

bool IsNear(const TVector3& a, const TVector3& b)
{
	return std::abs(a.x - b.x) < SECTION_LENGTH && std::abs(a.z - b.z) < SECTION_LENGTH;
}

// `isStart` for the end of the fence, where the original asks for less.
bool IsInTheWay(AUnit& unit, const TVector3& position, const TClass* balloonClass, bool isStart)
{
	if (unit.IsDying() || unit.IsHelicopter() || unit.IsBuilding() || &unit.GetClass() == balloonClass)
		return false;
	if (!isStart)
	{
		if (unit.IsVehicle() && static_cast<ASafariSteer&>(unit.GetSteer()).IsSteerState(VEHICLE_PARKED))
			return false;
		const TClass* dynamicsSteer = TClass::Find("ADynamicsSteer", &ASteer::m_sClass);
		if ((dynamicsSteer && unit.GetSteer().IsA(*dynamicsSteer)) || unit.GetCurrentlyInsideBuilding())
			return false;
	}
	TVector3 place;
	unit.GetSteer().GetPosition(place);
	const float radius = unit.GetTrait(TRAIT_RADIUS);
	return radius + place.x >= -4.0f + position.x && place.x + -radius <= position.x + 4.0f &&
	       radius + place.z >= -4.0f + position.z && -radius + place.z <= 4.0f + position.z;
}

bool IsAnyoneInTheWay(const TVector3& position, const TClass* balloonClass, bool isStart)
{
	unsigned int numUnits = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    position, 4.0f * std::numbers::sqrt2_v<float>, numUnits, false, MAX_UNITS, false, nullptr);
	return std::any_of(units, units + numUnits, [&](const AProxUnit& unit)
	                   { return IsInTheWay(*unit.m_pUnit, position, balloonClass, isStart); });
}

} // namespace

AWallLayingState::ACursorNode::ACursorNode(std::unique_ptr<AAnimatableObject> object) : m_pObject(std::move(object))
{
}

AWallLayingState::ACursorNode::~ACursorNode() = default;

// It needs a size.
TObject* TSTDCALL AWallLayingState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AWallLayingState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AWallLayingState::AWallLayingState(AWallManager::WALLSIZE size, AWallUnitNode* start)
    : m_vStart(TVector3::VEC_ZERO), m_vEnd(TVector3::VEC_ZERO),
      m_auiUnused{std::numeric_limits<unsigned int>::max(), std::numeric_limits<unsigned int>::max()}, m_eSize(size),
      m_vTarget(TVector3::VEC_ZERO)
{
	if (start)
	{
		m_bHasStart = true;
		m_vStart = start->GetPosition();
		m_vEnd = m_vStart;
		m_eSize = GetPostSize(*start);
	}
	AParkManager::GetWallManager()->m_eSize = m_eSize;

	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitFactory()->GetUnitType(
	    Toshi::TSystem::GetCStringPool()->Get(POST_TYPES[m_eSize]));
	if (type)
	{
		m_oName = type->GetScreenName();
		type->GetUnitAttribute(m_iSectionCost, "BuildCost", "Traits");
	}

	AAnimatableObjectCreateData data;
	const auto createCursors = [&data](Cursors& cursors, const char* model, int count)
	{
		data.SetModelName(model);
		for (int i = 0; i < count; ++i)
		{
			auto object = std::make_unique<AAnimatableObject>();
			object->Create(data, jpog::GetSceneLights(jpog::LIGHTS_VALID));
			object->SetVisible(false);
			object->SetRender(false, false);
			object->SetUpdateModel(false);
			cursors.InsertHead(new ACursorNode(std::move(object)));
		}
	};
	createCursors(m_oFreePosts, "Data/Models/curpost", NUM_POSTS);
	createCursors(m_oFreeSections, "Data/Models/cursec90", NUM_SECTIONS);
}

AWallLayingState::~AWallLayingState()
{
	m_oFreePosts.TakeAll(m_oPosts);
	m_oFreeSections.TakeAll(m_oSections);
	m_oFreeDiagonalSections.TakeAll(m_oDiagonalSections);
	for (Cursors* cursors : {&m_oFreePosts, &m_oFreeSections, &m_oFreeDiagonalSections})
	{
		for (ACursorNode* cursor = cursors->Begin(); cursor != cursors->End(); cursor = cursor->Next())
		{
			cursor->m_pObject->SetVisible(false);
			cursor->m_pObject->SetRender(false, false);
		}
		cursors->DeleteAll();
	}
}

bool AWallLayingState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	AWallManager& walls = *AParkManager::GetWallManager();
	const auto showBlocked = [this](Text text)
	{
		GetHUDState().SetHintMessage(Toshi::TSystem::GetLocale()->Get(text), 0.0f);
		PlaySound(SOUND_BLOCKED);
	};
	switch (command)
	{
	case AGUICommands::COMMAND_TAC_MAP_ACTIVATE:
		TransferControl(new ATacMapState);
		return true;
	case AGUICommands::COMMAND_MENU:
		RemoveSelf();
		return true;
	case AGUICommands::COMMAND_TEST_FENCE:
		if (m_pWall)
		{
			if (AWallUnitNode* post = walls.GetPost(m_iCellX, m_iCellZ))
			{
				walls.FindWeakestWall(post, false);
				GetHUDState().SetHintMessage(Toshi::TSystem::GetLocale()->Get(TEXT_FENCE_TESTED), 0.0f);
				HideCursors();
			}
		}
		return true;
	case AGUICommands::COMMAND_MAINTENANCE:
		if (m_pWall)
		{
			TransferControl(new AUnitMaintenanceState(nullptr));
			HideCursors();
		}
		return true;
	case AGUICommands::COMMAND_PLACE_NEW:
		m_bHasStart = false;
		HideCursors();
		return true;
	case AGUICommands::COMMAND_DELETE:
		m_bHasMoved = true;
		GetStartPoint();
		m_bHasStart = false;
		HideCursors();
		TransferControl(new ADemolishState(ADemolishState::DEMOLISH_FENCES, false));
		return true;
	case AGUICommands::COMMAND_PLACE:
		break;
	default:
		return AGameState::ProcessCommand(command, widget);
	}

	if (!m_bHasStart)
	{
		if (IsBuildingOrRoad(m_vStart))
			return true;
		if (IsPostOfOtherSize(m_vStart, m_eSize))
		{
			PlaySound(SOUND_BLOCKED);
			return true;
		}
		GetStartPoint();
		m_vEnd = m_vStart;
		m_bHasStart = true;
		return true;
	}
	if (!m_bIsAffordable)
	{
		showBlocked(TEXT_NO_MONEY);
		PlaySound(SOUND_NO_MONEY);
		return true;
	}
	if (m_bTooMany)
	{
		showBlocked(TEXT_TOO_MANY);
		return true;
	}
	if (m_bIsObstructed)
	{
		showBlocked(TEXT_OBSTRUCTED);
		return true;
	}
	CalcCosts(true);
	if (!walls.CreateWall(m_eSize, m_vStart, m_vEnd, m_fMaxLengthScale))
	{
		PlaySound(SOUND_BLOCKED);
		return true;
	}
	AParkManager::GetPlayerInfo()->HaveCost(m_iCost, APlayerInfo::MONEY_BUILDING);
	TVector2 end(m_vEnd.x, m_vEnd.z);
	ABlockPath::MakePositionValid(end, AWallBlockPath::sm_uiWallBlockSize);
	m_vStart.x = end.x;
	m_vStart.z = end.y;
	PlaySound(SOUND_BUILT);
	HideCursors();
	if (m_bIsFirstFence)
	{
		m_bIsFirstFence = false;
		GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_DELETE,
		                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_PLACE_NEW);
	}
	return true;
}

bool AWallLayingState::OnUpdate(float deltaTime)
{
	GetCurSelectedWallNode();
	if (!m_bHasMoved)
	{
		if (m_fTimeToCheck + -deltaTime >= 0.0f)
		{
			m_fTimeToCheck = m_fTimeToCheck + -deltaTime;
			return AScrollingState::OnUpdate(deltaTime);
		}
		m_fTimeToCheck = m_fCheckInterval;
		UpdateStatus();
		ReCheckUnitObstructions();
		return AScrollingState::OnUpdate(deltaTime);
	}

	if (m_bHasStart)
	{
		m_vEnd = jpog::GetTarget()->GetTargettedTerrain();
		const TVector2& min = m_oPath.GetMinPos();
		const TVector2& max = m_oPath.GetMaxPos();
		m_vEnd.x = KeepInside(m_vEnd.x, min.x, max.x);
		m_vEnd.z = KeepInside(m_vEnd.z, min.y, max.y);
		m_bIsValid =
		    m_oPath.Initialise(TVector2(m_vStart.x, m_vStart.z), TVector2(m_vEnd.x, m_vEnd.z), m_fMaxLengthScale);
	}
	else
	{
		GetStartPoint();
	}
	m_oPath.Reset();
	HideCursors();

	// Without a free one it does nothing.
	const auto show =
	    [](Cursors& free, Cursors& used, const TVector3& position, const TVector3& facing, Toshi::TResource* lights)
	{
		if (free.IsEmpty())
			return;
		ACursorNode* cursor = free.Begin();
		free.Remove(cursor);
		AAnimatableObject& object = *cursor->m_pObject;
		object.SetVisible(true);
		object.SetRender(true, true);
		object.SetTranslateDirect(position);
		object.SetFacingDirect(facing);
		object.GetModelInstance()->GetSequence()->GetTransformObject()->SetParent(lights);
		used.InsertHead(cursor);
	};
	Toshi::TResource* invalidLights = jpog::GetSceneLights(jpog::LIGHTS_INVALID);
	Toshi::TResource* validLights = jpog::GetSceneLights(jpog::LIGHTS_VALID);

	if (!m_bHasStart)
	{
		jpog::PutOnGround(m_vStart);
		const bool isBlocked = IsBuildingOrRoad(m_vStart) || IsPostOfOtherSize(m_vStart, m_eSize);
		show(m_oFreePosts, m_oPosts, m_vStart, TVector3::VEC_POSX, isBlocked ? invalidLights : validLights);
	}
	else if (!m_bIsValid)
	{
		// Posts in a straight line.
		TVector3 step = m_vEnd - m_vStart;
		step.Normalise();
		step.Multiply(SECTION_LENGTH);
		step.y = 0.0f;
		TVector3 position = m_vStart;
		if (IsNear(position, m_vEnd))
		{
			jpog::PutOnGround(position);
			show(m_oFreePosts, m_oPosts, position, TVector3::VEC_POSX, invalidLights);
		}
		while (!IsNear(position, m_vEnd) && !m_oFreePosts.IsEmpty())
		{
			jpog::PutOnGround(position);
			show(m_oFreePosts, m_oPosts, position, TVector3::VEC_POSX, invalidLights);
			position.Add(step);
		}
	}
	else
	{
		// From the end to the start.
		Toshi::TResource* lights = m_bIsAffordable ? validLights : invalidLights;
		TVector3 previous;
		bool isFirst = true;
		do
		{
			TVector3 position(m_oPath.GetCurrent().x, 0.0f, m_oPath.GetCurrent().y);
			jpog::PutOnGround(position);
			const TVector3 place = position;
			if (isFirst)
			{
				show(m_oFreePosts, m_oPosts, position, TVector3::VEC_POSX, lights);
				isFirst = false;
			}
			else
			{
				TVector3 step = GetDirection(position, previous);
				TVector3 facing = step;
				facing.Normalise();
				const bool isDiagonal =
				    std::abs(step.x) > TMath::FLOATEPSILON && std::abs(step.z) > TMath::FLOATEPSILON;
				step.Multiply(SECTION_LENGTH * 0.5f);
				for (unsigned int i = 0; i < ABlockPath::BlockSize(); i += CELL_SIZE)
				{
					show(m_oFreePosts, m_oPosts, position, TVector3::VEC_POSX, lights);
					position.Add(step);
					// The original turns it for each section, not only once.
					facing.RotateX(TMath::HALF_PI);
					show(isDiagonal ? m_oFreeDiagonalSections : m_oFreeSections,
					     isDiagonal ? m_oDiagonalSections : m_oSections, position, facing, lights);
					position.Add(step);
					jpog::PutOnGround(position);
				}
			}
			previous = place;
		} while (!m_oPath.Pop());
	}

	m_fTimeToCheck = m_fCheckInterval;
	UpdateStatus();
	ReCheckUnitObstructions();
	return AScrollingState::OnUpdate(deltaTime);
}

void AWallLayingState::OnInsertion()
{
	AGameState::OnInsertion();
	GetHUDState().SetHUD(HUD_COMPONENTS);
	ACameraManager::GetCameraManager()->GetActiveCamera()->GotoMaxHeight();
	AParkManager::GetSafariNetworkManager()->RefreshTerrainFlags();
}

void AWallLayingState::OnRemoval()
{
	AGameState::OnRemoval();
}

void AWallLayingState::OnActivate()
{
	AScrollingState::OnActivate();
	m_bHasMoved = true;
	m_iCellX = -1;
	m_iCellZ = -1;
	m_bIsFirstFence = m_bIsFirstFence || AParkManager::GetWallManager()->GetWallCount() == 0;
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK,
	                                 AParkManager::GetWallManager()->GetWallCount() == 0 ? AGUICommands::COMMAND_NONE
	                                                                                     : AGUICommands::COMMAND_DELETE,
	                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_PLACE_NEW);
	AParkManager::GetPlayerInfo()->SetMoneyPreview(0, APlayerInfo::MONEY_BUILDING, m_oName);
}

void AWallLayingState::OnDeactivate()
{
	AScrollingState::OnDeactivate();
	AParkManager::GetPlayerInfo()->ClearMoneyPreview();
}

void AWallLayingState::Render()
{
}

void AWallLayingState::HideCursors()
{
	for (Cursors* cursors : {&m_oPosts, &m_oSections, &m_oDiagonalSections})
	{
		for (ACursorNode* cursor = cursors->Begin(); cursor != cursors->End(); cursor = cursor->Next())
		{
			cursor->m_pObject->SetVisible(false);
			cursor->m_pObject->SetRender(false, true);
		}
	}
	m_oFreePosts.TakeAll(m_oPosts);
	m_oFreeSections.TakeAll(m_oSections);
	m_oFreeDiagonalSections.TakeAll(m_oDiagonalSections);
}

void AWallLayingState::DestroyWall()
{
	GetCurSelectedWallNode();
	if (!m_pWall)
		return;
	AParkManager::GetWallManager()->DestroyWall(m_pWall, true, false);
	m_pWall = nullptr;
}

void AWallLayingState::GetCurSelectedWallNode()
{
	m_vTarget = jpog::GetTarget()->GetTargettedTerrain();
	const int x = (static_cast<int>(m_vTarget.x) & ~(CELL_SIZE - 1)) + CELL_SIZE / 2;
	const int z = (static_cast<int>(m_vTarget.z) & ~(CELL_SIZE - 1)) + CELL_SIZE / 2;
	const Toshi::THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	if (x >= static_cast<int>(field.GetFieldSizeX()) || z >= static_cast<int>(field.GetFieldSizeZ()) ||
	    (x == m_iCellX && z == m_iCellZ))
	{
		m_bHasMoved = false;
		return;
	}
	m_bHasMoved = true;
	m_iCellX = x;
	m_iCellZ = z;

	const AWallManager& walls = *AParkManager::GetWallManager();
	m_pWall = nullptr;
	const int offsets[][2] = {{2, 0}, {2, 2}, {0, 2}, {-2, 2}};
	for (const auto& offset : offsets)
	{
		m_pWall = walls.GetWall(x + offset[0], z + offset[1], WALLDIR_POSZ, true);
		if (m_pWall)
			break;
	}
	AParkManager::GetUnitSelection()->SetSelectionType(m_pWall && !m_bHasStart ? SELECTION_TYPE : NO_SELECTION);
}

void AWallLayingState::GetStartPoint()
{
	m_vStart = jpog::GetTarget()->GetTargettedTerrain();
	const TVector2& min = m_oPath.GetMinPos();
	const TVector2& max = m_oPath.GetMaxPos();
	const float x = KeepInside(m_vStart.x, min.x, max.x);
	const float z = KeepInside(m_vStart.z, min.y, max.y);
	TVector2 start(x + -static_cast<float>(static_cast<int>(x) & (CELL_SIZE - 1)),
	               z + -static_cast<float>(static_cast<int>(z) & (CELL_SIZE - 1)));
	ABlockPath::MakePositionValid(start, AWallBlockPath::sm_uiWallBlockSize);
	m_vStart.x = start.x;
	m_vStart.z = start.y;
}

void AWallLayingState::UpdateStatus()
{
	APlayerInfo& player = *AParkManager::GetPlayerInfo();
	if (!m_bIsValid)
	{
		m_iCost = 0;
		m_bIsAffordable = true;
		m_bTooMany = false;
		player.SetMoneyPreview(0, APlayerInfo::MONEY_BUILDING, m_oName);
		return;
	}
	CalcCosts(false);
	m_bIsAffordable = player.SetMoneyPreview(m_iCost, APlayerInfo::MONEY_BUILDING, m_oName);
	AWallManager& walls = *AParkManager::GetWallManager();
	m_bTooMany = walls.GetWallCount() + m_iNumSections > walls.GetNumWallsAllowed();
}

void AWallLayingState::ReCheckUnitObstructions()
{
	m_bIsObstructed = false;
	if (!m_bIsValid)
		return;
	const TClass* balloonClass = TClass::Find("AUnitBalloon", &AUnitStaff::m_sClass);
	m_oPath.Reset();
	TVector3 previous;
	bool isFirst = true;
	do
	{
		TVector3 position(m_oPath.GetCurrent().x, 0.0f, m_oPath.GetCurrent().y);
		const TVector3 place = position;
		if (isFirst)
		{
			m_bIsObstructed = IsAnyoneInTheWay(position, balloonClass, true);
			isFirst = false;
		}
		else
		{
			TVector3 step = GetDirection(position, previous);
			step.Multiply(SECTION_LENGTH);
			for (unsigned int i = 0; i < ABlockPath::BlockSize() && !m_bIsObstructed; i += CELL_SIZE)
			{
				m_bIsObstructed = IsAnyoneInTheWay(position, balloonClass, false);
				position.Add(step);
			}
		}
		previous = place;
	} while (!m_oPath.Pop() && !m_bIsObstructed);

	Toshi::TResource* lights =
	    jpog::GetSceneLights(!m_bIsObstructed && m_bIsAffordable ? jpog::LIGHTS_VALID : jpog::LIGHTS_INVALID);
	SetAllLightingNodes(m_oPosts, lights);
	SetAllLightingNodes(m_oSections, lights);
	SetAllLightingNodes(m_oDiagonalSections, lights);
}

void AWallLayingState::CalcCosts(bool onlyDraw)
{
	if (!m_bIsValid)
		return;
	if (!onlyDraw)
		m_iCost = 0;
	const AWallManager& walls = *AParkManager::GetWallManager();
	m_iNumSections = 0;
	const int numCells = static_cast<int>(AWallBlockPath::sm_uiWallBlockSize >> 3);
	m_oPath.Reset();
	TVector2 from = m_oPath.GetCurrent();
	m_oPath.Pop();
	do
	{
		const TVector2 to = m_oPath.GetCurrent();
		int x = static_cast<int>(from.x);
		int z = static_cast<int>(from.y);
		const int stepX = (static_cast<int>(to.x) - x) / numCells;
		const int stepZ = (static_cast<int>(to.y) - z) / numCells;
		eWallDirEnum ahead = stepZ < 0 ? WALLDIR_NEGZ : WALLDIR_POSZ;
		eWallDirEnum back = stepZ < 0 ? WALLDIR_POSZ : WALLDIR_NEGZ;
		if (stepX != 0)
		{
			ahead = stepX < 0 ? WALLDIR_NEGX : WALLDIR_POSX;
			back = stepX < 0 ? WALLDIR_POSX : WALLDIR_NEGX;
		}
		for (int i = 0; i < numCells; ++i, x += stepX, z += stepZ)
		{
			// Bug of the original: it looks for the first section twice, and never for the last one.
			const AWallUnitNode* post = walls.GetPost(x, z);
			const int exits = post ? post->GetExits() : 0;
			if (exits & 1 << (i == 0 ? ahead : back))
				continue;
			++m_iNumSections;
			if (onlyDraw)
				DrawCost(x, z);
			else
				m_iCost += m_iSectionCost;
		}
		from = to;
	} while (!m_oPath.Pop());
}

void AWallLayingState::DrawCost(int, int)
{
}

void AWallLayingState::SetAllLightingNodes(Toshi::TNodeList<ACursorNode>& cursors, Toshi::TResource* lights)
{
	for (ACursorNode* cursor = cursors.Begin(); cursor != cursors.End(); cursor = cursor->Next())
		cursor->m_pObject->GetModelInstance()->GetSequence()->GetTransformObject()->SetParent(lights);
}

void AWallLayingState::GetCurSelectedAddonNode()
{
}
