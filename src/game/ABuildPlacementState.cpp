#include "game/ABuildPlacementState.h"

#include "game/ABuildingAnimationSystem.h"
#include "game/ABuildingExit.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ALocale.h"
#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARoadIntersection.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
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
#include "game/AUnitHash.h"
#include "game/AUnitManager.h"
#include "game/AUnitStaff.h"
#include "game/AVibrationManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainDecal.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(ABuildPlacementState)
JPOG_DEFINE_CLASS_COMMON(ABuildPlacementState, AScrollingState)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x5704B);
constexpr float MESSAGE_TIME = 2.0f;
constexpr int SOUND_ROTATE = 6;
constexpr int SOUND_BLOCKED = 0xB;
constexpr int SOUND_PAID = 0xC;
constexpr unsigned int MAX_UNITS = 50; // that can be in the way
constexpr unsigned int PASSABILITY_BLOCKED = 253;
constexpr int TREE_MARGIN = 10;

enum Text : int
{
	TEXT_ROTATE = 0x1400,
	TEXT_SAFARI_POINT = 0x140B, // is in the way
	TEXT_NO_MONEY = 0x1463,
	TEXT_TOO_FAR = 0x1466, // from the linked building
	TEXT_OBSTRUCTED = 0x1467,
	TEXT_NO_ROOM_AT_ROAD = 0x1468
};

enum Material : unsigned int
{
	MATERIAL_CELL = 2,
	MATERIAL_ARROW,
	MATERIAL_ROAD_POINT,
	MATERIAL_SAFARI_POINT
};

unsigned int GetCellSize()
{
	return ASimJPTerrain::s_uiTerrainUIBlockSize;
}

// The first place of a cell.
int FromCell(int cell)
{
	return cell << ASimJPTerrain::s_uiTerrainUIShift;
}

int GetFieldSizeX()
{
	return static_cast<int>(AParkManager::GetTerrain()->GetHeightField()->GetFieldSizeX());
}

int GetFieldSizeZ()
{
	return static_cast<int>(AParkManager::GetTerrain()->GetHeightField()->GetFieldSizeZ());
}

AUnitFactoryUnitType* GetUnitType(const char* name)
{
	AUnitFactory* factory = AUnitManager::GetUnitManager()->GetUnitFactory();
	const TPCString type = Toshi::TSystem::GetCStringPool()->Get(name);
	return factory->GetUnitType(type);
}

unsigned int GetBit(int number)
{
	return 1u << (number & 31); // there are only 32, also for larger buildings
}

// Where `cells` cells begin so that `position` is in the middle, all inside a field of `size`.
int GetFirstCell(float position, int cells, int size)
{
	const int fieldCells = static_cast<int>(static_cast<unsigned int>(size) >> ASimJPTerrain::s_uiTerrainUIShift);
	int first = (TMath::RoundToInt(position) >> ASimJPTerrain::s_uiTerrainUIShift) - (cells >> 1);
	first = std::max(first, 0);
	return first + cells > fieldCells - 1 ? fieldCells - 1 - cells : first;
}

// AUnitFood isn't written yet.
bool IsFood(const AUnit& unit)
{
	const TClass* foodClass = TClass::Find("AUnitFood", &AVisibleUnit::m_sClass);
	return foodClass && unit.IsA(*foodClass);
}

// These have nothing outside the building.
bool IsIgnoredExit(int flags)
{
	return (flags & (ABuildingExit::EXIT_INTERIOR | ABuildingExit::EXIT_SAFARI_REST)) != 0;
}

// An ABuildPlacementState::PointType.
int GetPointType(int flags)
{
	if ((flags & (ABuildingExit::EXIT_SAFARI_START | ABuildingExit::EXIT_SAFARI_END)) != 0)
		return 9;
	const int arrow = (flags & ABuildingExit::EXIT_BLOCKING) != 0 ? 4 : 0;
	if ((flags & ABuildingExit::EXIT_ARROW_UP) != 0)
		return arrow;
	if ((flags & ABuildingExit::EXIT_ARROW_RIGHT) != 0)
		return arrow + 1;
	if ((flags & ABuildingExit::EXIT_ARROW_DOWN) != 0)
		return arrow + 2;
	if ((flags & ABuildingExit::EXIT_ARROW_LEFT) != 0)
		return arrow + 3;
	return 8;
}

} // namespace

const unsigned int ABuildPlacementState::BLOCKFLAGS_ALL_BLOCKED = 0xFFFFFFFF;

ABuildPlacementState::PlacementInfo::PlacementInfo() = default;

ABuildPlacementState::PlacementInfo::~PlacementInfo()
{
	for (int i = 0; i < m_iNumDecals; ++i)
		jpog::DestroyDecal(m_apDecals[i]);
	delete[] m_apDecals;
	delete[] m_pPoints;
}

// It needs a building.
TObject* TSTDCALL ABuildPlacementState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL ABuildPlacementState::CreateObjectInPlace(void*)
{
	return nullptr;
}

ABuildPlacementState::ABuildPlacementState(const char* unitType) : m_pInfo(&m_oInfo)
{
	JPOG_ASSERT_SIZE(PlacementInfo, 0x54);
	m_pInfo->m_sUnitType = unitType;
	m_pBalloonClass = TClass::Find("AUnitBalloon", &AUnitStaff::m_sClass);
}

ABuildPlacementState::~ABuildPlacementState() = default;

bool ABuildPlacementState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_CANCEL:
		if (m_pInfo == &m_oLinkedInfo)
			AParkManager::GetTerrain()->ClearRegion(FromCell(m_oInfo.m_iLeft), FromCell(m_oInfo.m_iTop),
			                                        FromCell(m_oInfo.m_iRight), FromCell(m_oInfo.m_iBottom));
		RemoveSelf();
		return true;
	case AGUICommands::COMMAND_MENU:
		RemoveSelf();
		return true;
	case AGUICommands::COMMAND_TAC_MAP_ACTIVATE:
		TransferControl(new ATacMapState);
		return true;
	case AGUICommands::COMMAND_FACING_ROTATE:
	case AGUICommands::COMMAND_PREV_SELECTION:
		RotateThing(1);
		return true;
	case AGUICommands::COMMAND_NEXT_SELECTION:
		RotateThing(-1);
		return true;
	case AGUICommands::COMMAND_PLACE:
		break;
	default:
		return AGameState::ProcessCommand(command, widget);
	}

	if (m_pInfo->m_uiBlockFlags == 0)
		CalculateBlockFlags();
	if (m_pInfo->m_uiBlockFlags != 0)
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
		return true;
	}
	bool isDone;
	AUnitBuilding* building = PlaceThing(isDone);
	if (building)
	{
		const TVector3 position = building->GetSteer().GetPosition();
		const TVector2& halfSize = building->GetHalfFootPrint();
		const float radius = std::max(halfSize.x, halfSize.y) * 4.0f;
		AVibrationManager::GetVibrationManager()->AddVibration(
		    Toshi::TVector4(position.x, position.y, position.z, 1.0f), 128.0f, 1.0f, radius, radius + radius, 2);
	}
	if (!isDone)
	{
		m_fMessageTime = MESSAGE_TIME;
	}
	else if (building && building->HasPostCreatedGameState())
	{
		building->SwitchToPostCreatedGameState(); // may delete this state
	}
	else if (DoRemoveState())
	{
		RemoveSelf();
	}
	else
	{
		m_pInfo->m_uiBlockFlags = 1; // the new building is there
		m_fMessageTime = MESSAGE_TIME;
	}
	return true;
}

bool ABuildPlacementState::OnUpdate(float deltaTime)
{
	const bool isUsed = AScrollingState::OnUpdate(deltaTime);
	bool isMessageHidden = false;
	bool isRefreshed = false;
	if (m_fMessageTime > 0.0f)
	{
		m_fMessageTime += -deltaTime;
		if (m_fMessageTime > 0.0f)
		{
			GetHUDState().SetHintMessage(TLString(), 0.0f);
			isMessageHidden = true;
		}
		else
		{
			isRefreshed = true;
		}
	}
	const float time = -deltaTime + m_fUpdateTime;
	if (time < 0.0f)
	{
		isRefreshed = true;
		m_fUpdateTime = m_fUpdatePeriod;
	}
	else
	{
		m_fUpdateTime = time;
	}

	const TVector3* target = isUsed || isRefreshed ? &jpog::GetTarget()->GetTargettedTerrain() : nullptr;
	if (target && (isRefreshed || target->x != m_pInfo->m_fLastX || target->z != m_pInfo->m_fLastZ ||
	               m_pInfo->m_iRotation != m_pInfo->m_iLastRotation))
	{
		Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
		const TVector3 position = *target;
		m_oMessage = m_oDefaultMessage;
		bool isBlocked = !DeterminePosition(position);
		if (!isBlocked && m_pInfo == &m_oLinkedInfo && m_oInfo.m_fMaxLinkDistanceSq > TMath::FLOATEPSILON)
		{
			const float x = static_cast<float>(FromCell((m_oInfo.m_iLeft + m_oInfo.m_iRight) / 2)) + -position.x;
			const float z = static_cast<float>(FromCell((m_oInfo.m_iTop + m_oInfo.m_iBottom) / 2)) + -position.z;
			if (x * x + z * z >= m_oInfo.m_fMaxLinkDistanceSq)
			{
				m_oMessage = locale.Get(TEXT_TOO_FAR);
				isBlocked = true;
			}
		}
		if (!AParkManager::GetPlayerInfo()->SetMoneyPreview(m_pInfo->m_iCost, APlayerInfo::MONEY_BUILDING,
		                                                    m_pInfo->m_oScreenName))
		{
			m_oMessage = locale.Get(TEXT_NO_MONEY);
			isBlocked = true;
		}
		if (isBlocked)
			m_pInfo->m_uiBlockFlags = BLOCKFLAGS_ALL_BLOCKED;
		else
			CalculateBlockFlags();
		MakeCursor();
		m_pInfo->m_iLastRotation = m_pInfo->m_iRotation;
		m_pInfo->m_fLastX = position.x;
		m_pInfo->m_fLastZ = position.z;
		m_oShown.bIsValid = true;
		m_oShown.uiBlockFlags = m_pInfo->m_uiBlockFlags;
		m_oShown.iLeft = m_pInfo->m_iLeft;
		m_oShown.iTop = m_pInfo->m_iTop;
		m_oShown.iRight = m_pInfo->m_iRight;
		m_oShown.iBottom = m_pInfo->m_iBottom;
		m_oShown.iWidth = m_pInfo->m_iWidth;
		m_oShown.iDepth = m_pInfo->m_iDepth;
		if (!isMessageHidden)
			GetHUDState().SetHintMessage(m_oMessage, 0.0f);
	}
	RenderUIMeshes();
	return isUsed;
}

void ABuildPlacementState::OnInsertion()
{
	AGameState::OnInsertion();
	ACameraManager::GetCameraManager()->GetActiveCamera()->GotoMaxHeight();
	if (AMissionController::GetInstance()->IsMissionSiteB(-1))
		jpog::ShowHintMessage(TLString());
	if (LoadTraits())
	{
		CreateDecalArray();
		AParkManager::GetPlayerInfo()->SetMoneyPreview(m_pInfo->m_iCost, APlayerInfo::MONEY_BUILDING,
		                                               m_pInfo->m_oScreenName);
	}
	else
	{
		m_pInfo->m_sUnitType = ""; // OnActivate ends the state
	}
	GetHUDState().SetHUD(HUD_COMPONENTS);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_CANCEL,
	                                 CanRotateThing() ? AGUICommands::COMMAND_FACING_ROTATE
	                                                  : AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_NONE);
	jpog::StopKeyRepeats();
	m_oDefaultMessage = m_pInfo->m_bCanRotate ? ALocale::FormatTags(TEXT_ROTATE) : TLString();
	GetHUDState().SetHintMessage(m_oDefaultMessage, 0.0f);
	AParkManager::GetSafariNetworkManager()->RefreshTerrainFlags();
}

void ABuildPlacementState::OnRemoval()
{
	AParkManager::GetPlayerInfo()->ClearMoneyPreview();
	AGameState::OnRemoval();
}

void ABuildPlacementState::OnActivate()
{
	AScrollingState::OnActivate();
	m_oShown.bIsValid = false;
	if (m_pInfo->m_sUnitType.IsEmpty())
		RemoveSelf();
}

AUnitBuilding* ABuildPlacementState::PlaceThing(bool& isDone)
{
	isDone = false;
	if (m_pInfo == &m_oLinkedInfo)
	{
		AUnitBuilding* linked = PlaceBuilding();
		m_pInfo = &m_oInfo;
		m_oShown.bIsValid = false;
		AUnitBuilding* building = PlaceBuilding();
		AUnitBuilding::LinkBuildings(*linked, *building);
		isDone = true;
		return linked;
	}
	if (m_oLinkedInfo.m_sUnitType.IsEmpty())
	{
		AUnitBuilding* building = PlaceBuilding();
		isDone = true;
		return building;
	}
	// Nothing is built before the linked building has its place too.
	for (int i = 0; i < m_pInfo->m_iNumDecals; ++i)
	{
		if (Toshi::TTerrainDecal* decal = m_pInfo->m_apDecals[i])
		{
			decal->SetColour(AConstants::GetVector3Constant(AConstantTypes::DecalColourLinkedBuilding));
			decal->SetZBias(3);
		}
	}
	m_pInfo = &m_oLinkedInfo;
	m_oShown.bIsValid = false;
	if (LoadTraits())
		CreateDecalArray();
	return nullptr;
}

bool ABuildPlacementState::DeterminePosition(const TVector3& position)
{
	const bool isTurned = (m_pInfo->m_iRotation & 1) != 0;
	m_pInfo->m_iWidth = static_cast<signed char>(isTurned ? m_pInfo->m_iFootPrintY : m_pInfo->m_iFootPrintX);
	m_pInfo->m_iDepth = static_cast<signed char>(isTurned ? m_pInfo->m_iFootPrintX : m_pInfo->m_iFootPrintY);
	m_pInfo->m_iLeft = GetFirstCell(position.x, m_pInfo->m_iWidth, GetFieldSizeX());
	m_pInfo->m_iRight = m_pInfo->m_iLeft + m_pInfo->m_iWidth;
	m_pInfo->m_iTop = GetFirstCell(position.z, m_pInfo->m_iDepth, GetFieldSizeZ());
	m_pInfo->m_iBottom = m_pInfo->m_iTop + m_pInfo->m_iDepth;
	return true;
}

void ABuildPlacementState::CalculateBlockFlags()
{
	const ASteerManager& steers = *ASteerManager::GetSteerManager();
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
	const TLString safariPointText = locale.Get(TEXT_SAFARI_POINT);
	PlacementInfo& info = *m_pInfo;
	info.m_uiBlockFlags = 0;

	const auto getPathCell = [&steers](int place)
	{ return TMath::FloorToInt(static_cast<float>(place) * steers.GetOOLandScale()); };
	const auto getPassability = [&steers](int x, int z) -> unsigned int
	{
		if (x < 0 || z < 0)
			return 0;
		return steers.GetBytePassabilityRaw(z * static_cast<int>(steers.GetLandSizeX()) + x, 0);
	};
	const auto block = [&](int bit, int x, int z)
	{
		info.m_uiBlockFlags |= GetBit(bit);
		if (terrain.IsSafariPoint(x, z))
			m_oMessage = safariPointText;
		else if (m_oMessage != safariPointText)
			m_oMessage = locale.Get(TEXT_OBSTRUCTED);
	};
	// Where the first building will be, and its points.
	const auto isLinkedBuildingAt = [this](int cellX, int cellZ, int x, int z)
	{
		if (m_pInfo != &m_oLinkedInfo)
			return false;
		if (cellX >= m_oInfo.m_iLeft && cellX < m_oInfo.m_iRight && cellZ >= m_oInfo.m_iTop &&
		    cellZ < m_oInfo.m_iBottom)
			return true;
		for (int i = 0; i < m_oInfo.m_iNumPoints; ++i)
		{
			TVector2 point;
			GetRotatedRoadPoint(static_cast<signed char>(i), point, &m_oInfo);
			if (x == static_cast<int>(point.x) && z == static_cast<int>(point.y))
				return true;
		}
		return false;
	};

	const int half = static_cast<int>(GetCellSize() >> 1);
	int bit = 0;
	for (int cellZ = info.m_iTop; cellZ < info.m_iBottom; ++cellZ)
	{
		for (int cellX = info.m_iLeft; cellX < info.m_iRight; ++cellX, ++bit)
		{
			const int x = half + FromCell(cellX);
			const int z = half + FromCell(cellZ);
			const bool isInField = x >= 0 && z >= 0 && x < GetFieldSizeX() && z < GetFieldSizeZ();
			const bool isTaken = isLinkedBuildingAt(cellX, cellZ, x, z) ||
			                     (isInField && (terrain.IsBuilding(x, z) || terrain.IsSafariPoint(x, z)));
			const int pathX = getPathCell(x);
			const int pathZ = getPathCell(z);
			const unsigned int passability = (getPassability(pathX, pathZ) + getPassability(pathX - 1, pathZ) +
			                                  getPassability(pathX, pathZ - 1) + getPassability(pathX - 1, pathZ - 1)) /
			                                 4;
			if (isTaken || passability >= PASSABILITY_BLOCKED || (!info.m_iRoadAttachment && terrain.IsRoad(x, z)) ||
			    terrain.IsWater(x, z))
			{
				block(bit, x, z);
				continue;
			}
			if (!info.m_iRoadAttachment)
				continue;
			// A junction must not have a building yet.
			const ARoadPoint* point = ARoadNetwork::GetRoadNetwork()->GetRoadPoint(x, z);
			ARoadIntersection* intersection = point ? point->GetRoadIntersection() : nullptr;
			if (!intersection)
				continue;
			if (intersection->GetNumBuildings() > 0)
				intersection->CheckForDestroyedBuildings();
			if (intersection->GetNumBuildings() > 0)
			{
				info.m_uiBlockFlags |= GetBit(bit);
				m_oMessage = locale.Get(TEXT_NO_ROOM_AT_ROAD);
			}
		}
	}

	for (int i = 0; i < info.m_iNumPoints; ++i, ++bit)
	{
		if (info.m_pPoints[i].iType < POINT_ARROW_BLOCKING)
			continue;
		TVector2 point;
		GetRotatedRoadPoint(static_cast<signed char>(i), point, &info);
		const int x = static_cast<int>(point.x);
		const int z = static_cast<int>(point.y);
		const unsigned int passability = getPassability(TMath::FloorToInt(point.x * steers.GetOOLandScale()),
		                                                TMath::FloorToInt(point.y * steers.GetOOLandScale()));
		if ((terrain.IsObstructed(x, z) && !terrain.IsRoad(x, z)) || passability >= PASSABILITY_BLOCKED)
			block(bit, x, z);
	}

	// Units that stand there.
	const int left = FromCell(info.m_iLeft);
	const int top = FromCell(info.m_iTop);
	const int right = FromCell(info.m_iRight);
	const int bottom = FromCell(info.m_iBottom);
	const TVector3 centre(static_cast<float>(left + right + 2 * half) / 2.0f, 0.0f,
	                      static_cast<float>(top + bottom + 2 * half) / 2.0f);
	unsigned int numUnits = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    centre, static_cast<float>(std::max(right - left, bottom - top)), numUnits, false, MAX_UNITS, false, nullptr);
	for (unsigned int i = 0; i < numUnits; ++i)
	{
		AUnit& unit = *units[i].m_pUnit;
		if (unit.IsDying() || unit.IsHelicopter() || &unit.GetClass() == m_pBalloonClass || IsFood(unit))
			continue;
		TVector3 position;
		unit.GetSteer().GetPosition(position);
		const int x = TMath::RoundToInt(position.x);
		const int z = TMath::RoundToInt(position.z);
		if (x <= left + 1 || x >= right - 1 || z <= top + 1 || z >= bottom - 1)
			continue;
		// The first two places of a cell count for the one before.
		const int column = (x - left - 2) >> 3;
		const int row = (z - top - 2) >> 3;
		info.m_uiBlockFlags |= GetBit(column + row * ((right - left) >> 3));
		m_oMessage = locale.Get(TEXT_OBSTRUCTED);
	}
}

bool ABuildPlacementState::LoadTraits()
{
	PlacementInfo& info = *m_pInfo;
	info.m_bCanRotate = false;
	if (info.m_sUnitType.IsEmpty())
		return false;
	AUnitFactoryUnitType* type = GetUnitType(info.m_sUnitType);
	const bool hasSizeX = type->GetUnitAttribute(info.m_iFootPrintX, "FootprintX", "Unit");
	const bool hasSizeY = type->GetUnitAttribute(info.m_iFootPrintY, "FootprintY", "Unit");
	info.m_oScreenName = type->GetScreenName();
	const bool hasCost = type->GetUnitAttribute(info.m_iCost, "BuildCost", "Traits");
	const bool isLoaded = hasSizeX && hasSizeY && hasCost;
	const PProperties* building = type->GetSubSection("Building");
	info.m_iNumPoints = 0;
	if (!isLoaded || !building)
		return isLoaded;

	int attachment = 0;
	if (AUnitFactoryUnitType::GetUnitAttribute(attachment, "RoadAttachment", building) && attachment > 0)
		info.m_iRoadAttachment = 1;
	if (m_pInfo == &m_oInfo)
	{
		TPCString linkedType;
		AUnitFactoryUnitType::GetUnitAttribute(linkedType, "LinkTo", building);
		m_oLinkedInfo.m_sUnitType = linkedType.GetCString().GetString(0);
		AUnitFactoryUnitType::GetUnitAttribute(m_oInfo.m_fMaxLinkDistanceSq, "MaxLinkDistanceSq", building);
	}

	int numExits = 0;
	AUnitFactoryUnitType::GetUnitAttribute(numExits, "NumExits", building);
	AUnitFactoryUnitType::GetUnitAttribute(numExits, "NumPlacementExits", building);
	if (numExits <= 0)
		return true;
	for (int i = 0; i < numExits; ++i)
	{
		const PProperties* exit = AUnitFactoryUnitType::GetSubSection("Exit", i, building);
		if (!exit)
			break;
		int flags = 0;
		AUnitFactoryUnitType::GetUnitAttribute(flags, "Flags", exit);
		if (!IsIgnoredExit(flags))
			++info.m_iNumPoints;
	}
	if (info.m_iNumPoints > 0)
	{
		info.m_pPoints = new PlacementPoint[info.m_iNumPoints]();
		int point = 0;
		for (int i = 0; i < numExits; ++i)
		{
			const PProperties* exit = AUnitFactoryUnitType::GetSubSection("Exit", i, building);
			if (!exit)
				break;
			int flags = 0;
			AUnitFactoryUnitType::GetUnitAttribute(flags, "Flags", exit);
			TPCString name;
			AUnitFactoryUnitType::GetUnitAttribute(name, "Type", exit);
			ABuildingExit::AddTypeFlags(name, flags);
			TPCString optionalFlags;
			AUnitFactoryUnitType::GetUnitAttribute(optionalFlags, "OptionalFlags", exit);
			ABuildingExit::AddOptionalFlags(optionalFlags, flags);
			if (IsIgnoredExit(flags))
				continue;
			PlacementPoint& entry = info.m_pPoints[point++];
			entry.iType = GetPointType(flags);
			AUnitFactoryUnitType::GetUnitAttribute(entry.iX, "PosX", exit);
			AUnitFactoryUnitType::GetUnitAttribute(entry.iY, "PosY", exit);
		}
	}
	int canRotate;
	info.m_bCanRotate = AUnitFactoryUnitType::GetUnitAttribute(canRotate, "RotatePlacement", building)
	                        ? canRotate != 0
	                        : info.m_iNumPoints > 0;
	return true;
}

bool ABuildPlacementState::CanRotateThing()
{
	return m_pInfo->m_bCanRotate;
}

void ABuildPlacementState::RotateThing(int quarters)
{
	PlayTransitionSound(SOUND_ROTATE);
	m_pInfo->m_iRotation = static_cast<signed char>((m_pInfo->m_iRotation + quarters + 4) & 3);
}

bool ABuildPlacementState::DoRemoveState()
{
	AUnitFactoryUnitType* type = GetUnitType(m_pInfo->m_sUnitType);
	const int numAllowed = type->GetNumUnitsAllowed();
	if (numAllowed > 0 && static_cast<int>(type->GetNumUnits()) >= numAllowed)
		return true;
	int isPlacedOnce;
	return type->GetUnitAttribute(isPlacedOnce, "PlaceOnce", "UnitSpecific") && isPlacedOnce == 1;
}

AUnitBuilding* ABuildPlacementState::PlaceBuilding()
{
	if (m_pInfo->m_uiBlockFlags != 0)
		return nullptr;
	TVector3 position;
	PrePlaceBuilding(position);
	const TVector3& facing =
	    AUnitBuilding::ConvertFacingToVector(static_cast<AUnitBuilding::FacingDirection>(m_pInfo->m_iRotation));
	AUnit* unit = AUnitManager::GetUnitManager()->CreateUnit(GetUnitType(m_pInfo->m_sUnitType), position, facing);
	PostPlaceBuilding(unit, position);
	return static_cast<AUnitBuilding*>(unit);
}

void ABuildPlacementState::PrePlaceBuilding(TVector3& position)
{
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	AUnitFactoryUnitType* type = GetUnitType(m_pInfo->m_sUnitType);
	int unitFlags;
	bool isAtTerrain = type && type->GetUnitAttribute(unitFlags, "UnitFlags", "Flags") &&
	                   (unitFlags & AUnit::FLAG_FLATTEN_AT_TERRAIN) != 0;

	const int width = FromCell(m_pInfo->m_iRight - m_pInfo->m_iLeft);
	const int depth = FromCell(m_pInfo->m_iBottom - m_pInfo->m_iTop);
	const TVector2 centre(static_cast<float>(FromCell(m_pInfo->m_iLeft)) + static_cast<float>(width) * 0.5f,
	                      static_cast<float>(FromCell(m_pInfo->m_iTop)) + 0.5f * static_cast<float>(depth));
	position = centre.GetVector3XZ();

	// Next to a road or a building it has their height. The region is wrong if the building is turned, as in the
	// original.
	const int x = static_cast<int>(centre.x);
	const int z = static_cast<int>(centre.y);
	const int cellSize = static_cast<int>(GetCellSize());
	const int left = x - 2 * cellSize;
	const int top = z - 2 * cellSize;
	const int right = x + (m_pInfo->m_iFootPrintX + 2) * cellSize;
	const int bottom = z + (m_pInfo->m_iFootPrintY + 2) * cellSize;
	if (terrain.IsRoadInRegion(left, top, right, bottom) || terrain.IsBuildingInRegion(left, top, right, bottom))
		isAtTerrain = false;
	position.y = isAtTerrain ? -jpog::GetGroundHeight(position.x, position.z)
	                         : -AParkManager::GetParkManager()->GetBuildingFlattenHeight();

	if (!isAtTerrain)
	{
		for (int i = 0; i < m_pInfo->m_iNumPoints; ++i)
		{
			if (m_pInfo->m_pPoints[i].iType != POINT_ROAD)
				continue;
			TVector2 point;
			GetRotatedRoadPoint(static_cast<signed char>(i), point, m_pInfo);
			jpog::LevelGround(point, GetCellSize(), GetCellSize(), -position.y);
		}
	}
	if (m_pInfo == &m_oInfo) // a linked building is free
	{
		APlayerInfo* player = AParkManager::GetPlayerInfo();
		player->HaveCost(m_pInfo->m_iCost, APlayerInfo::MONEY_BUILDING);
		player->AddMoneyChange(TVector3(position.x, -5.0f + position.y, position.z), -m_pInfo->m_iCost, false);
		ASoundManager::GetInstance()->PlaySound(SOUND_PAID);
	}
	jpog::LevelGround(centre, m_pInfo->m_iWidth * GetCellSize(), m_pInfo->m_iDepth * GetCellSize(), -position.y);
	AParkManager::GetTerrainSelection()->RefreshTerrainObjects();
}

void ABuildPlacementState::PostPlaceBuilding(AUnit* unit, const TVector3& position)
{
	const float halfWidth = static_cast<float>(FromCell(m_pInfo->m_iWidth)) * 0.5f;
	const float halfDepth = 0.5f * static_cast<float>(FromCell(m_pInfo->m_iDepth));
	const int left = std::max(static_cast<int>(-halfWidth + position.x), 0);
	const int top = std::max(static_cast<int>(-halfDepth + position.z), 0);
	const int right = static_cast<int>(halfWidth + position.x);
	const int bottom = static_cast<int>(halfDepth + position.z);
	ASteerManager::GetSteerManager()->UpdatePathfinding(left, top, right, bottom, true);
	if (unit->IsBuilding())
		AParkManager::GetBuildingAnimSys()->AddBuilding(static_cast<AUnitBuilding*>(unit),
		                                                ABuildingAnimationSystem::BUILDINGANIM_PLACED);
	AParkManager::GetTreeManager()->ResetCacheRegion(std::max(left - TREE_MARGIN, 0), std::max(top - TREE_MARGIN, 0),
	                                                 std::min(right + TREE_MARGIN, GetFieldSizeX() - 1),
	                                                 std::min(bottom + TREE_MARGIN, GetFieldSizeZ() - 1), true);
}

void ABuildPlacementState::CreateDecalArray()
{
	m_pInfo->m_iNumDecals = m_pInfo->m_iFootPrintX * m_pInfo->m_iFootPrintY + m_pInfo->m_iNumPoints;
	m_pInfo->m_apDecals = new Toshi::TTerrainDecal*[m_pInfo->m_iNumDecals]();
}

void ABuildPlacementState::GetRotatedRoadPoint(signed char point, TVector2& position, PlacementInfo* info)
{
	const PlacementPoint& entry = info->m_pPoints[point];
	position.x = static_cast<float>(entry.iX) + 0.5f;
	position.y = static_cast<float>(entry.iY) + 0.5f;
	position.Add(
	    TVector2(-(static_cast<float>(info->m_iFootPrintX) * 0.5f), -(static_cast<float>(info->m_iFootPrintY) * 0.5f)));
	position.Multiply(static_cast<float>(GetCellSize()));
	const TVector2 old = position;
	switch (info->m_iRotation)
	{
	case 1:
		position.x = -old.y;
		position.y = old.x;
		break;
	case 2:
		position.x = -old.x;
		position.y = -old.y;
		break;
	case 3:
		position.x = old.y;
		position.y = -old.x;
		break;
	default:
		break;
	}
	position.Add(
	    TVector2(static_cast<float>(FromCell(info->m_iLeft)) + static_cast<float>(FromCell(info->m_iWidth)) * 0.5f,
	             static_cast<float>(FromCell(info->m_iTop)) + static_cast<float>(FromCell(info->m_iDepth)) * 0.5f));
	const auto half = static_cast<float>(GetCellSize() >> 1);
	TMath::Clip(position.x, half, static_cast<float>(GetFieldSizeX()) + -half);
	TMath::Clip(position.y, half, static_cast<float>(GetFieldSizeZ()) + -half);
}

void ABuildPlacementState::GetRotatedUV(int rotation, TVector2* const uvs)
{
	if (rotation < 0 || rotation > 3)
		return;
	static const TVector2 s_aCorners[4] = {TVector2(0.0f, 0.0f), TVector2(1.0f, 0.0f), TVector2(1.0f, 1.0f),
	                                       TVector2(0.0f, 1.0f)};
	for (int i = 0; i < 4; ++i)
		uvs[i] = s_aCorners[(i + 4 - rotation) & 3];
}

void ABuildPlacementState::RenderUIMeshes()
{
	RenderUIMesh(*m_pInfo, false);
	if (m_pInfo == &m_oLinkedInfo)
		RenderUIMesh(m_oInfo, true);
}

void ABuildPlacementState::RenderUIMesh(const PlacementInfo& info, bool isLinked)
{
	ATerrainSelection& selection = *AParkManager::GetTerrainSelection();
	const TVector3 freeColour = isLinked ? AConstants::GetVector3Constant(AConstantTypes::DecalColourLinkedBuilding)
	                                     : ATerrainSelection::sm_vValidCol;
	Toshi::TMaterial* cellMaterial = jpog::GetGameMaterial(MATERIAL_CELL);
	int bit = 0;
	for (int z = 0; z < info.m_iDepth; ++z)
	{
		for (int x = 0; x < info.m_iWidth; ++x, ++bit)
		{
			const bool isFree = (info.m_uiBlockFlags & GetBit(bit)) == 0;
			selection.AddUIFootPrint(FromCell(info.m_iLeft + x) + 4, FromCell(info.m_iTop + z) + 4,
			                         ATerrainSelection::UIROT_0, 4.0f,
			                         isFree ? freeColour : ATerrainSelection::sm_vInvalidCol, cellMaterial);
		}
	}
	for (int i = 0; i < info.m_iNumPoints; ++i, ++bit)
	{
		TVector2 point;
		GetRotatedRoadPoint(static_cast<signed char>(i), point, const_cast<PlacementInfo*>(&info));
		const bool isFree = (info.m_uiBlockFlags & GetBit(bit)) == 0;
		const int type = info.m_pPoints[i].iType;
		Material material;
		AConstantTypes::eFloatConstants size;
		AConstantTypes::eVector3Constants colour;
		if (type < POINT_ROAD)
		{
			material = MATERIAL_ARROW;
			size = AConstantTypes::DecalBuildingArrowPlacingHalfWidth;
			colour = isFree ? AConstantTypes::DecalColourBuildingArrowValid
			                : AConstantTypes::DecalColourBuildingArrowInvalid;
		}
		else if (type == POINT_ROAD)
		{
			material = MATERIAL_ROAD_POINT;
			size = AConstantTypes::DecalRoadPointPlacingHalfWidth;
			colour = isFree ? AConstantTypes::DecalColourRoadPointValid : AConstantTypes::DecalColourRoadPointInvalid;
		}
		else
		{
			material = MATERIAL_SAFARI_POINT;
			size = AConstantTypes::DecalSafariPointPlacingHalfWidth;
			colour =
			    isFree ? AConstantTypes::DecalColourSafariPointValid : AConstantTypes::DecalColourSafariPointInvalid;
		}
		selection.AddUIFootPrint(static_cast<int>(point.x), static_cast<int>(point.y),
		                         static_cast<ATerrainSelection::eUIRot>((info.m_iRotation + type) & 3),
		                         AConstants::GetFloatConstant(size), AConstants::GetVector3Constant(colour),
		                         jpog::GetGameMaterial(material));
	}
}

void ABuildPlacementState::MakeCursor()
{
}
