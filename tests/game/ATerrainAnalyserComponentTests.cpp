#include "game/ATerrainAnalyserComponent.h"
#include "game/TestParkManagers.h"
#include "game/TestTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"

#include <doctest/doctest.h>

using Toshi::TVector2;

TEST_CASE("ATerrainAnalyserComponent: trees in view" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	// Flat, 128x128, with trees in one section of 16x16.
	jpog::test::TestTerrain terrain(8);
	jpog::test::ParkManagerAccess::SetTerrain(&terrain.Get());
	terrain.Get().PlaceTreeRegion(16, 32, 32, 48, false);

	ATerrainAnalyserComponent component(32.0f, nullptr);
	component.Initialise();
	const float fieldOfView = Toshi::TMath::PI / 4.0f; // to each side
	// From (16, 41) to (48, 87): 2x3 sections.
	CHECK(component.DetermineScore(TVector2(16.0f, 64.0f), TVector2(1.0f, 0.0f), fieldOfView) == 1.0f / 6.0f);
	// Looking away: from (0, 41) to (15, 87).
	component.SetAnalyserRange(100.0f);
	CHECK(component.DetermineScore(TVector2(80.0f, 64.0f), TVector2(1.0f, 0.0f), fieldOfView) == 0.0f);
	// Far from the island a photo shows all of it, as in the original.
	component.SetAnalyserRange(32.0f);
	CHECK(component.DetermineScore(TVector2(-100.0f, -100.0f), TVector2(1.0f, 0.0f), fieldOfView) == 1.0f / 64.0f);
	CHECK(ATerrainAnalyserComponent().GetScoreMultiplier() == 200.0f);

	jpog::test::ParkManagerAccess::SetTerrain(nullptr);
}
