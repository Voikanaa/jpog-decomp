#pragma once

// A park with fences. The three sizes of a section cost 100, 250 and 500, and have a health of 1000.

#include "game/AGeom.h"
#include "game/APrim.h"
#include "game/ASteerManager.h"
#include "game/AUnitTraits.h"
#include "game/AWallManager.h"
#include "game/BuildingFixture.h"
#include "game/TestParkState.h"
#include "game/TestTerrain.h"
#include "game/WallNodes.h"
#include "toshi/render/TSceneObject.h"

#include <memory>
#include <string>

// Remembers what breaks it.
class TestWall : public TestUnit
{
public:
	Toshi::TClass& GetClass() const override;
	void BreakWall(const Toshi::TVector3& position, const Toshi::TVector3& direction) override;
	JPOG_CONST_RESULT float GetVar(unsigned int) const override { return m_fHealth; }
	void SetVar(unsigned int, float value) override { m_fHealth = value; }

	static Toshi::TClass m_sClass;

	float m_fHealth = 0.0f; // its only variable
	int m_iTimesBroken = 0;
	Toshi::TVector3 m_vBreaker;
	Toshi::TVector3 m_vBreakDirection;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

namespace jpog::test
{

struct WallManagerAccess
{
	static void SetCollisionGeom(AWallManager& walls, std::unique_ptr<AGeom> geom) { walls.m_pGeom = std::move(geom); }
	static AWallManager::WALLSIZE& GetSize(AWallManager& walls) { return walls.m_eSize; }
	static AWallUnitNode* GetMissingWall(AWallManager& walls) { return &walls.m_oMissingWall; }
	static const WallNodes::Walls& GetWalls(const AWallManager& walls) { return walls.m_pNodes->GetWalls(); }
	static std::vector<AWallUnitNode*> GetPosts(const AWallManager& walls) { return walls.m_pNodes->GetAllPosts(); }
	static unsigned char RotateExits(AWallManager& walls, unsigned char exits, eWallDirEnum direction)
	{
		return walls.RotateExitsFromTop(exits, direction);
	}
	static eWallDirEnum GetDirection(AWallManager& walls, const Toshi::TVector2& from, const Toshi::TVector2& to)
	{
		return walls.GetDirection(from, to);
	}
	static WALLTYPE GetPostType(AWallManager& walls, unsigned int exits, Toshi::TVector3& facing)
	{
		Toshi::TCString name;
		return walls.GetPostType(exits, facing, name);
	}
};

inline void WriteWallUnits(const TemporaryFolder& folder)
{
	const char* const costs[] = {"100", "250", "500"};
	for (int size = 0; size < 3; ++size)
		for (int part = 0; part < WALLTYPE_COUNT_PER_SIZE; ++part)
		{
			const std::string name = AWallManager::sm_aszWallNames[size * WALLTYPE_COUNT_PER_SIZE + part].GetString(0);
			WriteUnit(folder, (name + ".ini").c_str(),
			          "Unit { Name = " + name + "; TClass = TestWall; }\nTraits { " +
			              AUnitTraits::GetTraitString(TRAIT_HEALTH) + " = 1000.0; BuildCost = " + costs[size] +
			              ".0; }\nUnitSpecific { UnitsAllowed = 599; }\nAnimations { Model = " + name + "; }\n");
		}
}

struct WallPark : BuildingFixture
{
	explicit WallPark(const char* folderName, std::unique_ptr<TestTerrain> island = std::make_unique<TestTerrain>(8))
	    : BuildingFixture(folderName), terrain(std::move(island))
	{
		WriteWallUnits(folder);
		const auto model = MakeModel(MakeSkeleton());
		for (const Toshi::TCString& name : AWallManager::sm_aszWallNames)
			folder.Write(("Data/Models/" + std::string(name.GetString(0)) + ".tmd").c_str(), model);
		for (const char* name : {"gate", "vent"})
			WriteUnit(folder, (std::string(name) + ".ini").c_str(),
			          "Unit { TClass = AnimatedBuilding; FootprintX = 1; FootprintY = 1; }\n"
			          "Animations { Model = tower; }\n");
		for (int i = 0; i < 10; ++i)
			g_apSceneLights[i] = &lights[i];
		g_aFloatingTexts.clear();
		APrim::InitialiseAllPrimStatics();
		ParkManagerAccess::SetTerrain(&terrain->Get());
		REQUIRE(steers.OnCreate());
		ParkManagerAccess::SetSteerManager(&steers);
		walls = std::make_unique<AWallManager>();
		ParkManagerAccess::SetWallManager(walls.get());
		REQUIRE(walls->Create());
	}
	~WallPark()
	{
		walls->DestroyAllUnits();
		walls->Destroy();
		ParkManagerAccess::SetWallManager(nullptr);
		walls.reset();
		manager->DestroyAllUnits();
		ParkManagerAccess::SetSteerManager(nullptr);
		ParkManagerAccess::SetTerrain(nullptr);
		for (auto*& light : g_apSceneLights)
			light = nullptr;
	}

	bool Build(float startX, float startZ, float endX, float endZ,
	           AWallManager::WALLSIZE size = AWallManager::WALLSIZE_SMALL)
	{
		return walls->CreateWall(size, Toshi::TVector3(startX, 0.0f, startZ), Toshi::TVector3(endX, 0.0f, endZ), 3.0f);
	}
	AWallUnitNode& WallAt(int x, int z)
	{
		AWallUnitNode* wall = walls->GetWall(x, z, WALLDIR_POSZ, true);
		while (wall && (static_cast<int>(wall->GetPosition().x) != x || static_cast<int>(wall->GetPosition().z) != z))
			wall = walls->GetNextWall();
		REQUIRE(wall != nullptr);
		return *wall;
	}
	AWallUnitNode& PostAt(int x, unsigned int z)
	{
		AWallUnitNode* post = walls->GetPost(x, z);
		REQUIRE(post != nullptr);
		return *post;
	}

	std::unique_ptr<TestTerrain> terrain;
	Toshi::TLightingNode lights[10];
	ASteerManager steers;
	std::unique_ptr<AWallManager> walls;
};

} // namespace jpog::test
