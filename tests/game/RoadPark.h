#pragma once

// A park with roads. A road point costs 100. Of the things at roads, "bin" and "bench" are only there when they are put
// there; "lamp" stands at every straight piece.

#include "game/AConstants.h"
#include "game/BuildingFixture.h"
#include "game/TestParkState.h"
#include "game/TestRoads.h"
#include "toshi/render/TSceneObject.h"

#include <memory>
#include <string>

namespace jpog::test
{

struct RoadPark : BuildingFixture
{
	explicit RoadPark(const char* folderName) : BuildingFixture(folderName)
	{
		SetConstants("FloatConstants { RoadDirtUpdatePeriod = 10; RoadDirtChance_Normal = 1; "
		             "RoadDirtChance_Visitors = 1; RoadDirtChance_LotsVisitors = 1; RoadDirtChance_Bin_0 = 0; "
		             "RoadDirtChance_Bin_1 = 0; RoadDirtVisitorToCleanerRatio = 1; }\n"
		             "IntConstants { PathCost = 100; BinEffectDist = 1; RoadDirtHighPathPopulation = 2; "
		             "RoadAddonChanceStraight = 101; }\n");
		const std::string things = "Types { Type { Model = Bin; Style = Straight; Weight = 0; }\n"
		                           "Type { Model = Bench; Style = TIntersection; Weight = 0; }\n"
		                           "Type { Model = Lamp; Style = Straight; Weight = 10; } }\n";
		folder.Write("Data/RoadAdd.ini", Bytes(things.begin(), things.end()));
		for (const char* name : {"Bin", "Bench", "Lamp"})
			folder.Write((std::string("Data/Models/") + name + ".tmd").c_str(), MakeModel(MakeSkeleton()));
		for (int i = 0; i < 10; ++i)
			g_apSceneLights[i] = &lights[i];
		roads = std::make_unique<TestRoads>(park, folder);
		network = roads->network.get();
	}
	~RoadPark()
	{
		roads.reset();
		for (auto*& light : g_apSceneLights)
			light = nullptr;
		SetConstants("FloatConstants { RoadDirtUpdatePeriod = 0; RoadDirtChance_Normal = 0; "
		             "RoadDirtChance_Visitors = 0; RoadDirtChance_LotsVisitors = 0; "
		             "RoadDirtVisitorToCleanerRatio = 0; }\n"
		             "IntConstants { PathCost = 0; BinEffectDist = 0; RoadDirtHighPathPopulation = 0; "
		             "RoadAddonChanceStraight = 0; }\n");
	}

	ARoadPoint* At(int x, int z) { return roads->At(x, z); }
	void Build(float startX, float startZ, float endX, float endZ) { roads->Build(startX, startZ, endX, endZ); }
	ASimJPTerrain& GetTerrain() { return roads->terrain.Get(); }
	unsigned int GetContent(unsigned int x, unsigned int z) { return GetTerrain().GetUIFlags(x, z); }

	Toshi::TLightingNode lights[10];
	std::unique_ptr<TestRoads> roads;
	ARoadNetwork* network;

private:
	void SetConstants(const std::string& text)
	{
		folder.Write("Data/Constant.ini", Bytes(text.begin(), text.end()));
		AConstants::Initialise();
	}
};

} // namespace jpog::test
