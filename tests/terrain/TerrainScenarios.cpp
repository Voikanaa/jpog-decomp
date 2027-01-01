#include "terrain/TerrainScenarios.h"

#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "simjpterrain/ASimJPPrevTerrain.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "terrain/FakeTerrainRenderer.h"
#include "terrain/Numbers.h"
#include "terrain/TerrainLog.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainSection.h"

#include <windows.h>
#include <cstring>
#include <memory>
#include <vector>

using namespace Toshi;

namespace jpog::test
{

namespace
{

constexpr unsigned int SECTIONS = 16;
constexpr unsigned int SIZE = SECTIONS * THeightFieldBuffer::SIZE;

// Members of the engine's classes that its functions don't give access to.
template <class T> T& GetMember(void* object, std::size_t offset)
{
	return *reinterpret_cast<T*>(static_cast<char*>(object) + offset);
}

FARPROC GetPrivateFunction(const char* name)
{
	return GetProcAddress(GetModuleHandleA("SimJPTerrain.dll"), name);
}

template <class T> void LogNumber(const char* name, T value)
{
	LogValue(name, static_cast<float>(value));
}

// Has the functions of a resource up to the one that destroys it, which the engine calls.
struct FakeResource
{
	virtual void Function0() {}
	virtual void Function1() {}
	virtual void Function2() {}
	virtual void Function3() {}
	virtual void Function4() {}
	virtual void Function5() {}
	virtual void Destroy() {}
};

// A terrain without a renderer, as TTerrainInterface makes one for programs that don't draw, but with a shader and
// one mesh of ours.
template <class Terrain> class TestTerrain : public Terrain
{
public:
	TestTerrain()
	{
		this->Create(SECTIONS, SECTIONS, nullptr, "terrain");
		GetMember<TRenderInterface*>(this, RENDERER) = &m_oRenderer;
		GetMember<TTerrainShader*>(this, SHADER) = &m_oShader;
		auto*& next = GetMember<TTerrainMeshEx*>(this, FREE_MESHES);
		auto*& previous = GetMember<TTerrainMeshEx*>(this, FREE_MESHES + 4);
		GetMember<TTerrainMeshEx*>(&m_oItem, 0) = next;
		GetMember<TTerrainMeshEx*>(&m_oItem, 4) = previous;
		next = previous = &m_oItem;
		m_oItem.m_pSection = nullptr;
		m_oItem.m_pMesh = &m_oMesh;
		m_oItem.m_pNextInSection = nullptr;
	}
	~TestTerrain() override
	{
		GetMember<TRenderInterface*>(this, RENDERER) = nullptr;
		for (std::size_t i = 0; i < NUM_MATERIALS; ++i)
			GetMember<FakeResource*>(this, MATERIALS + i * 4) = &m_oMaterial;
		// The engine destroys these caches, which it doesn't make without a renderer.
		for (const char* name : {"?s_ui32DefaultMeshBufferCacheSize@TTerrainInterface@Toshi@@2IA",
		                         "?s_ui32DefaultGrassMeshCacheSize@TTerrainInterface@Toshi@@2IA"})
			*reinterpret_cast<unsigned int*>(GetProcAddress(GetModuleHandleA("TTerrainInterface.dll"), name)) = 0;
		GetMember<TTerrainMeshEx*>(this, FREE_MESHES) = GetMember<TTerrainMeshEx*>(this, FREE_MESHES + 4) =
		    &GetMember<TTerrainMeshEx>(this, FREE_MESHES);
	}
	void Precache() override
	{
		if (m_bPrecache)
			Terrain::Precache();
		else
			Log("Precache\n");
	}
	ASimJPHeightField& GetHeights() { return *static_cast<ASimJPHeightField*>(this->GetHeightField()); }

	FakeTerrainRenderer m_oRenderer;
	FakeTerrainShader m_oShader;
	FakeTerrainMesh m_oMesh;
	bool m_bPrecache = false;

private:
	static constexpr std::size_t RENDERER = 0x3C;
	static constexpr std::size_t FREE_MESHES = 0x90;
	static constexpr std::size_t SHADER = 0xD8;
	static constexpr std::size_t MATERIALS = 0xDC;
	static constexpr std::size_t NUM_MATERIALS = 7;

	TTerrainMeshEx m_oItem;
	FakeResource m_oMaterial;
};

using GameTerrain = TestTerrain<ASimJPTerrain>;

void LogHeights(const char* name, ASimJPTerrain& terrain)
{
	std::vector<float> values;
	for (unsigned int z = 0; z < SIZE; ++z)
	{
		for (unsigned int x = 0; x < SIZE; ++x)
			values.push_back(terrain.GetHeightField()->GetHeight(x, z));
	}
	LogValues(name, values);
}

// What the engine knows about each section: its place and size, flags and lowest and highest step.
void LogSections(const char* name, ASimJPTerrain& terrain)
{
	std::vector<unsigned int> values;
	for (unsigned int z = 0; z < SECTIONS; ++z)
	{
		for (unsigned int x = 0; x < SECTIONS; ++x)
		{
			TTerrainSection* section = terrain.GetSection(x, z);
			for (const std::size_t offset : {0x08, 0x0C, 0x18, 0x1C})
				values.push_back(GetMember<unsigned int>(section, offset));
		}
	}
	LogBytes(name, values.data(), values.size() * sizeof(unsigned int));
}

void LogAll(const char* name, ASimJPTerrain& terrain)
{
	LogHeights(name, terrain);
	LogSections("  sections", terrain);
}

void Generate(ASimJPTerrain& terrain, unsigned int seed)
{
	terrain.GenerateCustom(seed, 0.4f, 0.39f, 1.5f, 2.8f, 8, 80, 11, 3, 2, 0.4f, 0.55f, 0.3f);
}

void LogGeneration(TKernelInterface& kernel, const std::string& folder)
{
	Numbers numbers(10);
	GameTerrain terrain;
	terrain.SetKernel(&kernel);
	LogNumber("kernel", terrain.GetKernel() == &kernel);
	for (unsigned int seed : {1u, 2u, 0xf4a0e3u})
	{
		Generate(terrain, seed);
		LogAll("GenerateCustom", terrain);
		LogValue("score", terrain.GetTerrainScore());
	}
	for (int size : {static_cast<int>(SIZE), 100})
	{
		ASimJPHeightFieldGeneration heights(size, size);
		for (int x = 0; x < size; ++x)
		{
			for (int z = 0; z < size; ++z)
				heights.SetData(x, z, numbers.Float(-7.0f, 30.0f) * (x > size / 2 ? 0.1f : 1.0f));
		}
		terrain.Copy(&heights);
		LogAll("Copy", terrain);
	}

	ASimJPHeightFieldGeneration nublar(SIZE, SIZE);
	nublar.SetKernel(&kernel);
	for (int x = 0; x < static_cast<int>(SIZE); ++x)
	{
		for (int z = 0; z < static_cast<int>(SIZE); ++z)
			nublar.SetData(x, z, numbers.Float(-2.0f, 3.0f));
	}
	nublar.SaveAsFullQuality("Data\\Terrain\\islanub.hm");
	terrain.GenerateIslaNublar();
	LogAll("GenerateIslaNublar", terrain);

	Generate(terrain, 7);
	for (unsigned int i = 0; i < 200; ++i)
		terrain.SetUIFlags(numbers.UInt(0, SIZE), numbers.UInt(0, SIZE), numbers.UInt(0, 23));
	const TCString path(("abs:" + folder + "/terrain").c_str());
	TFile* file = TFile::Create(path, 8);
	LogNumber("Serialise", terrain.Serialise(file));
	file->Destroy();
	LogFile("  file", folder + "/terrain", 8); // quirk `height-file-undefined`
	Generate(terrain, 8);
	for (unsigned int i = 0; i < 200; ++i)
		terrain.SetUIFlags(numbers.UInt(0, SIZE), numbers.UInt(0, SIZE), numbers.UInt(0, 23));
	file = TFile::Create(path, 1);
	LogNumber("Deserialise", terrain.Deserialise(file));
	file->Destroy();
	LogAll("  terrain", terrain);
}

void LogDeform(ASimJPHeightField& heights)
{
	LogNumber("  min x", heights.GetDeformMinX());
	LogNumber("  min z", heights.GetDeformMinZ());
	LogNumber("  max x", heights.GetDeformMaxX());
	LogNumber("  max z", heights.GetDeformMaxZ());
}

void LogLevelling()
{
	Numbers numbers(11);
	GameTerrain terrain;
	ASimJPHeightField& heights = terrain.GetHeights();
	for (unsigned int i = 0; i < 60; ++i)
	{
		if (i % 10 == 0)
			Generate(terrain, 20 + i);
		const float slope = numbers.Float(0.5f, 3.2f);
		const float noise = i % 3 == 0 ? 0.0f : numbers.Float(0.1f, 4.0f);
		const float height = numbers.Float(-9.0f, 33.0f);
		const TVector2 center(numbers.Float(100.0f, 150.0f), numbers.Float(100.0f, 150.0f));
		heights.LevelCircleRegion(center, numbers.Float(3.0f, 30.0f), numbers.Float(3.0f, 30.0f), height, slope, noise);
		LogAll("LevelCircleRegion", terrain);
		LogDeform(heights);
		heights.LevelSquareRegion(center, numbers.UInt(3, 50), numbers.UInt(3, 50), numbers.Float(-9.0f, 33.0f), slope,
		                          noise);
		LogAll("LevelSquareRegion", terrain);
		LogDeform(heights);
	}
}

void LogShaping()
{
	Numbers numbers(12);
	GameTerrain terrain;
	ASimJPHeightField& heights = terrain.GetHeights();
	const auto getMaxAndMinHeight = reinterpret_cast<void(__thiscall*)(ASimJPHeightField*, unsigned int, unsigned int,
	                                                                   unsigned int, unsigned int, float&, float&)>(
	    GetPrivateFunction("?GetMaxAndMinHeight@ASimJPHeightField@@AAEXIIIIAAM0@Z"));
	for (unsigned int i = 0; i < 60; ++i)
	{
		if (i % 10 == 0)
			Generate(terrain, 40 + i);
		const TVector2 center(numbers.Float(100.0f, 150.0f), numbers.Float(100.0f, 150.0f));
		heights.CreateMountain(center, numbers.Float(-15.0f, 25.0f), numbers.Float(0.3f, 1.4f));
		LogAll("CreateMountain", terrain);

		const unsigned int left = numbers.UInt(20, 120);
		const unsigned int top = numbers.UInt(20, 120);
		const unsigned int right = left + numbers.UInt(1, 100);
		const unsigned int bottom = top + numbers.UInt(1, 100);
		float max;
		float min;
		heights.GetMaxAndMinLevelHeight(left, top, right, bottom, max, min);
		LogValue("GetMaxAndMinLevelHeight", max);
		LogValue("GetMaxAndMinLevelHeight", min);
		getMaxAndMinHeight(&heights, left, top, right, bottom, max, min);
		LogValue("GetMaxAndMinHeight", max);
		LogValue("GetMaxAndMinHeight", min);

		heights.FlattenPath(TVector2(numbers.Float(60.0f, 190.0f), numbers.Float(60.0f, 190.0f)),
		                    TVector2(numbers.Float(60.0f, 190.0f), numbers.Float(60.0f, 190.0f)), numbers.UInt(1, 12),
		                    numbers.UInt(0, 5));
		LogAll("FlattenPath", terrain);
		if (i % 5 == 0)
		{
			heights.FlattenRegion(left, top, right, bottom);
			LogAll("FlattenRegion", terrain);
		}
	}
}

void LogNewTerrain()
{
	using Heights = ASimJPHeightField;
	Numbers numbers(13);
	GameTerrain terrain;
	ASimJPHeightField& heights = terrain.GetHeights();
	for (unsigned int i = 0; i < 120; ++i)
	{
		if (i % 8 == 0)
		{
			Generate(terrain, 60 + i);
			for (int road = 0; road < 30; ++road)
				terrain.PlaceRoad(numbers.UInt(0, SIZE), numbers.UInt(0, SIZE));
		}
		const unsigned int left = numbers.UInt(5, 140);
		const unsigned int top = numbers.UInt(5, 140);
		const unsigned int right = left + numbers.UInt(5, 100);
		const unsigned int bottom = top + numbers.UInt(5, 100);
		const auto type = static_cast<Heights::TERRAIN_TYPE>(i % 4);
		const float height = type == Heights::TERRAIN_TYPE_LAKE            ? numbers.Float(-7.0f, -1.0f)
		                     : type == Heights::TERRAIN_TYPE_SHALLOW_WATER ? numbers.Float(-4.0f, 0.0f)
		                                                                   : numbers.Float(1.0f, 28.0f);
		heights.CreateTerrain(type, left, top, right, bottom, height, numbers.Float(0.5f, 3.2f));
		std::vector<float> blend;
		for (unsigned int z = top; z <= bottom; ++z)
			blend.insert(blend.end(),
			             {static_cast<float>(heights.GetBlendXStart(z)), static_cast<float>(heights.GetBlendXEnd(z))});
		for (unsigned int x = left; x <= right; ++x)
			blend.insert(blend.end(),
			             {static_cast<float>(heights.GetBlendZStart(x)), static_cast<float>(heights.GetBlendZEnd(x))});
		LogValues("CalcBlendArea", blend);
		LogAll(("CreateTerrain " + std::to_string(type)).c_str(), terrain);
	}
}

struct Region
{
	explicit Region(Numbers& numbers, int minSize = 1, int maxSize = 90)
	    : left(numbers.UInt(10, 150)), top(numbers.UInt(10, 150)), right(left + numbers.UInt(minSize, maxSize)),
	      bottom(top + numbers.UInt(minSize, maxSize))
	{
	}
	unsigned int left;
	unsigned int top;
	unsigned int right;
	unsigned int bottom;
};

void PlaceThings(ASimJPTerrain& terrain, Numbers& numbers)
{
	const auto place = [&](const char* name, const auto& action)
	{
		const Region region(numbers, 1, 40);
		action(region.left, region.top, region.right, region.bottom);
		LogSections(name, terrain);
	};
	place("PlaceBuildingRegion", [&](auto... sides) { terrain.PlaceBuildingRegion(sides..., true); });
	place("PlaceBuildingRegion", [&](auto... sides) { terrain.PlaceBuildingRegion(sides..., false); });
	place("PlaceBuildingRegion",
	      [&](auto... sides)
	      {
		      ATerrainFootprintObstructionData footprint;
		      for (auto& column : footprint.m_aucObstructed)
		      {
			      for (unsigned char& obstructed : column)
				      obstructed = static_cast<unsigned char>(numbers.Int(0, 2));
		      }
		      terrain.PlaceBuildingRegion(sides..., footprint);
	      });
	for (int shape = 0; shape < 3; ++shape)
	{
		const unsigned int left = numbers.UInt(1, 25) * 8;
		const unsigned int top = numbers.UInt(1, 25) * 8;
		terrain.PlaceBuildingRegionFreeHigh(left, top, left + 16, top + 16, shape);
		LogSections("PlaceBuildingRegionFreeHigh", terrain);
	}
	place("PlaceBuildingOverFence", [&](auto... sides) { terrain.PlaceBuildingOverFence(sides...); });
	place("PlaceTreeRegion", [&](auto... sides) { terrain.PlaceTreeRegion(sides..., true); });
	place("PlaceTreeRegion", [&](auto... sides) { terrain.PlaceTreeRegion(sides..., false); });
	place("ClearRegion", [&](auto... sides) { terrain.ClearRegion(sides...); });
	place("ClearRegionLeaveFence", [&](auto... sides) { terrain.ClearRegionLeaveFence(sides...); });
	place("ClearTreesInRegion", [&](auto... sides) { terrain.ClearTreesInRegion(sides...); });
	terrain.PlaceBuilding(numbers.UInt(0, SIZE), numbers.UInt(0, SIZE));
	terrain.PlaceRoad(numbers.UInt(0, SIZE), numbers.UInt(0, SIZE));
	terrain.PlaceSafariPoint(numbers.UInt(0, SIZE), numbers.UInt(0, SIZE));
	LogSections("things", terrain);
	for (int i = 0; i < 20; ++i)
		terrain.SetUIFlags(numbers.UInt(0, SIZE), numbers.UInt(0, SIZE), numbers.UInt(0, 23));
	LogSections("SetUIFlags", terrain);
	const Region region(numbers);
	terrain.RefreshGrassFlags(region.left, region.top, region.right, region.bottom);
	LogSections("RefreshGrassFlags", terrain);
	terrain.AddFlags(region.left, region.top, 0x80000001);
	LogSections("AddFlags", terrain);
}

void LogPositions(ASimJPTerrain& terrain, Numbers& numbers)
{
	std::vector<float> values;
	const auto add = [&](auto value) { values.push_back(static_cast<float>(value)); };
	for (int i = 0; i < 3000; ++i)
	{
		const unsigned int x = numbers.UInt(0, SIZE + 10);
		const unsigned int z = numbers.UInt(0, SIZE + 10);
		add(terrain.IsPositionValid(x, z));
		add(terrain.GetUIFlags(x, z));
		add(terrain.IsGrass(x, z));
		add(terrain.IsWater(x, z));
		add(terrain.IsRoad(x, z));
		add(terrain.IsFence(x, z));
		add(terrain.IsTree(x, z));
		add(terrain.IsSafariPoint(x, z));
		add(terrain.IsBuilding(x, z));
		add(terrain.IsObstructedBuilding(x, z));
		add(terrain.IsObstructed(x, z));
	}
	LogValues("positions", values);

	values.clear();
	for (int i = 0; i < 3000; ++i)
	{
		const unsigned int x = numbers.UInt(0, SIZE - 1);
		const unsigned int z = numbers.UInt(0, SIZE - 1);
		add(terrain.IsLand(x, z));
		add(terrain.IsCoast(x, z));
		add(terrain.GetShadow(x, z));
		add(terrain.GetFlags(x, z) & 0xFFFFFF);
		add(terrain.GetFlags(x, z) >> 24);
	}
	LogValues("positions inside", values);

	values.clear();
	for (int i = 0; i < 3000; ++i)
	{
		TVector3 position(numbers.Float(0.0f, SIZE - 2.0f), numbers.Float(-30.0f, 10.0f),
		                  numbers.Float(0.0f, SIZE - 2.0f));
		TVector3 lod = position;
		terrain.GetHeightWithOffset(position);
		values.insert(values.end(), {position.x, position.y, position.z});
		terrain.GetLODHeightWithOffset(lod);
		values.insert(values.end(), {lod.x, lod.y, lod.z});
	}
	LogValues("GetHeightWithOffset", values);

	values.clear();
	for (int i = 0; i < 1000; ++i)
	{
		TVector2 flat(numbers.Float(-50.0f, SIZE + 50.0f), numbers.Float(-50.0f, SIZE + 50.0f));
		TVector3 position(flat.x, numbers.Float(-30.0f, 10.0f), flat.y);
		int x = numbers.Int(-50, SIZE + 50);
		int z = numbers.Int(-50, SIZE + 50);
		add(terrain.ClampPositionToTerrain(x, z));
		add(terrain.ClampPositionToTerrain(flat));
		add(terrain.ClampPositionToTerrain(position));
		values.insert(values.end(), {static_cast<float>(x), static_cast<float>(z), flat.x, flat.y, position.x,
		                             position.y, position.z});
		unsigned char cellX = 0;
		unsigned char cellZ = 0;
		terrain.ConvertPosToUISquareCoords(x, z, cellX, cellZ);
		terrain.ConvertUISquareCoordsToPos(cellX, cellZ, x, z);
		values.insert(values.end(), {static_cast<float>(cellX), static_cast<float>(cellZ), static_cast<float>(x),
		                             static_cast<float>(z)});
	}
	LogValues("ClampPositionToTerrain", values);

	values.clear();
	for (int i = 0; i < 300; ++i)
	{
		const TVector3 start(numbers.Float(80.0f, 170.0f), numbers.Float(-45.0f, 0.0f), numbers.Float(80.0f, 170.0f));
		TVector3 direction(numbers.Float(-1.0f, 1.0f), numbers.Float(-0.1f, 1.0f), numbers.Float(-1.0f, 1.0f));
		direction.Normalise();
		add(terrain.CalcTerrainIntersectDist(start, direction, numbers.Float(5.0f, 80.0f)));
	}
	LogValues("CalcTerrainIntersectDist", values);
}

void LogRegions(ASimJPTerrain& terrain, Numbers& numbers)
{
	std::vector<float> values;
	const auto add = [&](auto value) { values.push_back(static_cast<float>(value)); };
	for (int i = 0; i < 2000; ++i)
	{
		const Region r(numbers, 1, i % 2 == 0 ? 20 : 90);
		add(terrain.IsRoadInRegion(r.left, r.top, r.right, r.bottom));
		add(terrain.IsRoadInRegionFast(r.left, r.top, r.right, r.bottom));
		add(terrain.IsBuildingInRegion(r.left, r.top, r.right, r.bottom));
		add(terrain.IsObstructedInRegion(r.left, r.top, r.right, r.bottom));
		add(terrain.IsObstructedInRegion(r.right, r.bottom, r.left, r.top));
	}
	LogValues("regions", values);

	values.clear();
	for (int i = 0; i < 3000; ++i)
	{
		float visibility = -1.0f;
		const unsigned int startX = numbers.UInt(0, SIZE);
		const unsigned int startZ = numbers.UInt(0, SIZE);
		add(terrain.IsLineObstructed(startX, startZ, numbers.UInt(0, SIZE), numbers.UInt(0, SIZE), &visibility,
		                             numbers.Int(0, 2) != 0, numbers.Int(0, 2) != 0));
		add(visibility);
		add(terrain.IsLineObstructed(startX, startZ, startX + numbers.UInt(0, 9), startZ, nullptr, false, false));
	}
	LogValues("IsLineObstructed", values);

	values.clear();
	for (int i = 0; i < 1500; ++i)
	{
		const Region r(numbers, 1, 30);
		add(terrain.IsSafeToPlaceStructure(r.left, r.top, r.right, r.bottom));
		add(terrain.IsSafeToPlaceStructure(r.right, r.bottom, r.left, r.top));
	}
	LogValues("IsSafeToPlaceStructure", values);

	std::vector<float> cells;
	values.clear();
	for (int i = 0; i < 1500; ++i)
	{
		const TVector2 center(numbers.Float(110.0f, 150.0f), numbers.Float(110.0f, 150.0f));
		const float height = numbers.Float(-2.0f, 12.0f);
		const float slope = numbers.Float(0.5f, 3.2f);
		const unsigned int width = numbers.UInt(1, 30);
		const unsigned int depth = numbers.UInt(1, 30);
		add(terrain.IsSafeToLevelSquareRegion(center, width, depth, height, slope));
		for (int cell = 0; cell < 10; ++cell)
		{
			const unsigned int x = numbers.UInt(60, 200);
			const unsigned int z = numbers.UInt(60, 200);
			cells.push_back(terrain.IsSafeToLevelSquareRegionUI(x, z, center, width, depth, height, slope));
			cells.push_back(terrain.IsSafeToLevelCircleRegionUI(x, z, center, numbers.Float(1.0f, 30.0f),
			                                                    numbers.Float(1.0f, 30.0f), height, slope));
		}
	}
	LogValues("IsSafeToLevelSquareRegion", values);
	LogValues("IsSafeToLevel...UI", cells);

	values.clear();
	for (int i = 0; i < 20; ++i)
	{
		const Region r(numbers, 20, 90);
		add(terrain.GetTerrainScore(r.left, r.top, r.right, r.bottom));
	}
	LogValues("GetTerrainScore", values);
}

// Functions that nothing calls and that are private: what kind of ground a height is.
void LogHeightKinds()
{
	GameTerrain terrain;
	Numbers numbers(17);
	std::vector<float> values;
	for (int i = 0; i < 500; ++i)
	{
		const float height = i % 50 == 0 ? static_cast<float>(i / 50 - 2) : numbers.Float(-4.0f, 8.0f);
		const float limit = numbers.Float(-4.0f, 8.0f);
		const float range = numbers.Float(0.0f, 3.0f);
		for (const char* name :
		     {"?IsOnLand@ASimJPTerrain@@AAE_NM@Z", "?IsUnderWater@ASimJPTerrain@@AAE_NM@Z",
		      "?IsCloseToWater@ASimJPTerrain@@AAE_NM@Z", "?IsBetweenDeepWaterAndHills@ASimJPTerrain@@AAE_NM@Z"})
		{
			const auto function = reinterpret_cast<bool(__thiscall*)(ASimJPTerrain*, float)>(GetPrivateFunction(name));
			values.push_back(function(&terrain, height));
		}
		for (const char* name : {"?IsMountainHeight@ASimJPTerrain@@AAE_NMM@Z", "?IsSteep@ASimJPTerrain@@AAE_NMM@Z"})
		{
			const auto function =
			    reinterpret_cast<bool(__thiscall*)(ASimJPTerrain*, float, float)>(GetPrivateFunction(name));
			values.push_back(function(&terrain, height, limit));
		}
		for (const char* name : {"?IsHillsHeight@ASimJPTerrain@@AAE_NMMM@Z", "?IsEdgeOfHills@ASimJPTerrain@@AAE_NMMM@Z",
		                         "?IsEdgeOfMountain@ASimJPTerrain@@AAE_NMMM@Z"})
		{
			const auto function =
			    reinterpret_cast<bool(__thiscall*)(ASimJPTerrain*, float, float, float)>(GetPrivateFunction(name));
			values.push_back(function(&terrain, height, limit, range));
		}
	}
	LogValues("kinds of ground", values);
}

void LogGame()
{
	Numbers numbers(14);
	GameTerrain terrain;
	LogNumber("GetFieldUIBlocksX", terrain.GetFieldUIBlocksX());
	LogNumber("GetFieldUIBlocksZ", terrain.GetFieldUIBlocksZ());
	for (unsigned int i = 0; i < 12; ++i)
	{
		if (i % 3 == 0)
			Generate(terrain, 90 + i);
		PlaceThings(terrain, numbers);
		LogPositions(terrain, numbers);
		LogRegions(terrain, numbers);
	}
}

void LogContents()
{
	std::vector<float> values;
	const auto add = [&](auto value) { values.push_back(static_cast<float>(value)); };
	for (unsigned int content = 0; content < 32; ++content)
	{
		for (const auto test :
		     {ASimJPTerrain::IsBuildingFlag, ASimJPTerrain::IsBuildingOrFenceFlag, ASimJPTerrain::IsFreeBuildingFlag,
		      ASimJPTerrain::IsUIFlagABuilding, ASimJPTerrain::IsUIFlagAObstructedBuilding,
		      ASimJPTerrain::IsUIFlagAPartiallyObstructedBuilding, ASimJPTerrain::IsUIFlagATree,
		      ASimJPTerrain::IsUIFlagRoad, ASimJPTerrain::IsUIFlagWater})
			add(test(content));
	}
	Numbers numbers(15);
	for (int i = 0; i < 100; ++i)
	{
		const unsigned int flags = numbers.UInt(0, 0x7FFFFFFF) * 2;
		add(ASimJPTerrain::GetTLUIFromFlags(flags));
		add(ASimJPTerrain::GetTRUIFromFlags(flags));
		add(ASimJPTerrain::GetBLUIFromFlags(flags));
		add(ASimJPTerrain::GetBRUIFromFlags(flags));
	}
	LogValues("contents", values);
}

template <class Terrain> void LogPrecache(unsigned int seed)
{
	TestTerrain<Terrain> terrain;
	Generate(terrain, seed);
	Numbers numbers(16);
	for (int i = 0; i < 100; ++i)
		terrain.SetUIFlags(numbers.UInt(0, SIZE), numbers.UInt(0, SIZE), numbers.UInt(0, 23));
	for (int i = 0; i < 3; ++i)
	{
		terrain.m_oShader.m_bHighEnd = i < 2;
		terrain.m_oMesh.m_bCanLock = i == 0;
		terrain.m_bPrecache = true;
		terrain.Precache();
		LogSections("Precache", terrain);
	}
	// At other levels of detail.
	for (unsigned int lod = 0; lod < 4; ++lod)
	{
		std::byte memory[0x400] = {};
		terrain.ComputeStrataBuffer(reinterpret_cast<TStrataFieldBuffer&>(memory), 5, 6 + lod, lod, 0xFF);
		LogBytes("ComputeStrataBuffer", memory, sizeof(memory));
		std::memset(memory, 0, sizeof(memory));
		terrain.ComputeShadowBuffer(reinterpret_cast<TShadowFieldBuffer&>(memory), 5, 6 + lod, lod, 0xFF);
		LogBytes("ComputeShadowBuffer", memory, sizeof(memory));
		static_cast<TTerrainInterface&>(terrain).ComputeAuxBuffer(5, lod);
	}
	LogSections("ComputeAuxBuffer", terrain);
}

} // namespace

void LogTerrain(TKernelInterface& kernel, const std::string& folder)
{
	LogContents();
	LogHeightKinds();
	LogGeneration(kernel, folder);
	LogLevelling();
	LogShaping();
	LogNewTerrain();
	LogGame();
	for (unsigned int seed : {1u, 5u})
	{
		LogPrecache<ASimJPTerrain>(seed);
		LogPrecache<ASimJPPrevTerrain>(seed);
	}
}

} // namespace jpog::test
