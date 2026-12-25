// The park is 128x128 with cells of 8x8, and its ground is flat. Buildings are put down by their centre.

#include "game/ABuildPlacementState.h"
#include "game/ABuildingAnimationSystem.h"
#include "game/APlayerInfo.h"
#include "game/ATarget.h"
#include "game/ScrollingFixture.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"

#include <fstream>

using jpog::test::WriteUnit;
using Toshi::TVector2;
using Toshi::TVector3;

#if JPOG_TEST_TERRAIN
namespace
{

class TestPlacement : public ABuildPlacementState
{
public:
	using ABuildPlacementState::ABuildPlacementState;

	using ABuildPlacementState::BLOCKFLAGS_ALL_BLOCKED;
	using ABuildPlacementState::GetRotatedRoadPoint;
	using ABuildPlacementState::GetRotatedUV;

	unsigned int GetBlockFlags() const { return m_pInfo->m_uiBlockFlags; }
	const char* GetPlaced() const { return m_pInfo->m_sUnitType; }
	int GetPointType(int point) const { return m_pInfo->m_pPoints[point].iType; }
	int GetNumPoints() const { return m_pInfo->m_iNumPoints; }
	TVector2 GetPoint(int point)
	{
		TVector2 position;
		GetRotatedRoadPoint(static_cast<signed char>(point), position, m_pInfo);
		return position;
	}
};

struct PlacementPark : jpog::test::ScrollingFixture
{
	explicit PlacementPark(const char* folderName) : ScrollingFixture(folderName)
	{
		jpog::test::g_pTarget = &target;
		jpog::test::g_afVibrations.clear();
		jpog::test::ParkManagerAccess::SetBuildingAnimSys(&animations);
		park.player.SetInitialMoney(1000);
		Write("hut", 2, 1, 300, "");
		Write("door", 2, 1, 300, "NumExits = 1; Exit[ 0 ] { PosX = 0; PosY = 1; }");
	}
	~PlacementPark()
	{
		while (&m_oStates->GetCurrentGameState() != m_pState)
			m_oStates->GetCurrentGameState().RemoveSelf();
		jpog::test::ParkManagerAccess::SetBuildingAnimSys(nullptr);
		jpog::test::g_pTarget = nullptr;
	}

	void Write(const char* name, int sizeX, int sizeY, int cost, const std::string& building,
	           const std::string& more = "")
	{
		WriteUnit(folder, (std::string(name) + ".ini").c_str(),
		          "Unit { TClass = AnimatedBuilding; FootprintX = " + std::to_string(sizeX) +
		              "; FootprintY = " + std::to_string(sizeY) + "; }\nTraits { BuildCost = " + std::to_string(cost) +
		              "; }\nAnimations { Model = tower; }\nFlags { UnitFlags = 8192; }\nBuilding { " + building +
		              " }\n" + more);
	}
	TestPlacement& Start(const char* type)
	{
		auto* state = new TestPlacement(type);
		m_oStates->TransferControl(state);
		return *state;
	}
	bool IsCurrent(ARootState& state) { return &m_oStates->GetCurrentGameState() == &state; }
	void Point(TestPlacement& state, float x, float z)
	{
		target.SetTargetPoint(TVector3(x, 0.0f, z));
		state.OnUpdate(1.0f); // longer than all waiting times but that of the message
	}
	bool Do(ARootState& state, AGUICommands::eSimJPCommandEnum command)
	{
		return state.ProcessCommand(command, nullptr);
	}
	static void LoadTexts(const jpog::test::TemporaryFolder& folder)
	{
		std::ofstream(folder.Get() / "locales.txt", std::ios::binary) << "English \"english.txt\";\n";
		std::ofstream file(folder.Get() / "english.txt", std::ios::binary);
		file << "\xFF\xFE";
		for (const char letter : std::string("5120 \"rotate\";\n5131 \"safari\";\n5219 \"money\";\n5222 \"far\";\n"
		                                     "5223 \"obstructed\";\n"))
			file << letter << '\0';
		file.close();
		Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
		REQUIRE(locale->LoadInfo("local:locales.txt"));
		locale->ChangeLocale("English");
	}
	static std::string GetHint(ARootState& state)
	{
		return Toshi::TCString(state.GetHUDState().GetHintMessage().GetLocalisedString()).GetString(0);
	}
	static int CountUnits(AUnitManager& units)
	{
		unsigned int count = 0;
		units.VicinityHashCompare(TVector3(64.0f, 0.0f, 64.0f), 200.0f, count, false, 50, true, nullptr);
		return static_cast<int>(count);
	}

	ATarget target;
	ABuildingAnimationSystem animations;
};

} // namespace

TEST_SUITE("ABuildPlacementState")
{
	TEST_CASE("the player pays for a building at a free place")
	{
		PlacementPark park("jpog_placement_pay");
		TestPlacement& state = park.Start("hut");
		CHECK(state.GetHUDState().GetHUD() == 0x5704B);
		CHECK(jpog::HudView{state.GetHUDState()}.GetCommand(1) == AGUICommands::COMMAND_NONE); // nothing to turn
		park.Point(state, 64.0f, 60.0f);
		CHECK(state.GetBlockFlags() == 0);
		CHECK(PlacementPark::CountUnits(*park.manager) == 0);

		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(park.park.player.GetPlayerMoney() == 700);
		CHECK(PlacementPark::CountUnits(*park.manager) == 1);
		AUnitBuilding* hut = nullptr;
		unsigned int count = 0;
		AProxUnit* units =
		    park.manager->VicinityHashCompare(TVector3(64.0f, 0.0f, 60.0f), 1.0f, count, false, 1, true, nullptr);
		REQUIRE(count == 1);
		hut = static_cast<AUnitBuilding*>(units[0].m_pUnit);
		CHECK(hut->GetSteer().GetPosition().x == 64.0f); // cells 7 and 8
		CHECK(hut->GetSteer().GetPosition().z == 60.0f); // cell 7
		CHECK(jpog::test::g_afVibrations == std::vector<float>{hut->GetHalfFootPrint().x * 4.0f});
		CHECK(park.IsCurrent(state)); // for the next one
		// It is in the way itself now.
		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(PlacementPark::CountUnits(*park.manager) == 1);
		CHECK(park.park.player.GetPlayerMoney() == 700);
	}

	TEST_CASE("the state ends when there may not be more buildings")
	{
		PlacementPark park("jpog_placement_once");
		park.Write("gate2", 1, 1, 10, "", "UnitSpecific { PlaceOnce = 1; }\n");
		park.Write("pair", 1, 1, 10, "", "UnitSpecific { UnitsAllowed = 2; }\n");
		TestPlacement* state = &park.Start("gate2");
		park.Point(*state, 20.0f, 20.0f);
		CHECK(park.Do(*state, AGUICommands::COMMAND_PLACE));
		CHECK(park.IsCurrent(*park.m_pState));

		state = &park.Start("pair");
		park.Point(*state, 60.0f, 20.0f);
		CHECK(park.Do(*state, AGUICommands::COMMAND_PLACE));
		REQUIRE(park.IsCurrent(*state));
		park.Point(*state, 90.0f, 20.0f);
		CHECK(park.Do(*state, AGUICommands::COMMAND_PLACE));
		CHECK(park.IsCurrent(*park.m_pState));
	}

	TEST_CASE("what blocks a cell")
	{
		PlacementPark park("jpog_placement_blocked");
		park.Write("square", 3, 2, 0, "");
		ASimJPTerrain& terrain = park.terrain->Get();
		TestPlacement& state = park.Start("square");
		park.Point(state, 60.0f, 64.0f); // from 48, 56 to 72, 72
		CHECK(state.GetBlockFlags() == 0);
		terrain.PlaceBuilding(60, 60);
		park.Point(state, 60.0f, 64.0f);
		CHECK(state.GetBlockFlags() == 0b000010);
		terrain.PlaceRoad(52, 68);
		park.Point(state, 60.0f, 64.0f);
		CHECK(state.GetBlockFlags() == 0b001010);
		terrain.PlaceSafariPoint(68, 68);
		park.Point(state, 60.0f, 64.0f);
		CHECK(state.GetBlockFlags() == 0b101010);
		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(PlacementPark::CountUnits(*park.manager) == 0);

		// A unit blocks only the cell where it is, and only well inside.
		park.CreateBuilding("Flags { UnitFlags = 32; }\n", TVector3(0.0f, 0.0f, 1.0f), TVector3(100.0f, 0.0f, 20.0f));
		park.Point(state, 100.0f, 24.0f); // from 88, 16
		CHECK(state.GetBlockFlags() == 0b000010);
		park.Point(state, 116.0f, 24.0f); // from 96, 16, as it doesn't go to the edge
		CHECK(state.GetBlockFlags() == 0b000001);
	}

	TEST_CASE("without enough money nothing is free")
	{
		PlacementPark park("jpog_placement_money");
		TestPlacement& state = park.Start("hut");
		park.park.player.SetInitialMoney(299);
		park.Point(state, 64.0f, 60.0f);
		CHECK(state.GetBlockFlags() == TestPlacement::BLOCKFLAGS_ALL_BLOCKED);
		park.park.player.SetInitialMoney(300);
		park.Point(state, 64.0f, 60.0f);
		CHECK(state.GetBlockFlags() == 0);
	}

	TEST_CASE("the way to the door turns with the building")
	{
		PlacementPark park("jpog_placement_turn");
		TestPlacement& state = park.Start("door");
		CHECK(jpog::HudView{state.GetHUDState()}.GetCommand(1) == AGUICommands::COMMAND_FACING_ROTATE);
		REQUIRE(state.GetNumPoints() == 1);
		CHECK(state.GetPointType(0) == 8);
		const TVector2 places[] = {TVector2(60.0f, 76.0f), TVector2(60.0f, 60.0f), TVector2(68.0f, 60.0f),
		                           TVector2(76.0f, 68.0f)};
		for (const TVector2& place : places)
		{
			park.Point(state, 64.0f, 64.0f);
			CHECK(state.GetPoint(0).x == place.x);
			CHECK(state.GetPoint(0).y == place.y);
			CHECK(park.Do(state, AGUICommands::COMMAND_FACING_ROTATE));
		}
		// The way there must be free, but may be a road.
		ASimJPTerrain& terrain = park.terrain->Get();
		terrain.PlaceRoad(60, 76);
		park.Point(state, 64.0f, 64.0f);
		CHECK(state.GetBlockFlags() == 0);
		terrain.PlaceBuilding(60, 76);
		park.Point(state, 64.0f, 64.0f);
		CHECK(state.GetBlockFlags() == 0b100); // after the two cells
	}

	TEST_CASE("exits and what they show")
	{
		PlacementPark park("jpog_placement_exits");
		park.Write("many", 2, 2, 0,
		           "NumExits = 2; NumPlacementExits = 6; Exit[ 0 ] { PosY = 2; } Exit[ 1 ] { Flags = 1; }\n"
		           "Exit[ 2 ] { Flags = 256; } Exit[ 3 ] { Flags = 1536; } Exit[ 4 ] { Flags = 16; }\n"
		           "Exit[ 5 ] { Flags = 32; } RotatePlacement = 0;");
		TestPlacement& state = park.Start("many");
		REQUIRE(state.GetNumPoints() == 4); // not those to the inside and for rests
		CHECK(state.GetPointType(0) == 8);
		CHECK(state.GetPointType(1) == 2);
		CHECK(state.GetPointType(2) == 7);
		CHECK(state.GetPointType(3) == 9);
		CHECK(jpog::HudView{state.GetHUDState()}.GetCommand(1) == AGUICommands::COMMAND_NONE);
	}

	TEST_CASE("a linked building comes second")
	{
		PlacementPark park("jpog_placement_link");
		park.Write("first", 1, 1, 100, "LinkTo = second; MaxLinkDistanceSq = 900.0;");
		park.Write("second", 1, 1, 50, "");
		TestPlacement& state = park.Start("first");
		park.Point(state, 20.0f, 20.0f);
		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(PlacementPark::CountUnits(*park.manager) == 0); // not yet
		CHECK(park.park.player.GetPlayerMoney() == 1000);
		CHECK(std::string(state.GetPlaced()) == "second");
		park.Point(state, 20.0f, 20.0f);
		CHECK(state.GetBlockFlags() == 1); // the first one will be there
		park.Point(state, 60.0f, 20.0f);
		CHECK(state.GetBlockFlags() == TestPlacement::BLOCKFLAGS_ALL_BLOCKED); // too far
		park.Point(state, 36.0f, 20.0f);
		CHECK(state.GetBlockFlags() == 0);
		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(PlacementPark::CountUnits(*park.manager) == 2);
		CHECK(park.park.player.GetPlayerMoney() == 900); // the second one is free
	}

	TEST_CASE("the footprints show the cells")
	{
		PlacementPark park("jpog_placement_prints");
		TestPlacement& state = park.Start("door");
		jpog::test::TerrainSelectionAccess::AddFreeFootPrints(*AParkManager::GetTerrainSelection(), 32);
		park.Point(state, 64.0f, 60.0f);
		const std::vector<TVector2> prints =
		    jpog::test::TerrainSelectionAccess::GetFootPrints(*AParkManager::GetTerrainSelection());
		REQUIRE(prints.size() == 3); // two cells and the way
		const auto has = [&prints](float x, float z)
		{
			for (const TVector2& print : prints)
				if (print.x == x && print.y == z)
					return true;
			return false;
		};
		CHECK(has(60.0f, 60.0f));
		CHECK(has(68.0f, 60.0f));
		CHECK(has(60.0f, 68.0f));
	}

	TEST_CASE("the corners of a picture turn")
	{
		PlacementPark park("jpog_placement_corners");
		TestPlacement& state = park.Start("hut");
		const TVector2 corners[4][2] = {{TVector2(0.0f, 0.0f), TVector2(1.0f, 0.0f)},
		                                {TVector2(0.0f, 1.0f), TVector2(0.0f, 0.0f)},
		                                {TVector2(1.0f, 1.0f), TVector2(0.0f, 1.0f)},
		                                {TVector2(1.0f, 0.0f), TVector2(1.0f, 1.0f)}};
		for (int rotation = 0; rotation < 4; ++rotation)
		{
			TVector2 uvs[4];
			state.GetRotatedUV(rotation, uvs);
			for (int i = 0; i < 2; ++i)
			{
				CHECK(uvs[i].x == corners[rotation][i].x);
				CHECK(uvs[i].y == corners[rotation][i].y);
			}
		}
	}

	TEST_CASE("the hint tells why a place isn't free")
	{
		PlacementPark park("jpog_placement_hints");
		PlacementPark::LoadTexts(park.folder);
		park.Write("first", 1, 1, 100,
		           "LinkTo = second; MaxLinkDistanceSq = 900.0; NumExits = 1; Exit[ 0 ] { PosY = 1; }");
		park.Write("second", 1, 1, 50, "");
		ASimJPTerrain& terrain = park.terrain->Get();
		TestPlacement& state = park.Start("first");
		CHECK(PlacementPark::GetHint(state) == "rotate");
		terrain.PlaceBuilding(20, 20);
		park.Point(state, 20.0f, 20.0f);
		CHECK(PlacementPark::GetHint(state) == "obstructed");
		terrain.PlaceSafariPoint(36, 20);
		park.Point(state, 36.0f, 20.0f);
		CHECK(PlacementPark::GetHint(state) == "safari");
		park.park.player.SetInitialMoney(0);
		park.Point(state, 52.0f, 20.0f);
		CHECK(PlacementPark::GetHint(state) == "money");
		park.park.player.SetInitialMoney(1000);
		park.Point(state, 52.0f, 20.0f);
		CHECK(PlacementPark::GetHint(state) == "rotate");

		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		park.Point(state, 100.0f, 20.0f);
		CHECK(PlacementPark::GetHint(state).empty()); // for two seconds after something was placed
		park.Point(state, 100.0f, 20.0f);
		park.Point(state, 100.0f, 20.0f);
		CHECK(PlacementPark::GetHint(state) == "far");
	}

	TEST_CASE("something that isn't a building ends the state")
	{
		PlacementPark park("jpog_placement_none");
		park.Start("");
		CHECK(park.IsCurrent(*park.m_pState));
		TestPlacement& state = park.Start("hut");
		CHECK(park.Do(state, AGUICommands::COMMAND_CANCEL));
		CHECK(park.IsCurrent(*park.m_pState));
	}
}
#endif
