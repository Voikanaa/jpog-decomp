// The developers' test parks: as much of everything as there is room for. Nothing in the game calls
// most of it.

#include "game/ADNAManager.h"
#include "game/ADinoList.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntManager.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/ARoadNetwork.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitComponent.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVisitorInterface.h"
#include "game/AWallManager.h"
#include "game/Ground.h"
#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

#include <iterator>

using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

enum DebugThings // for DebugPlaceThings; our names
{
	PLACE_BUILDINGS = 1,
	PLACE_ROADS = 2,
	PLACE_VISITORS = 4,
	PLACE_FENCES = 8,
	PLACE_DINOSAURS = 0x10
};

constexpr const char* BUILDINGS[] = {"fountn",   "maintdep", "hventry",  "viewplat", "bllnride", "welccntr", "shop",
                                     "kiosk",    "picnic",   "toilet",   "hatchery", "herbfdsp", "carnfdsp", "lurebld",
                                     "rangerdp", "scamera",  "abeacbld", "turret",   "shelter"};
constexpr const char* GATES[] = {"vent", "safari"};
constexpr int NUM_GATES = 2;

constexpr const char* FOSSIL_GROUNDS[] = {"JudithRiverB", "Chenini", "TendaguruBeds", "HellCreekA", "HellCreekB"};

// Goes over the terrain in rows, which are as high as the highest thing in them.
class Places
{
public:
	void Restart()
	{
		m_uiX = 0;
		m_uiZ = 0;
		m_uiRowHeight = 1;
	}
	void StartRow(unsigned int gap)
	{
		m_uiX = 0;
		m_uiZ += m_uiRowHeight + gap;
		m_uiRowHeight = 1;
	}
	// The next place of this size (in cells) that is free, or is all road. False at the end of the terrain.
	bool Find(unsigned int width, unsigned int depth, bool onRoads)
	{
		const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
		const unsigned int cell = ASimJPTerrain::s_uiTerrainUIBlockSize;
		if (depth > m_uiRowHeight)
			m_uiRowHeight = depth;
		for (;; ++m_uiX)
		{
			if ((m_uiX + width) * cell >= terrain.GetSizeX())
			{
				m_uiX = 0;
				m_uiZ += m_uiRowHeight;
				m_uiRowHeight = depth;
			}
			if ((m_uiZ + depth) * cell >= terrain.GetSizeZ())
				return false;
			if (IsSuitable(terrain, width, depth, onRoads))
				return true;
		}
	}
	void Skip(unsigned int width) { m_uiX += width; }
	unsigned int GetRow() const { return m_uiZ; }

	// The place's corner, and a position in it in cells from there. The height is 0.
	TVector3 GetCorner() const { return GetPosition(0.0f, 0.0f); }
	TVector3 GetPosition(float x, float z) const
	{
		const auto cell = static_cast<float>(ASimJPTerrain::s_uiTerrainUIBlockSize);
		return {(static_cast<float>(m_uiX) + x) * cell, 0.0f, (static_cast<float>(m_uiZ) + z) * cell};
	}

private:
	bool IsSuitable(const ASimJPTerrain& terrain, unsigned int width, unsigned int depth, bool onRoads) const
	{
		const unsigned int cell = ASimJPTerrain::s_uiTerrainUIBlockSize;
		for (unsigned int x = m_uiX; x < m_uiX + width; ++x)
			for (unsigned int z = m_uiZ; z < m_uiZ + depth; ++z)
				if (onRoads ? !terrain.IsRoad(x * cell, z * cell) : terrain.IsObstructed(x * cell, z * cell))
					return false;
		return true;
	}

	unsigned int m_uiX = 0;
	unsigned int m_uiZ = 0;
	unsigned int m_uiRowHeight = 1;
};
Places g_oPlaces;

unsigned int GetCellSize()
{
	return ASimJPTerrain::s_uiTerrainUIBlockSize;
}

Toshi::TPCString GetName(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

// A building and the space that it needs, with a cell to walk around it.
struct BuildingType
{
	explicit BuildingType(AUnitFactoryUnitType* buildingType) : type(buildingType)
	{
		if (!type)
			return;
		int width = 0;
		int depth = 0;
		type->GetUnitAttribute(width, GetName("FootprintX"), GetName("Unit"));
		type->GetUnitAttribute(depth, GetName("FootprintY"), GetName("Unit"));
		uiWidth = static_cast<unsigned int>(width + 1);
		uiDepth = static_cast<unsigned int>(depth + 1);
	}

	AUnitFactoryUnitType* type;
	unsigned int uiWidth = 1;
	unsigned int uiDepth = 1;
};

AUnitFactory& GetFactory()
{
	return *AUnitManager::GetUnitManager()->GetUnitFactory();
}

int GetNumUnitsLeft(const AUnitFactoryUnitType& type)
{
	return type.GetNumUnitsAllowed() - static_cast<int>(type.GetNumUnits());
}

void Level(const TVector2& center, unsigned int width, unsigned int depth)
{
	jpog::LevelGround(center, width, depth, AParkManager::GetParkManager()->GetBuildingFlattenHeight());
}

AUnitBuilding* PlaceBuilding(const BuildingType& building)
{
	const auto halfCell = static_cast<float>(GetCellSize() / 2);
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	TVector3 position =
	    g_oPlaces.GetPosition(static_cast<float>(building.uiWidth) * 0.5f, static_cast<float>(building.uiDepth) * 0.5f);
	terrain.SafeGetHeight(position);
	position.x -= halfCell;
	position.z -= halfCell;
	TVector2 center;
	center.SetXZFromVector3(position);
	Level(center, building.uiWidth * GetCellSize(), building.uiDepth * GetCellSize());
	terrain.SafeGetHeight(position);
	AUnit* unit = AUnitManager::GetUnitManager()->CreateUnit(building.type, position, TVector3::VEC_POSX);
	if (unit && unit->IsBuilding())
	{
		auto* visible = static_cast<AVisibleUnit*>(unit);
		const int count = visible->GetNumComponents();
		for (int i = 0; i < count; ++i)
			visible->GetComponent(i)->DebugCreateAllSlaveUnits();
	}
	return static_cast<AUnitBuilding*>(unit);
}

void SpawnDinosaur(const char* name, float x, float z)
{
	ADinoList& dinosaurs = *AParkManager::GetDNAManager()->GetDinoList();
	const TVector3 position(x, -AParkManager::GetTerrain()->GetHeightField()->GetHeight(x, z), z);
	dinosaurs.SpawnNewDinosaur(dinosaurs.FindDinosaur(GetName(name)), position, TVector3::VEC_POSX);
}

} // namespace

void AParkManager::CreateDebugIsland()
{
}

// Returns false if there wasn't room for something, but goes on with the others.
bool AParkManager::DebugPlaceThings(int index)
{
	ResetFossilHunt();
	for (const char* ground : FOSSIL_GROUNDS)
		m_pFossilHuntManager->FindHuntingGround(GetName(ground))->UnlockGround();
	m_pDNAManager->GetDinoList()->CheatGiveValidFullDNA();
	bool isComplete = true;
	if (index & PLACE_BUILDINGS)
		isComplete &= DebugPlaceBuildings();
	if (index & PLACE_FENCES)
		isComplete &= DebugPlaceFences();
	if (index & PLACE_ROADS)
		isComplete &= DebugPlaceRoads();
	if (index & PLACE_VISITORS)
		isComplete &= DebugPlaceVisitors();
	if (index & PLACE_DINOSAURS)
		isComplete &= DebugPlaceDinosaurs();
	return isComplete;
}

// Every building as often as it can be built, each linked to the one that belongs to it, such as a station.
bool AParkManager::DebugPlaceBuildings()
{
	g_oPlaces.Restart();
	for (const char* name : BUILDINGS)
	{
		const BuildingType building(GetFactory().GetUnitType(GetName(name)));
		if (!building.type)
			return false;
		Toshi::TPCString linkName;
		AUnitFactoryUnitType* linkType = nullptr;
		if (building.type->GetUnitAttribute(linkName, GetName("LinkTo"), GetName("Building")))
			linkType = GetFactory().GetUnitType(linkName);
		const BuildingType link(linkType);
		const int count = GetNumUnitsLeft(*building.type);
		for (int i = 0; i < count; ++i)
		{
			AUnitBuilding* first = nullptr;
			for (const BuildingType* type : {&building, &link})
			{
				if (!type->type)
					continue;
				if (!g_oPlaces.Find(type->uiWidth, type->uiDepth, false))
					return false;
				AUnitBuilding* unit = PlaceBuilding(*type);
				if (!unit)
					return false;
				g_oPlaces.Skip(type->uiWidth);
				if (first)
					AUnitBuilding::LinkBuildings(*first, *unit);
				first = unit;
			}
		}
	}
	return true;
}

bool AParkManager::DebugPlaceRoads()
{
	g_oPlaces.Restart();
	const auto halfCell = static_cast<float>(GetCellSize() / 2);
	while (ARoadNetwork::AreUnderRoadLimit())
	{
		if (!g_oPlaces.Find(1, 1, false))
			return false;
		const TVector3 corner = g_oPlaces.GetCorner();
		const TVector2 position(corner.x + halfCell, corner.z + halfCell);
		ARoadPoint* point = m_pRoadNetwork->CreateRoadPoint(position, false);
		if (!point)
			return false;
		Level(position, 8, 8);
		m_pRoadNetwork->ConnectRoadPointToNeighbours(point);
		g_oPlaces.Skip(1);
	}
	return true;
}

// As many as the park can have.
bool AParkManager::DebugPlaceVisitors()
{
	g_oPlaces.Restart();
	const int count = m_pParkInfo->GetCurrentMaxPopulation() - m_pParkInfo->GetVisitorPopulation();
	for (int i = 0; i < count; ++i)
	{
		if (!g_oPlaces.Find(1, 1, true))
			return false;
		AVisitorInterface* visitor = AVisitorInterface::SpawnNewVisitor(0, -1);
		TVector3 position = g_oPlaces.GetCorner();
		m_pSimJPTerrain->SafeGetHeight(position);
		visitor->SetPosition(position);
		g_oPlaces.Skip(1);
	}
	return true;
}

// Fences with all gates, below what was placed before, and then plain ones everywhere. Each row has another size.
// Returns true once there are as many as allowed. The original also moves a fence's start up before it puts it on the
// ground, which changes nothing.
bool AParkManager::DebugPlaceFences()
{
	g_oPlaces.StartRow(4);
	const unsigned int cell = GetCellSize();
	const auto halfCell = static_cast<float>(cell / 2);
	int gate = -1;
	int count = 0;
	int allowed = 0;
	auto addon = AWallManager::WALLADDON_TYPE{};
	unsigned int width = 4;
	unsigned int length = 6;
	int size = 0;
	unsigned int row = 0;
	for (;;)
	{
		while (gate < NUM_GATES && count >= allowed)
		{
			if (++gate == NUM_GATES)
			{
				g_oPlaces.Restart();
				width = 1;
				length = 3;
				break;
			}
			const Toshi::TPCString name = GetName(GATES[gate]);
			const AUnitFactoryUnitType* type = GetFactory().GetUnitType(name);
			if (!type)
				return false;
			count = 0;
			allowed = GetNumUnitsLeft(*type);
			addon = m_pWallManager->GetWallAddonType(name);
		}
		if (m_pWallManager->GetWallCount() >= m_pWallManager->GetNumWallsAllowed())
			return gate >= NUM_GATES;
		if (!g_oPlaces.Find(width, length, false))
			return false;
		if (row != g_oPlaces.GetRow())
		{
			size = (size + 1) % 3;
			row = g_oPlaces.GetRow();
		}
		TVector3 start = g_oPlaces.GetCorner();
		m_pSimJPTerrain->SafeGetHeight(start);
		TVector3 end = start;
		start.x += halfCell;
		end.x += static_cast<float>(length * cell) - halfCell;
		m_pSimJPTerrain->SafeGetHeight(start);
		m_pSimJPTerrain->SafeGetHeight(end);
		const bool isBuilt = m_pWallManager->CreateWall(static_cast<AWallManager::WALLSIZE>(size), start, end, 2.0f);
		if (!isBuilt || gate >= NUM_GATES)
		{
			g_oPlaces.Skip(1);
			continue;
		}
		TVector3 middle = start + end;
		middle.Multiply(0.5f);
		if (AWallUnitNode* wall = m_pWallManager->GetClosestWall(middle, static_cast<int>(3 * cell), false, false))
		{
			m_pWallManager->ChangeWallIntoAddon(wall, addon, true, nullptr);
			++count;
		}
		g_oPlaces.Skip(length);
	}
}

bool AParkManager::DebugPlaceDinosaurs()
{
	g_oPlaces.Restart();
	ADinoList& dinosaurs = *m_pDNAManager->GetDinoList();
	const int count = dinosaurs.GetMaxDinoPop() - dinosaurs.GetDinoPop();
	for (int i = 0; i < count; ++i)
	{
		if (!g_oPlaces.Find(2, 2, false))
			return false;
		TVector3 position = g_oPlaces.GetCorner();
		m_pSimJPTerrain->SafeGetHeight(position);
		dinosaurs.SpawnNewDinosaur(dinosaurs.GetRandomDinoType(), position, TVector3::VEC_POSX);
		g_oPlaces.Skip(2);
	}
	return true;
}

void AParkManager::CreateInitialStructures()
{
	CreateBuilding("Kiosk", 295, 0, 515, TVector3::VEC_POSX);
	CreateBuilding("Toilet", 295, 0, 565, TVector3::VEC_POSX);
	CreateBuilding("MaintDep", 350, 0, 500, TVector3::VEC_POSX);
}

// The original ignores the direction: all look the same way.
void AParkManager::CreateBuilding(const char* text, int index, int index2, int index3, const TVector3&)
{
	constexpr float HALF = 10.0f;
	const TVector3 position(static_cast<float>(index), static_cast<float>(index2), static_cast<float>(index3));
	AUnitManager::GetUnitManager()->CreateUnit(text, position, TVector3::VEC_POSX);
	const auto left = static_cast<unsigned int>(position.x - HALF);
	const auto top = static_cast<unsigned int>(position.z - HALF);
	const auto right = static_cast<unsigned int>(position.x + HALF);
	const auto bottom = static_cast<unsigned int>(position.z + HALF);
	static_cast<ASimJPHeightField*>(m_pSimJPTerrain->GetHeightField())->FlattenRegion(left, top, right, bottom);
	m_pSimJPTerrain->PlaceBuildingRegion(left, top, right, bottom, true);
}

void AParkManager::CreateInitialRoads()
{
	static constexpr float ROADS[][4] = {{300.0f, 450.0f, 400.0f, 450.0f}, {400.0f, 450.0f, 400.0f, 550.0f},
	                                     {400.0f, 550.0f, 300.0f, 550.0f}, {300.0f, 550.0f, 300.0f, 450.0f},
	                                     {325.0f, 550.0f, 325.0f, 450.0f}, {350.0f, 550.0f, 350.0f, 450.0f},
	                                     {375.0f, 550.0f, 375.0f, 450.0f}, {300.0f, 475.0f, 400.0f, 475.0f},
	                                     {300.0f, 500.0f, 400.0f, 500.0f}, {100.0f, 525.0f, 200.0f, 525.0f}};
	for (const auto& road : ROADS)
		m_pRoadNetwork->CreateRoad(TVector2(road[0], road[1]), TVector2(road[2], road[3]));
}

void AParkManager::CreateInitialEnclosure()
{
	m_pWallManager->CreateWall(static_cast<AWallManager::WALLSIZE>(2), TVector3(542.0f, 0.0f, 623.0f),
	                           TVector3(254.0f, 0.0f, 911.0f), 1.8f);
}

void AParkManager::CreateInitialDinosaurs()
{
	static constexpr float GALLIMIMUS[][2] = {{297.0f, 661.0f}, {242.0f, 135.0f}, {267.0f, 157.0f}, {332.0f, 158.0f},
	                                          {287.0f, 161.0f}, {373.0f, 126.0f}, {190.0f, 686.0f}, {184.0f, 644.0f},
	                                          {237.0f, 606.0f}, {404.0f, 130.0f}, {395.0f, 87.0f},  {343.0f, 80.0f},
	                                          {272.0f, 109.0f}, {194.0f, 661.0f}, {166.0f, 758.0f}};
	SpawnDinosaur("Spino", 315.0f, 679.0f);
	for (const auto& place : GALLIMIMUS)
		SpawnDinosaur("Galli", place[0], place[1]);
}

void AParkManager::CreateInitialVisitors()
{
	AVisitorInterface::SpawnNewVisitor(200, -1);
}
