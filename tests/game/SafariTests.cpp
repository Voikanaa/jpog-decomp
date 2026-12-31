#include "game/ABuildingAnimationSystem.h"
#include "game/AConstants.h"
#include "game/ASafariNetwork.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASafariPath.h"
#include "game/ASafariPoint.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AVisSafariComponent.h"
#include "game/BuildingFixture.h"
#include "game/OriginalIsland.h"
#include "game/OriginalSaves.h"
#include "game/WallPark.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <regex>
#include <string>
#include <utility>
#include <vector>

using jpog::test::ORIGINAL_ISLANDS;
using jpog::test::ParkManagerAccess;
using jpog::test::WallPark;
using Toshi::TVector2;

namespace
{

struct SafariPark : WallPark
{
	explicit SafariPark(const char* folderName,
	                    std::unique_ptr<jpog::test::TestTerrain> island = std::make_unique<jpog::test::TestTerrain>(8))
	    : WallPark(folderName, std::move(island))
	{
		const std::string constants = "FloatConstants { JeepMaxAltitude = 8.5; JeepMinAltitude = 1.2; }\n";
		folder.Write("Data/Constant.ini", jpog::test::Bytes(constants.begin(), constants.end()));
		AConstants::Initialise();
	}
};

int DirectionOf(const TVector2& a, const TVector2& b)
{
	return static_cast<int>(ASafariPath::DetermineDirectionFromFacing(b - a));
}

// Whether the way finder takes the same way as from `places[first]` to `places[last]`.
bool FindsSameWay(const std::vector<TVector2>& places, std::size_t first, std::size_t last)
{
	const int direction = first ? DirectionOf(places[first - 1], places[first]) : DirectionOf(places[0], places[1]);
	ASafariPath path;
	TVector2 unused(0.0f, 0.0f);
	if (!path.Initialise(places[first], places[last], unused, 1.8f, direction, 0, false) ||
	    path.GetLengthInUIBlocks() != static_cast<int>(last - first + 1))
		return false;
	path.Reset();
	for (std::size_t i = last; path.GetCurrent().IsEqual(places[i]); --i)
		if (path.Pop())
			return true;
	return false;
}

std::vector<TVector2> GetPlaces(ASafariNetwork& network)
{
	std::vector<TVector2> places;
	bool isEnd = false;
	for (ASafariPoint* point = network.GetStartPoint(); !isEnd; point = network.GetNextRoadPoint(isEnd))
		places.push_back(point->GetPosition());
	return places;
}

void CheckPlaces(const std::vector<TVector2>& places, const std::vector<TVector2>& expected)
{
	REQUIRE(places.size() == expected.size());
	for (std::size_t i = 0; i < places.size(); ++i)
	{
		CAPTURE(i);
		CHECK(places[i].x == expected[i].x);
		CHECK(places[i].y == expected[i].y);
	}
}

} // namespace

TEST_SUITE("Safari")
{
	TEST_CASE("knows the directions")
	{
		for (int i = 0; i < 8; ++i)
		{
			CHECK(ASafariPath::DetermineDirectionFromFacing(ABlockPath::m_avDir[i]) == static_cast<unsigned int>(i));
			CHECK(ASafariPath::HeadingFromDirection(i).IsEqual(ABlockPath::m_avDir[i]));
			CHECK(ASafariPath::DirectionIsNonDiagonal(i) == (i % 2 == 0));
		}
		// Only directions close to 45 degrees are diagonal: both parts have to be over 0.7.
		CHECK(ASafariPath::DetermineDirectionFromFacing(TVector2(1.0f, 0.9f)) == 6);
		CHECK(ASafariPath::DetermineDirectionFromFacing(TVector2(-0.9f, -1.0f)) == 4);

		TVector2 position(44.4f, 47.6f);
		ASafariPath::MakePositionValid(position, 8);
		CHECK(position.IsEqual(TVector2(40.0f, 48.0f)));
	}

#if JPOG_TEST_TERRAIN
	TEST_CASE("finds a way with gentle turns")
	{
		SafariPark park("jpog_safari_path");
		TVector2 unused(0.0f, 0.0f);
		ASafariPath path;
		// To (40, 32) the way costs 8 and the rest (sqrt(2) * 16 + 8) * 1.1 = 33.7, by (40, 40) 11.3 and 30.0.
		REQUIRE(path.Initialise(TVector2(32.0f, 32.0f), TVector2(64.0f, 48.0f), unused, 1.8f, 6, 0, false));
		CHECK(path.GetLengthInUIBlocks() == 5);
		CHECK(path.GetLengthInMeters() == doctest::Approx(38.627f));
		CHECK(path.GetLastKnownDirection() == 6);
		CHECK_FALSE(path.MustCreateGate());
		CHECK(path.GateList_IsEmpty());
		std::vector<TVector2> places;
		path.Reset();
		do
			places.push_back(path.GetCurrent());
		while (!path.Pop());
		CHECK(path.IsLast());
		CheckPlaces(places, {{64.0f, 48.0f}, {56.0f, 48.0f}, {48.0f, 48.0f}, {40.0f, 40.0f}, {32.0f, 32.0f}});

		// It has to arrive in another direction: 0 is towards larger z.
		REQUIRE(path.Initialise(TVector2(32.0f, 32.0f), TVector2(64.0f, 48.0f), unused, 1.8f, 6, 0, true));
		CHECK(path.GetLastKnownDirection() == 0);

		// A car can't turn round, and the way can't be longer than 1.8 times the distance.
		CHECK_FALSE(path.Initialise(TVector2(32.0f, 32.0f), TVector2(24.0f, 32.0f), unused, 1.8f, 6, 0, false));
		CHECK_FALSE(path.Initialise(TVector2(32.0f, 32.0f), TVector2(32.0f, 32.0f), unused, 1.8f, 6, 0, false));

		// Around a building, but not into it.
		park.terrain->Get().SetUIFlags(48, 32, ASimJPTerrain::s_uiBuilding);
		REQUIRE(path.Initialise(TVector2(16.0f, 32.0f), TVector2(80.0f, 32.0f), unused, 1.8f, 6, 0, false));
		CHECK(path.GetLengthInUIBlocks() == 9);
		CHECK(path.GetLengthInMeters() > 65.0f);
		CHECK_FALSE(path.Initialise(TVector2(16.0f, 32.0f), TVector2(48.0f, 32.0f), unused, 1.8f, 6, 0, false));
	}

	TEST_CASE("avoids steep slopes, mountains and deep water")
	{
		SafariPark park("jpog_safari_hills");
		TVector2 unused(0.0f, 0.0f);
		ASafariPath path;
		const auto canGo = [&]
		{ return path.Initialise(TVector2(16.0f, 32.0f), TVector2(80.0f, 32.0f), unused, 1.8f, 6, 0, false); };
		CHECK(canGo());
		park.terrain->SetCliff(48, 3.5f);
		CHECK(canGo());
		CHECK(ASafariPath::GetGradient(TVector2(16.0f, 32.0f), TVector2(80.0f, 32.0f)) == 3.5f);
		CHECK(ASafariPath::GetGradient(TVector2(80.0f, 32.0f), TVector2(16.0f, 32.0f)) == -3.5f);
		park.terrain->SetCliff(48, 1.0f);
		CHECK_FALSE(canGo());
		park.terrain->SetCliff(0, 6.0f); // the start is at 6 now, the end at 10.5
		TVector2 place(16.0f, 32.0f);
		CHECK_FALSE(ASafariPath::IsPosObstructed(place, 8, false));
		place.x = 80.0f;
		CHECK(ASafariPath::IsPosObstructed(place, 8, false));

		park.terrain->SetCliff(0, -7.0f); // the start is at -1 now
		park.terrain->Get().SetUIFlags(16, 32, ASimJPTerrain::s_uiWater);
		place.x = 16.0f;
		CHECK_FALSE(ASafariPath::IsPosObstructed(place, 8, false));
		park.terrain->SetCliff(0, -0.5f);
		CHECK(ASafariPath::IsPosObstructed(place, 8, false));
	}

	TEST_CASE("builds a way in parts and undoes them")
	{
		SafariPark park("jpog_safari_network");
		ASafariNetworkManager& manager = *AParkManager::GetSafariNetworkManager();
		ASafariNetwork* network = manager.CreateNetwork();
		CHECK(network->GetLastKnownDir() == 99);
		TVector2 unused(0.0f, 0.0f);
		TVector2 start(32.0f, 32.0f);
		TVector2 middle(64.0f, 32.0f);
		TVector2 end(64.0f, 64.0f);
		REQUIRE(network->CreateRoad(start, middle, unused, 6, 0, false));
		CHECK(network->GetPathLength() == 5);
		CHECK(network->GetWaypointCount() == 5);
		REQUIRE(network->CreateRoad(middle, end, unused, network->GetLastKnownDir(), 0, false));
		// The second part goes on after the last point of the first: that is there only once.
		const int numPoints = network->GetWaypointCount();
		CHECK(network->GetPathLength() == numPoints + 1);
		CheckPlaces({GetPlaces(*network).back()}, {end});
		CHECK_FALSE(network->IsNetworkComplete(start, middle));
		CHECK(network->IsNetworkComplete(start, end));
		CHECK(network->GetRoadPoint(middle, false) != nullptr);
		CHECK(manager.GetNetworkFromPosition(64, 32, false) == network);
		CHECK(manager.GetNetworkFromPosition(65, 32, false) == nullptr);

		// Each point takes three of the cells around it.
		const ASimJPTerrain& terrain = park.terrain->Get();
		CHECK(terrain.IsSafariPoint(40, 32));
		CHECK(terrain.IsSafariPoint(24, 32));
		CHECK(terrain.IsSafariPoint(40, 24));
		CHECK_FALSE(terrain.IsSafariPoint(24, 24));

		bool isEnd = true;
		ASafariPoint* point = network->GetStartPoint();
		CHECK(network->GetPreviousPoint() == nullptr);
		CHECK_FALSE(network->IsNextPointEnd());
		CHECK(network->GetNextRoadPoint(isEnd) == network->GetSafariPoint(1));
		CHECK_FALSE(isEnd);
		CHECK(network->GetIteratorIndex() == 1);
		CHECK(network->GetPreviousPoint() == point);
		CHECK(network->GetSafariPoint(numPoints, isEnd) == nullptr);
		CHECK(isEnd);

		TVector2 place(0.0f, 0.0f);
		unsigned int direction = 0;
		CHECK(network->UndoLastSegment(place, direction));
		CHECK(place.IsEqual(middle));
		CHECK(direction == 6);
		CHECK(network->GetWaypointCount() == 5);
		CHECK_FALSE(terrain.IsSafariPoint(64, 64));
		CHECK(terrain.IsSafariPoint(40, 32));
		network->RenderNetwork();
		CheckPlaces(jpog::test::TerrainSelectionAccess::GetFootPrints(park.park.selection),
		            {{32.0f, 32.0f}, {40.0f, 32.0f}, {48.0f, 32.0f}, {56.0f, 32.0f}, {64.0f, 32.0f}});
		CHECK(network->UndoLastSegment(place, direction));
		CHECK(place.IsEqual(start));
		CHECK(network->GetWaypointCount() == 0);
		CHECK(network->GetPathLength() == 0);
		CHECK_FALSE(terrain.IsSafariPoint(40, 32));
		CHECK_FALSE(network->UndoLastSegment(place, direction));
		manager.RemoveNetwork(network);
	}

	TEST_CASE("changes for a gate")
	{
		SafariPark park("jpog_safari_gate");
		ABuildingAnimationSystem animations;
		ParkManagerAccess::SetBuildingAnimSys(&animations);
		ASafariNetworkManager& manager = *AParkManager::GetSafariNetworkManager();
		ASafariNetwork* network = manager.CreateNetwork();
		TVector2 unused(0.0f, 0.0f);
		TVector2 start(48.0f, 16.0f);
		TVector2 end(48.0f, 80.0f);
		REQUIRE(network->CreateRoad(start, end, unused, 0, 0, true));
		CHECK(network->GetWaypointCount() == 9);

		const TVector2 alongZ(0.0f, 1.0f);
		CHECK(manager.CanPlaceGate(48, 48, alongZ));
		CHECK_FALSE(manager.CanPlaceGate(48, 48, TVector2(1.0f, 0.0f)));
		CHECK_FALSE(manager.CanPlaceGate(48, 24, alongZ)); // next to the start
		CHECK(manager.CanPlaceGate(48, 32, alongZ));
		CHECK_FALSE(manager.CanPlaceGate(48, 80, alongZ));
		CHECK_FALSE(manager.CanPlaceGate(100, 100, alongZ));

		// Players can't build a fence over a way (it goes round), so take that away from the cells of the fence for a
		// moment.
		ASimJPTerrain& terrain = park.terrain->Get();
		terrain.SetUIFlags(44, 52, 0);
		terrain.SetUIFlags(52, 52, 0);
		REQUIRE(park.Build(24.0f, 52.0f, 96.0f, 52.0f));
		CHECK(manager.PlaceGate(48, 48).y == 52.0f);
		CHECK(network->GetWaypointCount() == 8);
		AWallUnitNode* gate = park.walls->GetAddonAtPos(48, 48);
		REQUIRE(gate != nullptr);
		const TVector2 gatePlace(gate->GetPosition().x, gate->GetPosition().z);
		CHECK_FALSE(manager.CanDemolishGate(gatePlace));
		CHECK(manager.CanDemolishGate(TVector2(0.0f, 0.0f)));

		// The points on both sides move into the middle of the gate, and the one in the fence is gone.
		const std::vector<TVector2> places = GetPlaces(*network);
		CHECK(places[2].IsEqual(TVector2(48.0f, 32.0f)));
		CHECK(places[3].IsEqual(TVector2(gatePlace.x, 40.0f)));
		CHECK(places[4].IsEqual(TVector2(gatePlace.x, 56.0f)));
		CHECK(places[5].IsEqual(TVector2(48.0f, 64.0f)));
		CHECK(network->GetSafariPoint(3)->IsLinkedToGate());
		CHECK_FALSE(network->GetSafariPoint(4)->IsLinkedToGate());
		CHECK(network->GetSafariPoint(3)->VehicleShouldReduceSpeed());
		CHECK(network->GetSafariPoint(4)->VehicleShouldReduceSpeed());
		CHECK_FALSE(network->GetSafariPoint(5)->VehicleShouldReduceSpeed());

		// Saving keeps what the gate does.
		const jpog::test::TemporaryFolder folder("jpog_safari_save");
		const std::string text = jpog::test::SaveText(folder, [&](ASaveData& data) { network->Serialise(data); });
		CHECK(text.find("AnimName = door1_up;") != std::string::npos);
		CHECK(text.find("AnimName = door2_dn;") != std::string::npos);
		ASafariNetwork* loaded = manager.CreateNetwork();
		jpog::test::LoadText(folder, [&](ASaveData& data) { CHECK(loaded->Deserialise(data)); });
		CHECK(loaded->GetWaypointCount() == 8);
		CHECK(loaded->GetSafariPoint(3)->IsLinkedToGate());
		// Loaded points have the flag 0x40.
		std::string expected = text;
		for (const auto& [saved, after] : std::vector<std::pair<std::string, std::string>>{
		         {"129u", "193u"}, {"132u", "196u"}, {"137u", "201u"}, {"172u", "236u"}})
			expected = std::regex_replace(expected, std::regex("Flags = " + saved), "Flags = " + after);
		CHECK(jpog::test::SaveText(folder, [&](ASaveData& data) { loaded->Serialise(data); }) == expected);
		manager.RemoveNetwork(loaded);

		manager.RemoveNetwork(network);
		CHECK(manager.CanDemolishGate(gatePlace));
		ParkManagerAccess::SetBuildingAnimSys(nullptr);
	}
#endif

#if JPOG_TEST_TERRAIN
	// The players have built these from place to place: between those our ways have to be the same as the original's.
	TEST_CASE("finds the ways of the original's parks")
	{
		struct Island
		{
			const char* szName;
			int iMaxParts;
		};
		for (const Island& island :
		     std::vector<Island>{{"Safari1", 5}, {"Safari2", 13}, {"Safari3", 16}, {"Safari4", 5}, {"Safari5", 7}})
		{
			const std::filesystem::path save = ORIGINAL_ISLANDS / (std::string(island.szName) + ".sav");
			if (!std::filesystem::exists(save))
				return;
			INFO(save.filename().string());
			SafariPark park("jpog_original_safari",
			                jpog::test::LoadIsland(save, [](unsigned int content)
			                                       { return content != ASimJPTerrain::s_uiSafariPoint; }));
			const std::vector<std::uint8_t> bytes = jpog::test::ReadFile(save);
			std::vector<TVector2> places;
			for (const std::string& line : jpog::test::GetSection(
			         jpog::test::SplitLines(std::string(bytes.begin(), bytes.end())), "m_poRoadNetwork"))
			{
				static const std::regex position("Pos = \\{([\\d.]+)f,([\\d.]+)f\\}");
				std::smatch match;
				if (std::regex_search(line, match, position))
					places.emplace_back(std::stof(match[1].str()), std::stof(match[2].str()));
			}
			REQUIRE(places.size() > 20);
			int numParts = 0;
			for (std::size_t first = 0; first + 1 < places.size(); ++numParts)
			{
				std::size_t last = places.size() - 1;
				while (last > first && !FindsSameWay(places, first, last))
					--last;
				REQUIRE(last > first);
				first = last;
			}
			CHECK(numParts == island.iMaxParts);
		}
	}

	TEST_CASE("loads and saves the original's ways")
	{
		SafariPark park("jpog_safari_saves", std::make_unique<jpog::test::TestTerrain>(63));
		ASafariNetworkManager& manager = *AParkManager::GetSafariNetworkManager();
		ASafariNetwork* network = nullptr;
		// The saves were made before the points had the flag 0x80.
		const int count = jpog::test::CheckOriginalSaves(
		    "m_poRoadNetwork",
		    [&](ASaveData& data)
		    {
			    if (network)
				    manager.RemoveNetwork(network);
			    network = manager.CreateNetwork();
			    CHECK(network->Deserialise(data));
			    CHECK(network->GetPathLengthInMeters() > 100.0f);
		    },
		    [&](ASaveData& data) { CHECK(network->Serialise(data)); }, "^\\tFlags = 65u;$");
		CHECK((count == 5 || !std::filesystem::exists(ORIGINAL_ISLANDS)));
		if (network)
			manager.RemoveNetwork(network); // while there is a terrain
	}

	TEST_CASE("loads and saves the original's buildings")
	{
		SafariPark park("jpog_safari_component_saves", std::make_unique<jpog::test::TestTerrain>(63));
		park.folder.Write("Data/Models/garage.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		jpog::test::WriteUnit(park.folder, "garage.ini",
		                      "Unit { TClass = AnimatedBuilding; FootprintX = 1; FootprintY = 1; }\n"
		                      "Animations { Model = garage; }\n"
		                      "Building { NumBuildingAnimations = 1; Anim[0] { Type = ADoorAnimation; Num = 2; } }\n");
		AUnit* garage =
		    park.manager->CreateUnit("garage", Toshi::TVector3(64.0f, 0.0f, 64.0f), Toshi::TVector3::VEC_POSX);
		REQUIRE(garage);
		std::unique_ptr<AVisSafariComponent> component;
		// The saves were made before the points had the flag 0x80. The units and the names aren't here.
		const int count = jpog::test::CheckOriginalSaves(
		    "AVisSafariComponent",
		    [&](ASaveData& data)
		    {
			    component = std::make_unique<AVisSafariComponent>();
			    component->AUnitComponent::Initialise(*garage, garage->GetTypeInfo()->GetProperties());
			    CHECK(static_cast<AUnitComponent&>(*component).Deserialise(data));
		    },
		    [&](ASaveData& data) { CHECK(static_cast<AUnitComponent&>(*component).Serialise(data)); },
		    "^(\\t*UnitPtr|AttractionName) = |^\\t+Flags = 65u;$");
		CHECK((count == 5 || !std::filesystem::exists(ORIGINAL_ISLANDS)));
	}
#endif
}
