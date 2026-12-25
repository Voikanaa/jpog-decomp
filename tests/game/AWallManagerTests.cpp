#include "game/APrimWallManagerPlugin.h"
#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/SaveFixture.h"
#include "game/WallPark.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TScene.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

using doctest::Approx;
using jpog::test::BufferFile;
using jpog::test::ParkManagerAccess;
using jpog::test::s_aLog;
using jpog::test::TestTerrain;
using jpog::test::WallManagerAccess;
using jpog::test::WallPark;
using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(TestWall, TestUnit)

void TestWall::BreakWall(const TVector3& position, const TVector3& direction)
{
	++m_iTimesBroken;
	m_vBreaker = position;
	m_vBreakDirection = direction;
}

namespace
{

constexpr unsigned char ALONG_X = 1 << WALLDIR_NEGX | 1 << WALLDIR_POSX;
constexpr unsigned char ALONG_Z = 1 << WALLDIR_POSZ | 1 << WALLDIR_NEGZ;

void CheckVector(const TVector3& vector, float x, float y, float z)
{
	CHECK(vector.x == Approx(x));
	CHECK(vector.y == Approx(y));
	CHECK(vector.z == Approx(z));
}

int CountAlongRow(WallPark& park, int z)
{
	int count = 0;
	for (int x = 4; x < 128; x += 8)
		count += park.walls->GetPost(x, static_cast<unsigned int>(z)) != nullptr;
	return count;
}

Toshi::TPCString Intern(const char* text)
{
	return Toshi::TSystem::GetCStringPool()->Get(text);
}

std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// Sees 45 degrees to each side.
class ConeContext : public jpog::test::SceneContext
{
public:
	explicit ConeContext(Toshi::TRenderInterface& renderer) : SceneContext(renderer)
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

std::vector<std::uint8_t> Save(AWallManager& walls)
{
	BufferFile file;
	walls.WriteSaveData(&file);
	return file.data;
}

} // namespace

TEST_SUITE("AWallManager" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("builds fences on a grid of 24")
	{
		WallPark park("jpog_walls");
		AWallManager& walls = *park.walls;
		CHECK(walls.GetNumWallsAllowed() == 600);            // whole parts of the grid
		CHECK_FALSE(park.Build(28.0f, 28.0f, 29.0f, 28.0f)); // from a place to itself
		CHECK(walls.GetWallCount() == 0);

		REQUIRE(park.Build(28.0f, 28.0f, 76.0f, 28.0f));
		CHECK(walls.GetWallCount() == 6);
		CHECK(WallManagerAccess::GetPosts(walls).size() == 7);
		CHECK(CountAlongRow(park, 28) == 7);
		CHECK(jpog::test::g_aFloatingTexts.size() == 6); // the costs
		CHECK(park.terrain->Get().IsFence(36, 28));
		CHECK_FALSE(park.terrain->Get().IsFence(84, 28));

		AWallUnitNode& wall = park.WallAt(48, 28);
		CheckVector(wall.GetPosition(), 48.0f, 0.0f, 28.0f);
		CheckVector(wall.GetFacing(), 1.0f, 0.0f, 0.0f);
		CHECK(wall.GetType() == WALLTYPE_SECTION);
		CHECK(wall.GetExits() == ALONG_X);
		CHECK(wall.GetHealth() == 1000.0f);
		CHECK(wall.IsElectric());
		CHECK(walls.GetWall(wall.GetWallUnit()) == &wall);
		CHECK(walls.GetWall(44, 28, WALLDIR_POSX, false) == &wall);
		CHECK(walls.GetWall(52, 28, WALLDIR_NEGX, false) == &wall);
		CHECK(walls.GetWall(44, 28, WALLDIR_POSZ, false) == nullptr);
		CHECK(walls.GetWall(-1, 28, WALLDIR_POSZ, true) == nullptr);
		AWallUnitNode* first;
		AWallUnitNode* second;
		walls.GetJoiningPosts(&wall, first, second);
		CHECK(first == &park.PostAt(44, 28));
		CHECK(second == &park.PostAt(52, 28));

		CHECK(park.PostAt(28, 28).GetExits() == 1 << WALLDIR_POSX);
		CHECK(park.PostAt(36, 28).GetExits() == ALONG_X);
		CHECK(park.PostAt(76, 28).GetExits() == 1 << WALLDIR_NEGX);
		CHECK(park.PostAt(76, 28).GetType() == WALLTYPE_POST);

		// The original finds nothing in a column of 32 without walls, even if there is one next to it.
		CHECK(walls.GetWall(28, 28, WALLDIR_POSZ, true) == nullptr);

		// Another one makes a crossing, and what is there already costs nothing.
		CHECK_FALSE(park.Build(52.0f, 28.0f, 52.0f, 100.0f, AWallManager::WALLSIZE_MEDIUM)); // not of the same size
		REQUIRE(park.Build(52.0f, 28.0f, 52.0f, 100.0f));
		CHECK(park.PostAt(52, 28).GetType() == WALLTYPE_CROSSING);
		CHECK(park.PostAt(52, 28).GetExits() == (ALONG_X | 1 << WALLDIR_POSZ));
		CHECK(walls.GetWallCount() == 15);
		CHECK(jpog::test::g_aFloatingTexts.size() == 15);
		REQUIRE(park.Build(52.0f, 100.0f, 76.0f, 100.0f));
		CHECK(park.PostAt(52, 100).GetType() == WALLTYPE_CORNER);
		REQUIRE(park.Build(28.0f, 28.0f, 52.0f, 28.0f));
		CHECK(walls.GetWallCount() == 18);
		CHECK(jpog::test::g_aFloatingTexts.size() == 18);

		walls.SafeDestroyAllPosts();
		CHECK(walls.GetWallCount() == 0);
		CHECK(WallManagerAccess::GetPosts(walls).empty());
		CHECK_FALSE(park.terrain->Get().IsFence(52, 28));
	}

	TEST_CASE("directions and exits")
	{
		WallPark park("jpog_wall_exits");
		AWallManager& walls = *park.walls;
		// A bit for each eighth of a turn.
		CHECK(walls.IsValidJoin(0x01, 0x01));
		CHECK(walls.IsValidJoin(0x01, 0x10));
		CHECK(walls.IsValidJoin(0x01, 0x04));
		CHECK_FALSE(walls.IsValidJoin(0x01, 0x02));
		CHECK(walls.IsValidJoin(0x05, 0x10));
		CHECK_FALSE(walls.IsValidJoin(0x07, 0x00));
		CHECK(walls.IsValidJoin(0x55, 0x00));
		CHECK_FALSE(walls.IsValidJoin(0x55, 0x02));
		CHECK_FALSE(walls.IsValidJoin(0, 0));
		CHECK(WallManagerAccess::RotateExits(walls, 0x41, WALLDIR_NEGX) == 0x05);

		TVector3 facing;
		CHECK(WallManagerAccess::GetPostType(walls, ALONG_X, facing) == WALLTYPE_POST);
		CheckVector(facing, 0.0f, 0.0f, 1.0f);
		CHECK(WallManagerAccess::GetPostType(walls, 0x05, facing) == WALLTYPE_CORNER);
		CheckVector(facing, 0.0f, 0.0f, -1.0f); // two eighths after the last exit
		CHECK(WallManagerAccess::GetPostType(walls, 0x41, facing) == WALLTYPE_CORNER);
		CheckVector(facing, -1.0f, 0.0f, 0.0f);
		CHECK(WallManagerAccess::GetPostType(walls, 0x15, facing) == WALLTYPE_CROSSING);

		REQUIRE(park.Build(28.0f, 28.0f, 52.0f, 28.0f)); // sets the width of the grid
		const TVector2 origin(28.0f, 28.0f);
		const struct
		{
			float fX;
			float fZ;
			eWallDirEnum eDirection;
		} DIRECTIONS[] = {{0, 24, WALLDIR_POSZ},         {-24, 24, WALLDIR_NEGX_POSZ}, {-24, 0, WALLDIR_NEGX},
		                  {-24, -24, WALLDIR_NEGX_NEGZ}, {0, -24, WALLDIR_NEGZ},       {24, -24, WALLDIR_POSX_NEGZ},
		                  {24, 0, WALLDIR_POSX},         {24, 24, WALLDIR_POSX_POSZ}};
		for (const auto& direction : DIRECTIONS)
			CHECK(WallManagerAccess::GetDirection(walls, origin, origin + TVector2(direction.fX, direction.fZ)) ==
			      direction.eDirection);
		CHECK(walls.GetWallSectionSize(Intern("wt2sct90")) == AWallManager::WALLSIZE_MEDIUM);
		CHECK(walls.GetWallSectionSize(Intern("wt2pst")) == AWallManager::WALLSIZE_NONE);
		CHECK(walls.GetWallAddonType(Intern("vent")) == AWallManager::WALLADDON_VENT);
		CHECK(walls.GetWallAddonType(Intern("hatchery")) == AWallManager::WALLADDON_NONE);
	}

	TEST_CASE("finds the closest fences")
	{
		WallPark park("jpog_wall_search");
		AWallManager& walls = *park.walls;
		REQUIRE(park.Build(28.0f, 52.0f, 100.0f, 52.0f));
		CHECK(walls.GetClosestPost(60, 60, 0, false, false) == nullptr);
		CHECK(walls.GetClosestPost(60, 60, 8, false, false) == nullptr);
		CHECK(walls.GetClosestPost(60, 60, 16, false, false) == &park.PostAt(60, 52));
		// Dinosaurs don't break the places of corners, so they take one beside it.
		AWallUnitNode* post = walls.GetClosestPost(52, 52, 16, true, true);
		REQUIRE(post != nullptr);
		CHECK((post == &park.PostAt(44, 52) || post == &park.PostAt(60, 52)));
		AWallUnitNode* wall = walls.GetClosestDinoBreakWall(TVector3(60.0f, 0.0f, 60.0f), 16);
		REQUIRE(wall != nullptr);
		CHECK(wall->GetPosition().x == 64.0f); // the middle one of three
		CHECK(walls.GetClosestWall(TVector3(60.0f, 0.0f, 60.0f), 16, true, false) != nullptr);
		walls.UpgradeWall(post, true, false, false, false);
		CHECK_FALSE(park.WallAt(64, 52).IsElectric());
		CHECK(walls.GetClosestWall(TVector3(60.0f, 0.0f, 60.0f), 16, true, false) == nullptr);
		CHECK(walls.GetClosestAddon(TVector3(60.0f, 0.0f, 60.0f), 16) == nullptr);

		int count = 0;
		const AWallManager::AreaIterator end = walls.AreaIteratorEnd();
		for (AWallManager::AreaIterator it = walls.AreaIteratorBegin(0, 0, 127, 127); !(it == end); ++it)
			++count;
		CHECK(count == 9);
		CHECK(walls.AreaIteratorBegin(0, 80, 127, 127) == end);

		AWallUnitNode* hit = nullptr;
		float distance = 0.0f;
		REQUIRE(
		    walls.FindRayIntersect(TVector3(65.0f, -3.0f, 72.0f), TVector3(0.0f, 0.0f, -1.0f), 40.0f, hit, distance));
		CHECK(hit == &park.WallAt(64, 52));
		CHECK(distance == Approx(19.5f)); // small walls are 1 wide
		CHECK_FALSE(
		    walls.FindRayIntersect(TVector3(65.0f, -3.0f, 72.0f), TVector3(0.0f, 0.0f, 1.0f), 40.0f, hit, distance));
		CHECK_FALSE(
		    walls.FindRayIntersect(TVector3(65.0f, -7.0f, 72.0f), TVector3(0.0f, 0.0f, -1.0f), 40.0f, hit, distance));
	}

	TEST_CASE("breaks three sections")
	{
		WallPark park("jpog_wall_breaking");
		AWallManager& walls = *park.walls;
		REQUIRE(park.Build(28.0f, 28.0f, 76.0f, 28.0f));
		const auto getUnit = [&](int x) -> TestWall&
		{ return static_cast<TestWall&>(*park.WallAt(x, 28).GetWallUnit()); };
		walls.BreakWallSection(TVector3(48.0f, 0.0f, 28.0f), nullptr);
		for (const int x : {32, 40, 48})
			CHECK(getUnit(x).m_iTimesBroken == 1);
		CHECK(getUnit(56).m_iTimesBroken == 0);
		CheckVector(getUnit(40).m_vBreaker, 40.0f, 0.0f, 28.0f);
		CHECK(std::fabs(getUnit(40).m_vBreakDirection.z) == Approx(1.0f)); // across the fence

		// Units can go through, but it is still a fence.
		const auto isOpen = [&] { return park.steers.GetBytePassability(9, 7, 0) != 0; };
		const bool wasOpen = isOpen();
		walls.BreakWall(getUnit(40), nullptr);
		CHECK(park.terrain->Get().IsFence(36, 28));
		CHECK(park.terrain->Get().IsFence(44, 28));
		CHECK(isOpen() != wasOpen);
		walls.SetFenceExclusionZone(getUnit(40), true);
		CHECK(isOpen() == wasOpen);
	}

	TEST_CASE("repairs and builds what is missing")
	{
		WallPark park("jpog_wall_repairs");
		AWallManager& walls = *park.walls;
		REQUIRE(park.Build(52.0f, 28.0f, 100.0f, 28.0f));
		AWallUnitNode& start = park.PostAt(52, 28);
		park.WallAt(80, 28).SetHealth(250.0f);
		CHECK(walls.FindWeakestWall(&start, false) == &park.WallAt(80, 28));
		CHECK(walls.GetMaintenenceCost(&park.WallAt(80, 28)) == 75);
		walls.PerformMaitenence(&park.WallAt(80, 28));
		CHECK(park.WallAt(80, 28).GetHealth() == 1000.0f);

		walls.DestroyWall(&park.WallAt(72, 28), true, true);
		CHECK(walls.GetWallCount() == 5);
		CHECK(park.PostAt(68, 28).IsBroken());
		CHECK(park.PostAt(76, 28).IsBroken());
		CHECK_FALSE(park.WallAt(64, 28).IsElectric());
		CHECK(walls.FindWeakestWall(&start, true) == &park.PostAt(68, 28));
		AWallUnitNode* missing = walls.FindWeakestWall(&start, false);
		REQUIRE(missing == WallManagerAccess::GetMissingWall(walls));
		CheckVector(missing->GetPosition(), 72.0f, 0.0f, 28.0f);
		CheckVector(missing->GetFacing(), 1.0f, 0.0f, 0.0f);
		CHECK(walls.GetWall(missing->GetWallUnit()) == missing);
		CHECK(walls.GetMaintenenceCost(missing) == 100);
		walls.PerformMaitenence(missing);
		CHECK(walls.GetWallCount() == 6);
		CHECK(park.PostAt(68, 28).GetExits() == ALONG_X);
		CHECK_FALSE(park.PostAt(68, 28).IsBroken());
		CHECK_FALSE(park.PostAt(76, 28).IsBroken());
		CHECK(park.WallAt(64, 28).IsElectric());
		CHECK(walls.FindWeakestWall(&start, true) != &park.PostAt(68, 28));
	}

	TEST_CASE("upgrades whole fences")
	{
		WallPark park("jpog_wall_upgrades");
		AWallManager& walls = *park.walls;
		REQUIRE(park.Build(52.0f, 28.0f, 76.0f, 28.0f));
		REQUIRE(park.Build(52.0f, 76.0f, 76.0f, 76.0f));
		AWallUnitNode& post = park.PostAt(52, 28);
		CHECK(walls.GetUpgradeCost(&post, false) == 3 * 150);
		CHECK(walls.GetUpgradeCost(&post, true) == 3 * 400);
		AWallManager::ClearUpgradeFlag();
		jpog::test::g_aFloatingTexts.clear();
		walls.UpgradeWall(&post, false, false, true, false);
		CHECK(AWallManager::UpgradeDone());
		CHECK(jpog::test::g_aFloatingTexts.size() == 3);
		CHECK(post.GetType() == WALLTYPE_MEDIUM_SECTION + WALLTYPE_POST);
		CHECK(park.WallAt(56, 28).GetType() == WALLTYPE_MEDIUM_SECTION);
		CHECK(std::string(park.WallAt(56, 28).GetWallUnit()->GetTypeInfo()->GetName()) == "wt2sct90");
		CHECK(park.WallAt(56, 76).GetType() == WALLTYPE_SECTION); // another fence
		CHECK(walls.GetUpgradeCost(&post, false) == 3 * 250);
		walls.SetAllSizes(AWallManager::WALLSIZE_LARGE);
		CHECK(park.WallAt(56, 76).GetType() == WALLTYPE_LARGE_SECTION);
		CHECK(walls.GetUpgradeCost(&post, true) == 0);
	}

	TEST_CASE("buildings take the place of a section")
	{
		WallPark park("jpog_wall_addons");
		AWallManager& walls = *park.walls;
		REQUIRE(park.Build(52.0f, 28.0f, 76.0f, 28.0f, AWallManager::WALLSIZE_MEDIUM));
		AWallUnitNode* gate =
		    walls.ChangeWallIntoAddon(&park.WallAt(64, 28), AWallManager::WALLADDON_GATE, false, nullptr);
		REQUIRE(gate != nullptr);
		CHECK(gate->IsAddon());
		CHECK(gate->GetType() == WALLTYPE_GATE + 1);
		CHECK(gate->GetExits() == ALONG_X);
		CHECK(gate->GetWallUnit() == nullptr);
		CHECK(walls.GetWallCount() == 3);
		CHECK(walls.GetWall(gate->GetAddonUnit()) == gate);
		CHECK(walls.GetAddonAtPos(64, 28) == gate);
		CHECK(walls.GetAddonConnectedToPost(&park.PostAt(60, 28)) == gate);
		CHECK(walls.GetAddonConnectedToPost(&park.PostAt(52, 28)) == nullptr);
		CHECK(walls.GetClosestAddon(TVector3(68.0f, 0.0f, 28.0f), 8) == gate);
		CHECK(walls.GetClosestAddon(TVector3(60.0f, 0.0f, 28.0f), 8) == nullptr); // as in the original

		walls.SetSelectedWall(gate, 0); // in the light of what can't be built
		walls.SetSelectedWall(nullptr, 0);
		walls.DestroyWall(gate, false, false);
		CHECK(walls.GetWallCount() == 3);
		CHECK(park.WallAt(64, 28).GetType() == WALLTYPE_MEDIUM_SECTION);
		CHECK(park.WallAt(64, 28).GetExits() == ALONG_X);
	}

	TEST_CASE("follows the ground")
	{
		auto island = std::make_unique<TestTerrain>(8);
		island->SetCliff(48, 5.0f);
		WallPark park("jpog_wall_heights", std::move(island));
		REQUIRE(park.Build(28.0f, 28.0f, 76.0f, 28.0f));
		CHECK(park.WallAt(40, 28).GetPosition().y == 0.0f);
		CHECK(park.WallAt(48, 28).GetPosition().y == -5.0f); // on the highest ground below it
		CHECK(park.PostAt(44, 28).GetPosition().y == -5.0f); // as high as the wall
		park.walls->RefreshWallHeights(0, 0, 127, 127);
		CHECK(park.PostAt(44, 28).GetPosition().y == 0.0f);
		CHECK(park.WallAt(48, 28).GetPosition().y == 0.0f); // the lower post
		CHECK(park.WallAt(56, 28).GetPosition().y == -5.0f);
	}

	TEST_CASE("draws what the camera sees")
	{
		WallPark park("jpog_wall_drawing");
		AWallManager& walls = *park.walls;
		REQUIRE(park.Build(28.0f, 52.0f, 52.0f, 52.0f));
		auto* scene =
		    static_cast<Toshi::TScene*>(park.renderer.CreateResource(&Toshi::TScene::m_sClass, "scene", nullptr));
		scene->Create();
		scene->SetCurrentCamera(scene->GetDefaultCamera(Toshi::TScene::DEFCAMERA_USER));
		ConeContext context(park.renderer);
		park.renderer.SetCurrentRenderContext(&context);
		const auto lookFrom = [&](float x, float y, float z)
		{
			Toshi::TMatrix44 worldView(Toshi::TMatrix44::IDENTITY);
			worldView.SetTranslate(TVector3(-x, -y, -z));
			context.SetWorldViewMatrix(worldView);
			context.SetClipFlags(0x3F);
			s_aLog.clear();
			walls.RenderScene(*scene);
			int count = 0;
			for (const std::string& line : s_aLog)
				count += line.rfind("model mesh ", 0) == 0;
			return count;
		};
		// Each model has as many meshes.
		const int inFront = lookFrom(40.0f, 0.0f, 10.0f);
		CHECK(inFront > 0);
		CHECK(inFront % 7 == 0);
		CHECK(AWallManager::GetScene() == scene);
		REQUIRE(jpog::test::g_aFlares.size() == 4); // on the posts
		CHECK(jpog::test::g_aFlares[0].fAngle == AWallManager::GetModelYRot(park.PostAt(28, 52).GetDir()));
		CHECK(jpog::test::g_iElectricFences == 3);
		CHECK(lookFrom(40.0f, 0.0f, 10.0f) == inFront);
		CHECK(jpog::test::g_aFlares.size() == 4);
		CHECK(lookFrom(40.0f, 0.0f, 100.0f) == 0); // behind it
		CHECK(jpog::test::g_iElectricFences == 0);
		CHECK(jpog::test::g_aFlares[3].bIsRemoved);
		walls.SetSelectedWall(&park.WallAt(40, 52), 0);
		CHECK(lookFrom(40.0f, 0.0f, 10.0f) == inFront + inFront / 7); // the selected one twice
		walls.SetSelectedWall(nullptr, 0);
		CHECK(lookFrom(40.0f, 0.0f, 10.0f) == inFront);
		park.renderer.SetCurrentRenderContext(nullptr);
	}

	TEST_CASE("saves and loads")
	{
		WallPark park("jpog_wall_saves");
		AWallManager& walls = *park.walls;
		CHECK(Save(walls).empty());
		REQUIRE(park.Build(28.0f, 28.0f, 52.0f, 28.0f, AWallManager::WALLSIZE_LARGE));
		CHECK(Save(walls) == std::vector<std::uint8_t>{0x13, 0x53, 0x53, 0x43, 0x3F});
		park.WallAt(32, 28).SetHealth(700.0f);
		park.WallAt(48, 28).SetHealth(400.0f);
		CHECK(Save(walls).back() == (2 | 3 << 2 | 1 << 4));
		walls.DestroyWall(&park.WallAt(40, 28), true, true);
		const std::vector<std::uint8_t> saved = Save(walls);
		CHECK(saved == std::vector<std::uint8_t>{0x13, 0xC3, 0x93, 0x43, 2 | 1 << 2});

		const jpog::test::TemporaryFolder folder("jpog_wall_save_files");
		const auto text = jpog::test::SaveText(folder, [&](ASaveData& data) { CHECK(walls.Serialise(data)); });
		CHECK_FALSE(text.empty());
		walls.DestroyAllUnits();
		CHECK(walls.GetWallCount() == 0);
		jpog::test::LoadText(folder, [&](ASaveData& data) { CHECK(walls.Deserialise(data)); });
		CHECK(park.WallAt(32, 28).GetHealth() == 500.0f); // saved in thirds, but loaded in quarters
		CHECK(park.WallAt(48, 28).GetHealth() == 250.0f);
		CHECK(park.WallAt(32, 28).GetType() == WALLTYPE_LARGE_SECTION);
		CHECK(park.PostAt(36, 28).IsBroken());
		CHECK(Save(walls) == std::vector<std::uint8_t>{0x13, 0xC3, 0x93, 0x43, 1});

		// The first version has shapes that are turned: ends, a straight part and a corner.
		walls.DestroyAllUnits();
		for (const unsigned int x : {28u, 36u, 44u})
			park.terrain->Get().SetUIFlags(x, 28, ASimJPTerrain::s_uiFence);
		park.terrain->Get().SetUIFlags(44, 36, ASimJPTerrain::s_uiFence);
		BufferFile old({1 | 6 << 2, 1 | (8 + 2) << 2, 1 | (16 + 2) << 2, 1 | 4 << 2});
		walls.ReadSaveData(&old);
		CHECK(walls.GetWallCount() == 3);
		CHECK(park.PostAt(44, 28).GetType() == WALLTYPE_CORNER);
		CHECK(park.PostAt(44, 28).GetExits() == (1 << WALLDIR_POSZ | 1 << WALLDIR_NEGX));
		CHECK(park.WallAt(44, 32).GetExits() == ALONG_Z);
	}

	// The islands that come with the game: s00 has the heights, s01 what stands on each cell and s02 the fences.
	TEST_CASE("loads the original islands and saves them again")
	{
		const std::filesystem::path islands = std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands";
		if (!std::filesystem::exists(islands))
			return;
		int numSame = 0;
		for (const auto& entry : std::filesystem::directory_iterator(islands))
		{
			if (entry.path().extension() != ".s02")
				continue;
			INFO(entry.path().filename().string());
			const std::vector<std::uint8_t> original = ReadFile(entry.path());
			if (original.empty())
				continue;
			std::filesystem::path other = entry.path();
			auto island = std::make_unique<TestTerrain>(ReadFile(other.replace_extension(".s00")));
			const std::vector<std::uint8_t> cells = ReadFile(other.replace_extension(".s01"));

			// Two bytes for each section of 2x2 cells, that with the larger z first; the rows are filled up to 64
			// sections.
			ASimJPTerrain& terrain = island->Get();
			const unsigned int numSections = terrain.GetSizeX() / 16;
			std::size_t numFences = 0;
			for (unsigned int cellZ = 0; cellZ < numSections * 2; ++cellZ)
				for (unsigned int cellX = 0; cellX < numSections * 2; ++cellX)
				{
					const unsigned int byte = cells[cellZ / 2 * 128 + cellX / 2 * 2 + 1 - cellZ % 2];
					const unsigned int content = byte >> cellX % 2 * 4 & 0xF;
					if (content == ASimJPTerrain::s_uiFence)
						++numFences;
					terrain.SetUIFlags(cellX * 8 + 4, cellZ * 8 + 4, content == ASimJPTerrain::s_uiFence ? content : 0);
				}

			WallPark park("jpog_original_walls", std::move(island));
			BufferFile file(original);
			const bool isFirstVersion = original.size() == numFences;
			if (isFirstVersion)
				park.walls->ReadSaveData(&file);
			else
				park.walls->ReadSaveDataV11(&file);
			CHECK(file.position == original.size());
			CHECK(WallManagerAccess::GetPosts(*park.walls).size() == numFences);
			if (isFirstVersion)
				continue;
			// The health is saved in thirds, but loaded in quarters: a wall with a third has none after that.
			std::vector<std::uint8_t> expected = original;
			for (std::size_t i = numFences; i < expected.size(); ++i)
				for (int shift = 0; shift < 8; shift += 2)
				{
					const int health = expected[i] >> shift & 3;
					if (health == 1 || health == 2)
						expected[i] = static_cast<std::uint8_t>(expected[i] - (1 << shift));
				}
			CHECK(Save(*park.walls) == expected);
			++numSame;
		}
		CHECK(numSame == 13);
	}
}
