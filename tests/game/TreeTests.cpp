// ATreeManager. A program of its own, as the other tests replace the trees.

#include "game/AAnimatableObject.h"
#include "game/AFireParticles.h"
#include "game/AModel.h"
#include "game/ATreeManager.h"
#include "game/ATreeSceneNode.h"
#include "game/ParticlePark.h"
#include "game/TestDinosaur.h"
#include "game/TestSoundManager.h"
#include "game/TestWeatherLink.h"
#include "game/TreeHelpers.h"
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/lineshader/TLineShader.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TScene.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <filesystem>
#include <string>
#include <vector>

using doctest::Approx;
using jpog::test::g_aChannels;
using Toshi::TCString;
using Toshi::TQuaternion;
using Toshi::TVector3;
using Trees = ATreeManager;

namespace jpog::test
{

struct TreeAccess
{
	static unsigned char& GetDensity(Trees& trees, unsigned int x, unsigned int z) // in cells
	{
		return trees.m_aDensities[x + z * static_cast<std::size_t>(trees.m_uiDensityWidth)];
	}
	static unsigned char GetSteepness(Trees& trees, unsigned int section) { return trees.m_aSteepness[section]; }
	static TreeCell& GetCell(Trees& trees, int x, int z)
	{
		return trees.m_aCells[static_cast<std::size_t>(x + z * 32)];
	}
	static Toshi::TQList<Trees::ATreeNode>& Fill(Trees& trees, int x, int z) // a section
	{
		const auto cell = static_cast<unsigned int>(x + z * 32);
		trees.FillCache(static_cast<unsigned int>(x), static_cast<unsigned int>(z), cell);
		return trees.m_pTrees[cell];
	}
	static void Show(Trees& trees, int x, int z) { trees.m_aVisibleCells.push_back(static_cast<unsigned>(x + z * 32)); }
	static std::list<TreeAnimation>& GetAnimations(Trees& trees) { return trees.m_oAnimations; }
	static std::list<BurningTrees>& GetBurning(Trees& trees) { return trees.m_oBurningTrees; }
	static std::size_t CountVisible(Trees& trees) { return trees.m_aVisibleCells.size(); }
	static int CountFree(Trees& trees)
	{
		int count = 0;
		for (auto tree = trees.m_oFreeNodes.Begin(); tree != trees.m_oFreeNodes.End(); ++tree)
			++count;
		return count;
	}
	static const TCString& GetName(Trees& trees, int type) { return trees.m_asNames[type]; }
	static float GetSway(Trees& trees, int type) { return trees.m_afSways[type]; }
	static const std::vector<unsigned char>& GetGroup(Trees& trees, int group) { return trees.m_aGroupTypes[group]; }
	static bool Update(Trees& trees, float time) { return trees.OnUpdate(time); }
	static void UpdateDinos(Trees& trees, float time) { trees.UpdateDinos(time); }
	static void CreateDensityBuffer(Trees& trees) { trees.CreateDensityBuffer(); }
	static void TurnPacked(Trees& trees, TQuaternion& rotation, signed char angle)
	{
		trees.QuickRotateQuatAroundPOSZPackedAngle(rotation, angle);
	}
	static void Turn(Trees& trees, TQuaternion& rotation, float angle)
	{
		trees.QuickRotateQuatAroundPOSZ(rotation, angle);
	}
};

} // namespace jpog::test

using Access = jpog::test::TreeAccess;

namespace
{

const char* const NAMES[] = {"jpalms",   "jpalmm",   "jpalml",   "tallpalm", "cocopalm", "greepalm",
                             "sagopalm", "chkferns", "chkfernm", "chkfernl", "treefrns", "treefrnm",
                             "treefrnl", "paleojp",  "paleocyc", "dpalml"};

std::string MakeSettings()
{
	std::string names;
	std::string ones;
	for (const char* name : NAMES)
	{
		names += std::string(name) + ", ";
		ones += "0.5, ";
	}
	return "GroupSizes { Palm = 3; Fern = 0; Other = 2; }\nType1TreeNames = { " + names +
	       "};\nType2TreeNames = { fernsm, };\nPalmGroup = { jpalms, TALLPALM, fernsm, };\nFernGroup = { };\n"
	       "OtherGroup = { dpalml, sagopalm, };\nType1SwayMags = { 1.5, -1.0, " +
	       ones + "};\nType1RadiusMags = { " + ones + "0.5, 0.5, };\n";
}

// Two points in each cell of a quarter of the tile, which have trees from about 40 % of the density on.
std::string MakeDistribution()
{
	std::string text = "[Distribution]\nBubbles=128\nAesBubbles=0\nTotalNoOFRadii=256\n";
	int number = 0;
	for (int cell = 0; cell < 64; ++cell)
		for (const int place : {2, 6})
		{
			const std::string name = "P" + std::to_string(number++) + " ";
			text += name + "Radius=1.0\n" + name + "MinSep=2.0\n" + name + "MinRadial=2.0\n" + name +
			        "Pos=" + std::to_string(cell % 8 * 8 + place) + ".0 " + std::to_string(cell / 8 * 8 + place) +
			        ".0\n" + name + "NoOfDensitys=2\n" + name + "Density0=20\n" + name + "Density1=0\n" + name +
			        "Radius0=1.0\n" + name + "Radius1=0.0\n";
		}
	return text;
}

int Count(Toshi::TQList<Trees::ATreeNode>& trees)
{
	int count = 0;
	for (auto tree = trees.Begin(); tree != trees.End(); ++tree)
		++count;
	return count;
}

#if JPOG_TEST_TERRAIN

// The renderer finds these by name, so the linker would drop them.
struct RendererClasses
{
	RendererClasses() { REQUIRE(Toshi::TClass::Find("TLineShaderHAL", nullptr) == &Toshi::TLineShaderHAL::m_sClass); }
};

// Sees 45 degrees to each side.
class ConeContext : public jpog::test::FakeRenderContext
{
public:
	explicit ConeContext(Toshi::TRenderInterface& renderer) : FakeRenderContext(renderer)
	{
		SetProjectionParameters({512.0f, 384.0f, 384.0f, 384.0f, 1.0f, 200.0f});
		constexpr float HALF = 0.707106769f;
		m_aViewPlanes[0].Set(-HALF, 0.0f, -HALF, 0.0f);
		m_aViewPlanes[1].Set(HALF, 0.0f, -HALF, 0.0f);
		m_aViewPlanes[2].Set(0.0f, -HALF, -HALF, 0.0f);
		m_aViewPlanes[3].Set(0.0f, HALF, -HALF, 0.0f);
		m_aViewPlanes[4].Set(0.0f, 0.0f, -1.0f, -1.0f);
		m_aViewPlanes[5].Set(0.0f, 0.0f, 1.0f, 200.0f);
	}
};

// 128x128 metres, 2 metres above the sea.
struct TreePark : RendererClasses, jpog::test::ParticlePark
{
	TreePark()
	{
		for (const char* name : NAMES)
			folder.Write(("Data/Models/" + std::string(name) + ".tmd").c_str(),
			             jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		folder.Write("Data/Trees.ini", jpog::test::ToBytes(MakeSettings()));
		folder.Write("Data/TreeDist.ini", jpog::test::ToBytes(MakeDistribution()));
		terrain->SetCliff(0, 2.0f);
		jpog::test::g_pParkContext = &context;
		jpog::test::g_oRandom.SetSeed(1);
		g_aChannels.clear();
		old = AParkManager::GetTreeManager();
		trees = static_cast<Trees*>(GetScheduler().CreateTask(Trees::m_sClass, nullptr));
		jpog::test::ParkManagerAccess::SetTreeManager(trees);
		REQUIRE(trees->Create());
	}
	~TreePark()
	{
		GetScheduler().DestroyTask(*trees);
		GetScheduler().Update();
		jpog::test::ParkManagerAccess::SetTreeManager(old);
		jpog::test::g_pParkContext = nullptr;
	}
	bool IsTree(unsigned int x, unsigned int z) { return terrain->Get().IsTree(x, z); }

	Trees* old;
	Trees* trees;
};

#endif

} // namespace

#if JPOG_TEST_TERRAIN

TEST_CASE("ATreeManager: its file, and trees for buildings")
{
	TreePark park;
	Trees& trees = *park.trees;
	CHECK(Access::GetName(trees, 4) == "cocopalm");
	CHECK(Access::GetSway(trees, 0) == 1.0f); // clipped
	CHECK(Access::GetSway(trees, 1) == 0.0f);
	CHECK(Access::GetSway(trees, 2) == 0.5f);
	CHECK(Access::GetGroup(trees, Trees::TREEGROUP(0)) == std::vector<unsigned char>{3, 3, 3}); // all its last tree
	CHECK(Access::GetGroup(trees, 1).empty());
	CHECK(Access::GetGroup(trees, 2) == std::vector<unsigned char>{6, 6});
	CHECK(trees.GetTreeGroupEnum("PALM") == 0);
	CHECK(trees.GetTreeGroupEnum("Other") == 2);
	CHECK(trees.GetTreeGroupEnum("jpalms") == Trees::TREEGROUP_NONE);
	CHECK(Trees::GetLightingNode() == nullptr);

	const TVector3 position(1.0f, 2.0f, 3.0f);
	const std::unique_ptr<Trees::ATreeNode> palm(trees.CreateTreeNodeFromGroup(Trees::TREEGROUP(0), 5, position));
	CHECK(palm->m_uiType == 3);
	CHECK(palm->m_vPosition == position);
	CHECK(palm->m_oRotation.x == Approx(0.70710677f)); // upright
	CHECK(palm->m_fScale == 1.0f);
	const std::unique_ptr<Trees::ATreeNode> named(trees.CreateTreeNodeByTreeName("SagoPalm", position));
	CHECK(named->m_uiType == 6);
	CHECK(named->m_oRotation.w == 1.0f);
	const std::unique_ptr<Trees::ATreeNode> fern(trees.CreateTreeNodeByTreeName("fernsm", position));
	CHECK(fern->m_uiType == 0);
	CHECK(trees.CreateTreeNodeByTreeName("oak", position) == nullptr);
}

TEST_CASE("ATreeManager: the density of placed and removed trees")
{
	TreePark park;
	Trees& trees = *park.trees;
	CHECK(Access::GetDensity(trees, 5, 5) == 255); // until Initialise
	trees.ReduceEntireDensity(255, false);
	CHECK(Access::GetDensity(trees, 15, 15) == 0);

	trees.PlaceTrees(40, 40, Trees::TREETYPE_PALEO);
	CHECK(park.terrain->Get().GetUIFlags(40, 40) == ASimJPTerrain::s_uiPaleoTree);
	CHECK(Access::GetDensity(trees, 5, 5) == 127);
	CHECK(Access::GetDensity(trees, 4, 5) == 20);
	CHECK(Access::GetDensity(trees, 5, 6) == 20);
	CHECK(Access::GetDensity(trees, 4, 4) == 12);
	CHECK(Access::GetDensity(trees, 7, 5) == 0);
	trees.PlaceTrees(48, 40, Trees::TREETYPE_MODERN);
	CHECK(Access::GetDensity(trees, 5, 5) == 147);
	trees.PlaceTrees(0, 0, Trees::TREETYPE_MODERN); // has fewer neighbours
	CHECK(Access::GetDensity(trees, 0, 0) == 127);
	CHECK(Access::GetDensity(trees, 1, 1) == 12);

	// Each cell counts at the place of another one: here those of the second row.
	Access::GetDensity(trees, 0, 2) = 255;
	CHECK(trees.GetTreeMagnitude(44, 44, 1) == 0.0f + Access::GetDensity(trees, 0, 2) / 255.0f);
	CHECK(trees.GetTreeMagnitude(100, 100, 10) == 0.0f);

	trees.RemoveTrees(48, 40);
	CHECK(Access::GetDensity(trees, 6, 5) == 0);
	CHECK(Access::GetDensity(trees, 5, 5) == 107); // 20 twice
	CHECK(Access::GetDensity(trees, 7, 5) == 0);
	CHECK(park.IsTree(48, 40));       // until the animation ends
	CHECK_FALSE(park.IsTree(40, 40)); // lost its flag, as the cells to the right had no density left

	trees.PlaceTrees(40, 40, Trees::TREETYPE_MODERN);
	trees.ReduceDensity(40, 40, 200);
	CHECK(Access::GetDensity(trees, 5, 5) == 34);
	CHECK(park.IsTree(40, 40));
	trees.ReduceDensity(40, 40, 50);
	CHECK(Access::GetDensity(trees, 5, 5) == 0);
	CHECK_FALSE(park.IsTree(40, 40));
	trees.IncreaseEntireDensity(200, true);
	trees.IncreaseEntireDensity(200, true);
	CHECK(Access::GetDensity(trees, 5, 5) == 255);
}

TEST_CASE("ATreeManager: the trees of a section")
{
	TreePark park;
	Trees& trees = *park.trees;
	trees.ReduceEntireDensity(255, false);
	trees.PlaceTrees(40, 40, Trees::TREETYPE_MODERN);
	trees.PlaceTrees(40, 48, Trees::TREETYPE_PALEO);
	const int numFree = Access::CountFree(trees);
	CHECK(numFree == 3200);

	auto& modern = Access::Fill(trees, 2, 2);
	CHECK(Count(modern) == 2);
	CHECK(Access::CountFree(trees) == numFree - 2);
	for (auto tree = modern.Begin(); tree != modern.End(); ++tree)
	{
		CHECK(tree->m_uiType < 8);
		CHECK(tree->m_vPosition.x >= 40.0f);
		CHECK(tree->m_vPosition.x < 48.0f);
		CHECK(tree->m_vPosition.y == -2.0f);
		CHECK(tree->m_oRotation.Magnitude() == Approx(1.0f).epsilon(0.01));
	}
	auto& paleo = Access::Fill(trees, 2, 3);
	REQUIRE(Count(paleo) == 2);
	CHECK(paleo.Begin()->m_uiType >= 8);
	CHECK(paleo.Begin()->m_uiType < 16);

	TVector3 position;
	CHECK_FALSE(trees.GetType1PointInRegion(80, 80, 127, 127, position));
	CHECK_FALSE(trees.GetNextType1PointInRegion(position));

	trees.SetInvalidColour(44, 44);
	CHECK((modern.Begin()->m_uiType & 0x80) != 0);
	trees.ResetInvalidColour();
	CHECK((modern.Begin()->m_uiType & 0x80) == 0);
	trees.SetInvalidColour(100, 100); // not in the cache
	trees.ResetInvalidColour();

	trees.ResetCachePos(0, 0, true); // another section
	CHECK(Count(modern) == 2);
	trees.ResetCachePos(40, 40, true);
	CHECK(Count(modern) == 0);
	trees.ResetCacheRegion(4u - 10u, 40, 48, 56, true); // too close to the edge
	CHECK(Count(paleo) == 2);
	trees.ResetEntireCache();
	CHECK(Count(paleo) == 0);
	CHECK(Access::CountFree(trees) == numFree);

	// Less dense ground has fewer trees.
	trees.ReduceDensity(40, 40, 60);
	CHECK(Count(Access::Fill(trees, 2, 2)) == 0);
	trees.OnDeactivate();
	CHECK_FALSE(Access::GetCell(trees, 2, 2).isFilled);
}

TEST_CASE("ATreeManager: trees in a region")
{
	TreePark park;
	Trees& trees = *park.trees;
	// Of section 2, 2 it looks at the cell at the bottom left, of section 3, 3 at the one at the top right.
	trees.IncreaseEntireDensity(255, false);
	for (unsigned int z = 32; z < 64; z += 8)
		for (unsigned int x = 32; x < 64; x += 8)
			park.terrain->Get().SetUIFlags(x, z, ASimJPTerrain::s_uiModernTree);
	const int first = Count(Access::Fill(trees, 2, 2));
	const int second = Count(Access::Fill(trees, 3, 3));
	REQUIRE(first == 8);
	REQUIRE(second == 8);
	TVector3 position;
	int count = 0;
	for (bool isFound = trees.GetType1PointInRegion(32, 32, 63, 63, position); isFound;
	     isFound = trees.GetNextType1PointInRegion(position))
	{
		++count;
		CHECK(position.x >= 32.0f);
		CHECK(position.x < 64.0f);
	}
	CHECK(count == first + second);
}

TEST_CASE("ATreeManager: growing and removed trees")
{
	TreePark park;
	Trees& trees = *park.trees;
	trees.ReduceEntireDensity(255, false);
	trees.PlaceTrees(40, 40, Trees::TREETYPE_MODERN);
	auto& list = Access::Fill(trees, 2, 2);
	REQUIRE(Access::GetAnimations(trees).size() == 1);
	Access::Update(trees, 0.5f);
	const float growing = list.Begin()->m_fScale;
	CHECK(growing == Approx(1.0f - Toshi::TMath::Gain(0.75f, 1.0f - 0.5f / 1.5f) * Toshi::TMath::Cos(4.0f)));
	Access::Update(trees, 1.5f);
	CHECK(list.Begin()->m_fScale == 1.0f);
	CHECK(Access::GetAnimations(trees).empty());

	trees.RemoveTrees(40, 40);
	trees.ApplyAnimation(40, 40, Trees::TREEANIMATION_UNIT, -1.0f, TVector3::VEC_ZERO, TVector3::VEC_POSZ, 1.0f);
	REQUIRE(Access::GetAnimations(trees).size() == 2); // it goes on being removed
	Access::GetAnimations(trees).pop_back();
	Access::Update(trees, 0.15f);
	CHECK(list.Begin()->m_fScale == Approx(1.4f));
	Access::Update(trees, 0.225f);
	CHECK(list.Begin()->m_fScale == Approx(1.15f));
	CHECK(park.IsTree(40, 40));
	Access::Update(trees, 0.5f);
	CHECK_FALSE(park.IsTree(40, 40));
	CHECK(Count(list) == 0);
	CHECK(Access::GetAnimations(trees).empty());

	for (unsigned int i = 0; i < 30; ++i)
		trees.ApplyAnimation(i * 8, 0, Trees::TREEANIMATION_GROW, 2.0f, TVector3::VEC_ZERO, TVector3::VEC_POSZ, 0.0f);
	CHECK(Access::GetAnimations(trees).size() == 25);
	CHECK(Access::GetAnimations(trees).front().strength == 2.0f);
}

TEST_CASE("ATreeManager: something walks past trees")
{
	TreePark park;
	Trees& trees = *park.trees;
	trees.ReduceEntireDensity(255, false);
	park.terrain->Get().SetUIFlags(40, 40, ASimJPTerrain::s_uiModernTree);
	trees.IncreaseEntireDensity(255, false);
	park.CreateSystem();
	auto& list = Access::Fill(trees, 2, 2);
	REQUIRE(Count(list) == 2);
	for (auto tree = list.Begin(); tree != list.End(); ++tree)
		tree->m_uiType = 2; // it sways
	Access::Show(trees, 2, 2);

	// One of them is at 42, 42, the other one too far away.
	trees.ApplyAnimation(40, 40, Trees::TREEANIMATION_UNIT, -1.0f, TVector3(41.0f, 0.0f, 42.0f), TVector3::VEC_POSZ,
	                     1.0f);
	Access::Update(trees, 0.1f);
	REQUIRE(Access::GetAnimations(trees).size() == 1);
	const jpog::TreeAnimation& animation = Access::GetAnimations(trees).front();
	CHECK(animation.strength == 0.6f);
	CHECK(std::ranges::count_if(animation.knockTimes, [](float time) { return time >= 0.0f; }) == 1);
	REQUIRE(g_aChannels.size() == 1);
	Access::Update(trees, 0.5f);
	float difference = 0.0f;
	const TQuaternion& first = list.Begin()->m_oRotation;
	const TQuaternion still = jpog::GetLeaningTree(0.70710677f, TVector3(-1.0f, 0.0f, 0.0f), 0.0f, 0.0f);
	for (auto tree = list.Begin(); tree != list.End(); ++tree)
	{
		TQuaternion expected = still;
		Access::TurnPacked(trees, expected, tree->m_iDirection);
		difference += Toshi::TMath::Abs(expected.x - tree->m_oRotation.x) +
		              Toshi::TMath::Abs(expected.y - tree->m_oRotation.y) +
		              Toshi::TMath::Abs(expected.z - tree->m_oRotation.z);
	}
	CHECK(first.Magnitude() == Approx(1.0f).epsilon(0.01));
	CHECK(difference > 0.05f);
	CHECK(difference < 1.0f);
	Access::Update(trees, 2.0f);
	CHECK(Access::GetAnimations(trees).empty());
	CHECK(g_aChannels.size() == 1); // only once
}

TEST_CASE("ATreeManager: trees lean with the wind")
{
	TreePark park;
	Trees& trees = *park.trees;
	park.terrain->Get().SetUIFlags(40, 40, ASimJPTerrain::s_uiModernTree);
	jpog::test::g_fWind = 1.0f; // along z
	auto& list = Access::Fill(trees, 2, 2);
	Access::Show(trees, 2, 2);
	REQUIRE(Count(list) == 2);
	list.Begin()->m_uiType = 0;
	const TQuaternion made = list.Begin()->m_oRotation;
	trees.ApplyGlobalAnimation(0.0f, Trees::TREEGLOBALANIMATION_NONE, 1.0f);
	CHECK(list.Begin()->m_oRotation.x == made.x);
	Access::Update(trees, 0.1f);

	// The model stands along its z axis, which now leans by 0.6 radians.
	TVector3 up;
	list.Begin()->m_oRotation.GetVectorDirection(up);
	CHECK(list.Begin()->m_oRotation.Magnitude() == Approx(1.0f).epsilon(0.01));
	TQuaternion expected(TVector3::VEC_POSX, Toshi::TMath::HALF_PI - 0.6f);
	Access::TurnPacked(trees, expected, list.Begin()->m_iDirection);
	CHECK(list.Begin()->m_oRotation.x == Approx(expected.x));
	CHECK(list.Begin()->m_oRotation.y == Approx(expected.y));
	CHECK(list.Begin()->m_oRotation.z == Approx(expected.z));
	CHECK(list.Begin()->m_oRotation.w == Approx(expected.w));

	// Turning by a packed angle is almost the same as by the angle.
	TQuaternion packed(TVector3::VEC_POSX, 1.0f);
	TQuaternion exact = packed;
	TQuaternion full = packed;
	Access::TurnPacked(trees, packed, 100);
	Access::Turn(trees, exact, 100.0f / 127.0f * Toshi::TMath::PI);
	full.RotateAroundAxis(TVector3::VEC_POSZ, 100.0f / 127.0f * Toshi::TMath::PI);
	CHECK(packed.x == Approx(exact.x).epsilon(0.02));
	CHECK(packed.w == Approx(exact.w).epsilon(0.02));
	CHECK(exact.x == Approx(full.x));
	CHECK(exact.y == Approx(full.y));
	CHECK(exact.z == Approx(full.z));
	CHECK(exact.w == Approx(full.w));
}

TEST_CASE("ATreeManager: trees lean away from a tornado")
{
	TreePark park;
	jpog::test::g_fWind = 0.5f;
	jpog::test::g_eWeather = AWeatherManager::WEATHER_TORNADO;
	jpog::test::g_vTornado = TVector3(37.0f, 0.0f, 46.0f);
	const jpog::TreeWind wind = jpog::GetTreeWind(TVector3(40.0f, 5.0f, 50.0f));
	CHECK(wind.axis == TVector3(0.6f, 0.8f, 0.0f));
	CHECK(wind.strength == Approx(0.5f * 0.6f * 0.75f));
	CHECK(jpog::GetTreeWind(jpog::test::g_vTornado).axis == TVector3::VEC_ZERO);
	jpog::test::g_eWeather = AWeatherManager::WEATHER_NORMAL;
	CHECK(jpog::GetTreeWind(TVector3::VEC_ZERO).strength == Approx(0.5f * 0.6f * 0.5f));
}

TEST_CASE("ATreeManager: dinosaurs that eat plants learn how much forest there is")
{
	jpog::test::DinosaurPark park;
	jpog::test::TestTerrain terrain(8);
	jpog::test::ParkManagerAccess::SetTerrain(&terrain.Get());
	Trees trees;
	Access::CreateDensityBuffer(trees);
	std::vector<TestDinosaur*> herbivores;
	for (int i = 0; i < 3; ++i)
		herbivores.push_back(&park.Create("steg", TVector3(50.0f, 0.0f, 50.0f)));
	TestDinosaur& carnivore = park.Create("trex", TVector3(50.0f, 0.0f, 50.0f));
	const auto countQueued = [&]
	{
		return std::ranges::count_if(herbivores, [](TestDinosaur* dinosaur) { return dinosaur->IsTreeUpdateQueued(); });
	};
	REQUIRE_FALSE(herbivores[0]->IsCarnivore());
	REQUIRE(carnivore.IsCarnivore());

	Access::UpdateDinos(trees, 9.0f);
	CHECK(countQueued() == 0);
	Access::UpdateDinos(trees, 2.0f);
	CHECK(countQueued() == 1); // two are done at once
	CHECK_FALSE(carnivore.IsTreeUpdateQueued());
	Access::UpdateDinos(trees, 1.0f);
	CHECK(countQueued() == 0);
	jpog::test::ParkManagerAccess::SetTerrain(nullptr);
}

TEST_CASE("ATreeManager: burning trees")
{
	TreePark park;
	Trees& trees = *park.trees;
	park.CreateSystem();
	park.terrain->Get().SetUIFlags(40, 40, ASimJPTerrain::s_uiModernTree);
	Access::Fill(trees, 2, 2);
	trees.BurnTrees(40, 40);
	trees.BurnTrees(33, 47); // the same section
	REQUIRE(Access::GetBurning(trees).size() == 1);
	Access::Update(trees, 1.5f);
	const jpog::BurningTrees& burning = Access::GetBurning(trees).front();
	REQUIRE(burning.fires[1] != nullptr);
	CHECK(burning.fires[2] == nullptr); // has two trees
	Access::Update(trees, 2.5f);
	trees.ResetCachePos(40, 40, true); // while they can't be seen, they burn on
	Access::Update(trees, 1.0f);
	CHECK(burning.fires[0] != nullptr);
	Access::Update(trees, 20.0f);
	CHECK(Access::GetBurning(trees).empty());
	for (unsigned int i = 0; i < 25; ++i)
		trees.BurnTrees(i * 16, 0);
	CHECK(Access::GetBurning(trees).size() == 20);
}

TEST_CASE("ATreeManager: draws what can be seen")
{
	TreePark park;
	Trees& trees = *park.trees;
	trees.IncreaseEntireDensity(255, false);
	for (unsigned int z = 0; z < 128; z += 8)
		for (unsigned int x = 0; x < 128; x += 8)
			park.terrain->Get().SetUIFlags(x, z, ASimJPTerrain::s_uiModernTree);
	auto* scene = static_cast<Toshi::TScene*>(park.renderer.CreateResource(&Toshi::TScene::m_sClass, "scene", nullptr));
	scene->Create();
	scene->SetCurrentCamera(scene->GetDefaultCamera(Toshi::TScene::DEFCAMERA_USER));
	ConeContext context(park.renderer);
	park.renderer.SetCurrentRenderContext(&context);
	jpog::test::g_pParkContext = &context;
	const auto lookFrom = [&](float x, float z)
	{
		Toshi::TMatrix44 worldView(Toshi::TMatrix44::IDENTITY);
		worldView.SetTranslate(TVector3(-x, 2.0f, -z));
		context.SetWorldViewMatrix(worldView);
		context.SetClipFlags(0x3F);
		trees.RenderScene(*scene);
		CHECK(context.GetClipFlags() == 0x3F);
		return Access::CountVisible(trees);
	};
	const std::size_t all = lookFrom(64.0f, 0.0f);
	const std::size_t end = lookFrom(64.0f, 112.0f);
	CHECK(all > 20);
	CHECK(all <= 64);
	CHECK(end > 0);
	CHECK(end < all);
	CHECK(lookFrom(64.0f, 1000.0f) == 0);
	CHECK(trees.GetVisibleTreeCount() == 0);
	lookFrom(64.0f, 64.0f);
	CHECK(trees.GetVisibleTreeCount() > 0);
	CHECK(trees.GetVisibleTreeCount() % 2 == 0);

	// So does its node in the scene.
	lookFrom(64.0f, 1000.0f);
	Toshi::TMatrix44 worldView(Toshi::TMatrix44::IDENTITY);
	worldView.SetTranslate(TVector3(-64.0f, 2.0f, -64.0f));
	context.SetWorldViewMatrix(worldView);
	auto* node = static_cast<Toshi::ATreeSceneNode*>(
	    park.renderer.CreateResource(&Toshi::ATreeSceneNode::m_sClass, "node", nullptr));
	CHECK(node->Render(*scene));
	CHECK(Access::CountVisible(trees) > 0);
	park.renderer.SetCurrentRenderContext(&park.context);
}

TEST_CASE("ATreeManager: a new island")
{
	TreePark park;
	Trees& trees = *park.trees;
	REQUIRE(trees.Initialise());
	CHECK(Access::GetSteepness(trees, 0) == 0);
	int count = 0;
	for (unsigned int z = 0; z < 128; z += 8)
		for (unsigned int x = 0; x < 128; x += 8)
			count += park.IsTree(x, z);
	CHECK(count > 60); // most of its 256 cells are close to the 128 points
	CHECK(count < 256);

	// The preview has the same trees on the same ground.
	ASimJPHeightFieldGeneration heights(128, 128);
	for (int z = 0; z < 128; ++z)
		for (int x = 0; x < 128; ++x)
			heights.SetData(x, z, 2.0f);
	unsigned short bits[16];
	std::ranges::fill(bits, static_cast<unsigned short>(0xFFFF));
	Trees::ATreeRegionsPreview preview = {&heights, 0, 0, 3, 2, 0, 4, 4, bits};
	Trees::GenererateTreeRegions(
	    nullptr, 1234, 128, 128, &preview, Trees::sm_iDefaultNoOfClumpingPoints, Trees::sm_iDefaultClumpingDist,
	    Trees::sm_fDefaultChanceOfTreesOutsideClump, Trees::sm_fDefaultChanceOfTreesOnFlatGround,
	    Trees::sm_fDefaultChanceOfTreesOnSteepGround, Trees::sm_fDefaultChanceOfAppearingHigh, Trees::sm_fDefaultNoise);
	for (unsigned int z = 0; z < 16; ++z)
		for (unsigned int x = 0; x < 16; ++x)
		{
			CAPTURE(x);
			CAPTURE(z);
			CHECK(((bits[x / 4 + z / 4 * 4] >> (x % 4 + z % 4 * 4)) & 1) == park.IsTree(x * 8, z * 8));
		}

	// Half a section is 10 metres higher.
	park.terrain->SetCliff(64, 10.0f);
	trees.CalcSteepness(3, 0);
	CHECK(Access::GetSteepness(trees, 3) == 255); // 8 steps of 10 metres, in 64 places
	trees.CalcSteepness(5, 0);
	CHECK(Access::GetSteepness(trees, 5) == 0);
}

TEST_CASE("ATreeManager: the game's trees")
{
	const std::filesystem::path data = std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data";
	if (!std::filesystem::exists(data / "Trees.ini"))
		return;
	TreePark park;
	for (const char* name : {"Trees.ini", "TreeDist.ini"})
		std::filesystem::copy_file(data / name, park.folder.Get() / "Data" / name,
		                           std::filesystem::copy_options::overwrite_existing);
	auto* trees = static_cast<Trees*>(park.GetScheduler().CreateTask(Trees::m_sClass, nullptr));
	REQUIRE(trees->Create());
	CHECK(Access::GetName(*trees, 15) == "dpalml");
	CHECK(Access::GetGroup(*trees, 0) == std::vector<unsigned char>(14, 15)); // fernsm isn't one of them
	CHECK(Access::GetGroup(*trees, 2) == std::vector<unsigned char>(3, 6));
	CHECK(Access::GetSway(*trees, 0) == 1.0f);
	trees->IncreaseEntireDensity(255, false);
	int count = 0;
	for (unsigned int i = 0; i < 256; ++i)
		park.terrain->Get().SetUIFlags(i % 16 * 8, i / 16 * 8, ASimJPTerrain::s_uiModernTree);
	for (int i = 0; i < 64; ++i)
		count += Count(Access::Fill(*trees, i % 8, i / 8));
	CHECK(count > 100);
	CHECK(count < 467);
	park.GetScheduler().DestroyTask(*trees);
	park.GetScheduler().Update();
}

#endif
