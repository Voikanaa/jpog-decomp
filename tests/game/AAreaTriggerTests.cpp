// Areas of the map and what must be in them. Expected values are worked out by hand.

#include "game/ALensFlareParticles.h"
#include "game/AMusterTrigger.h"
#include "game/JeepPark.h"
#include "game/SaveFixture.h"
#include "game/TestGameKernel.h"
#include "game/TestParticles.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <string>

using jpog::test::g_apParticles;
using Toshi::TCString;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

struct LensFlares
{
	LensFlares() { jpog::test::g_hasLensFlares = true; }
	~LensFlares()
	{
		jpog::test::g_hasLensFlares = false;
		g_apParticles.clear();
	}
};

struct TimedTrigger : AMusterTrigger
{
	using AMusterTrigger::IsConditionMet;
};

// Around (40, 50); each side to the left of the next.
void SetArea(AAreaTrigger& trigger)
{
	TVector2 corners[4] = {{20.0f, 40.0f}, {60.0f, 40.0f}, {60.0f, 60.0f}, {20.0f, 60.0f}};
	trigger.SetTriggerArea(corners, 4);
}

} // namespace

TEST_SUITE("AAreaTrigger")
{
	TEST_CASE("the area and its target")
	{
		AAreaTrigger trigger;
		CHECK(trigger.GetTargetPos().x == 0.0f);
		SetArea(trigger);
		CHECK(trigger.GetTriggerPosition(0).x == 20.0f);
		CHECK(trigger.GetTargetPos().x == 40.0f);
		CHECK(trigger.GetTargetPos().y == 50.0f);
		CHECK(trigger.IsPositionInArea(TVector2(59.0f, 41.0f)));
		CHECK_FALSE(trigger.IsPositionInArea(TVector2(61.0f, 41.0f)));
		CHECK_FALSE(trigger.IsPositionInArea(TVector2(59.0f, 39.0f)));
		trigger.SetTargetPos(TVector2(1.0f, 2.0f));
		SetArea(trigger); // keeps it
		CHECK(trigger.GetTargetPos().x == 1.0f);
	}

	TEST_CASE("lights along the edges")
	{
		const LensFlares flares;
		{
			AAreaTrigger trigger;
			SetArea(trigger);
			CHECK_FALSE(trigger.IsVisible());
			trigger.SetVisible(true);
			trigger.SetVisible(true); // once
			CHECK(trigger.IsVisible());
			REQUIRE(g_apParticles.size() == 4);
			int numLong = 0;
			for (const auto& test : g_apParticles)
			{
				auto& edge = dynamic_cast<ALensFlareParticles&>(*test.particles);
				const bool isLong = edge.GetPosition().x == 40.0f;
				numLong += isLong ? 1 : 0;
				CHECK(edge.GetNumParticles() == (isLong ? 6 : 3)); // 40 m and 20 m (2.5 is rounded to 2)
				CHECK(edge.GetFadeFactor() == 1.0f / (isLong ? 180.0f * 180.0f : 170.0f * 170.0f));
			}
			CHECK(numLong == 2);
			trigger.SetVisible(false);
			CHECK_FALSE(trigger.IsVisible());
			CHECK(g_apParticles[3].isStopped);
			trigger.SetVisible(true);
			CHECK(g_apParticles.size() == 8);
			SetArea(trigger); // hides it, too
			CHECK_FALSE(trigger.IsVisible());
			trigger.SetVisible(true);
		}
		CHECK(g_apParticles.back().isStopped);
	}

	TEST_CASE("saving")
	{
		const TestGameKernel kernel;
		const LensFlares flares;
		AAreaTrigger trigger;
		SetArea(trigger);
		trigger.SetVisible(true);
		trigger.SetTargetPos(TVector2(1.0f, 2.0f));
		AAreaTrigger other;
		const std::string text = jpog::test::CheckSaved(trigger, other);
		CHECK(text.find("Target = ") != std::string::npos);
		CHECK(other.IsVisible());
		CHECK(other.IsPositionInArea(TVector2(59.0f, 41.0f)));
	}
}

TEST_SUITE("AMusterTrigger")
{
	TEST_CASE("needs enough dinosaurs of each type")
	{
		jpog::test::JeepPark park;
		park.Create("steg", TVector3(30.0f, 0.0f, 50.0f));
		park.Create("steg", TVector3(50.0f, 0.0f, 50.0f));
		TestDinosaur& raptor = park.Create("raptor", TVector3(100.0f, 0.0f, 50.0f));

		AMusterTrigger trigger;
		SetArea(trigger);
		const auto count = [&](const char* name)
		{ return trigger.GetDinoCount(Toshi::TSystem::GetCStringPool()->Get(TCString(name))); };
		CHECK(count("steg") == 2);
		CHECK(count("raptor") == 0);
		CHECK(trigger.IsTriggered()); // needs nothing yet
		trigger.ResetTrigger();
		trigger.AddRequiredDinoType(TCString("steg"), 2);
		CHECK(trigger.IsTriggered());

		TimedTrigger both;
		SetArea(both);
		both.AddRequiredDinoType(TCString("steg"), 2);
		both.AddRequiredDinoType(TCString("raptor"), 1);
		CHECK_FALSE(both.IsConditionMet(0.0f));
		raptor.SetPosition(TVector3(40.0f, 0.0f, 50.0f));
		CHECK_FALSE(both.IsConditionMet(1.5f)); // looks again after two seconds
		CHECK(both.IsConditionMet(0.5f));
		raptor.SetPosition(TVector3(100.0f, 0.0f, 50.0f));
		CHECK_FALSE(both.IsConditionMet(2.0f));
	}

	TEST_CASE("saving")
	{
		const TestGameKernel kernel;
		AMusterTrigger trigger;
		SetArea(trigger);
		trigger.AddRequiredDinoType(TCString("steg"), 2);
		trigger.AddRequiredDinoType(TCString("raptor"), 1);
		AMusterTrigger other;
		const std::string text = jpog::test::CheckSaved(trigger, other);
		CHECK(text.find("m_iRequiredCount = 2") != std::string::npos);
	}
}
