#pragma once

// A flat terrain of 8x8 cells with a road network, for a park with a unit manager. A folder with Data/RoadAdd.ini also
// gives things that stand at the roads.

#include "game/ABuildingExit.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ASteerManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AWallManager.h"
#include "game/TestParkManagers.h"
#include "game/TestTerrain.h"
#include "game/UnitFiles.h"

#include <memory>
#include <string>

namespace jpog::test
{

struct BuildingAccess
{
	static ATerrainFootprintObstructionData* LoadMask(AUnitBuilding& building)
	{
		return building.LoadObstructionMask(building.m_eFacing);
	}
	// Its only exit.
	static void SetRoadPoint(AUnitBuilding& building, ARoadPoint* point)
	{
		building.m_pExits = new ABuildingExit[1];
		building.m_iNumExits = 1;
		building.m_pExits[0].SetRoadPoint(&building, point, true);
	}
};

class TestRoads
{
public:
	TestRoads(ParkManagerAccess& park, const TemporaryFolder& folder) : terrain(4), m_oPark(park)
	{
		for (const char* name : {"road", "bin", "bench"})
			WriteUnit(folder, (std::string(name) + ".ini").c_str(),
			          std::string("Unit { TClass = TestUnit; }\nUnitSpecific { UnitsAllowed = 20; }\n") +
			              "Traits { BuildCost = 30.0; }\nAnimations { Model = " + name + "; }\n");
		// Fences, as they follow a change of the ground.
		for (const Toshi::TCString& name : AWallManager::sm_aszWallNames)
			WriteUnit(folder, (std::string(name.GetString(0)) + ".ini").c_str(),
			          "Unit { TClass = TestUnit; }\nUnitSpecific { UnitsAllowed = 20; }\n");
		// There can only be one, which may be that of the park.
		if (AParkManager::GetWallManager() == nullptr)
		{
			walls = std::make_unique<AWallManager>();
			ParkManagerAccess::SetWallManager(walls.get());
		}
		ParkManagerAccess::SetTerrain(&terrain.Get());
		REQUIRE(steers.OnCreate());
		ParkManagerAccess::SetSteerManager(&steers);
		network = std::make_unique<ARoadNetwork>();
		ParkManagerAccess::SetRoadNetwork(network.get());
		REQUIRE(network->Create());
	}
	~TestRoads()
	{
		AUnitManager::GetUnitManager()->DestroyAllUnits();
		network.reset();
		ParkManagerAccess::SetRoadNetwork(&m_oPark.roads);
		if (walls != nullptr)
			ParkManagerAccess::SetWallManager(nullptr);
		ParkManagerAccess::SetSteerManager(nullptr);
		ParkManagerAccess::SetTerrain(nullptr);
	}

	ARoadPoint* At(int x, int z) { return network->GetRoadPoint(x, z); }
	void Build(float startX, float startZ, float endX, float endZ)
	{
		network->CreateRoad(Toshi::TVector2(startX, startZ), Toshi::TVector2(endX, endZ));
	}

	TestTerrain terrain;
	ASteerManager steers;
	std::unique_ptr<AWallManager> walls; // null if the park has one
	std::unique_ptr<ARoadNetwork> network;

private:
	ParkManagerAccess& m_oPark;
};

} // namespace jpog::test
