// The effects on buildings, such as the smoke of a damaged one. Expected values are worked out by hand.

#include "game/AAnimatableObject.h"
#include "game/AAvoidanceBeconParticles.h"
#include "game/ABuildingParticles.h"
#include "game/ALocator.h"
#include "game/ASmokeParticles.h"
#include "game/ASparkParticles.h"
#include "game/ParticlePark.h"

#include <doctest/doctest.h>

namespace
{

constexpr char SETTINGS[] = R"(Particles
{
	NumEffects = 3;
	Effect[0] { Name = "Smoke"; Type = Smoke; RemoveWhenFinished = 0;
		Start { numparticles = 10; } End { numparticles = 30; } }
	Effect[1] { Name = "Sparks1"; Type = Sparks; RemoveWhenFinished = 1;
		Start { particletype = "spark"; numparticles = 10; lifelostpersec = 1; } End { lifelostpersec = 2; } }
	Effect[2] { Name = "Rings"; Type = Becon; Start { numparticles = 4; } End { numparticles = 4; } }
})";

struct Park : jpog::test::ParticlePark
{
	Park()
	{
		Load(SETTINGS);
		CreateSystem();
	}
	~Park() { Load("Particles { NumEffects = 0; }"); }

	// The first bone of a building.
	ALocator CreateLocator()
	{
		ALocator locator;
		locator.SetLocator(CreateBuilding("").GetAnimatableObject()->GetModelInstance(), 0);
		return locator;
	}

	void Load(const char* settings)
	{
		folder.Write("Data/Particle/buildpar.txt", jpog::test::ToBytes(settings));
		ABuildingParticles::LoadSettings();
	}
};

// It starts at a health of 600 and is full at 200.
struct Effect : ABuildingParticles
{
	Effect(ALocator& locator, const char* settings) : ABuildingParticles(locator)
	{
		SetStartHealth(600);
		SetEndHealth(200);
		SetSettings(settings);
	}
	int Count() const { return GetParticles() != nullptr ? GetParticles()->GetNumParticles() : -1; }
};

} // namespace

TEST_SUITE("ABuildingParticles")
{
	TEST_CASE("it gets stronger when the health falls")
	{
		Park park;
		ALocator locator = park.CreateLocator();
		Effect smoke(locator, "SMOKE");
		CHECK(smoke.GetType() == ABuildingParticles::TYPE_SMOKE);
		smoke.Create(1000);
		CHECK(smoke.Count() == -1);
		smoke.SetHealth(600);
		CHECK(dynamic_cast<ASmokeParticles*>(smoke.GetParticles()) != nullptr);
		CHECK(smoke.Count() == 10);
		smoke.SetHealth(400);
		CHECK(smoke.Count() == 20);
		smoke.SetHealth(100);
		CHECK(smoke.Count() == 30);
		smoke.SetHealth(601);
		CHECK(smoke.Count() == -1);
	}

	TEST_CASE("over time it follows the health slowly")
	{
		Park park;
		ALocator locator = park.CreateLocator();
		Effect smoke(locator, "Smoke");
		smoke.Create(1000);
		smoke.SetHealth(400);
		smoke.Update(0.5f); // 800
		CHECK(smoke.Count() == -1);
		smoke.Update(0.75f); // 500
		CHECK(smoke.Count() == 15);
		smoke.SetRender(false);
		CHECK(smoke.Count() == -1);
		smoke.SetRender(true);
		CHECK(smoke.Count() == 15);
		smoke.Update(1.0f); // no less than 400
		CHECK(smoke.Count() == 20);
	}

	TEST_CASE("some stop below the end")
	{
		Park park;
		ALocator locator = park.CreateLocator();
		Effect sparks(locator, "Sparks1");
		sparks.Create(500); // at full strength
		const auto* particles = dynamic_cast<ASparkParticles*>(sparks.GetParticles());
		REQUIRE(particles != nullptr);
		CHECK(particles->GetLifeLostPerSecond() == 2.0f);
		CHECK(particles->IsLooping());
		CHECK_FALSE(particles->IsConstant());
		sparks.SetHealth(400);
		CHECK(particles->GetLifeLostPerSecond() == 1.5f);
		CHECK(sparks.Count() == 15); // to the usual 20
		sparks.SetHealth(200);
		CHECK(sparks.Count() == -1);
	}

	TEST_CASE("some play with the aesthetic effect")
	{
		Park park;
		ALocator locator = park.CreateLocator();
		Effect smoke(locator, "Smoke");
		smoke.SetLinkedToAestheticEffect();
		smoke.Create(100);
		smoke.SetHealth(100);
		CHECK(smoke.Count() == -1);
		smoke.SetAestheticEffectActive(true);
		CHECK(smoke.Count() == 35); // more than at the end
		smoke.SetAestheticEffectActive(false);
		CHECK(smoke.Count() == -1);
	}

	TEST_CASE("the rings of a beacon, and unknown settings")
	{
		Park park;
		ALocator locator = park.CreateLocator();
		Effect rings(locator, "Rings");
		rings.Create(100);
		CHECK(rings.GetType() == ABuildingParticles::TYPE_BEACON);
		REQUIRE(dynamic_cast<AAvoidanceBeconParticles*>(rings.GetParticles()) != nullptr);
		CHECK(rings.GetParticles()->GetMaterial() == AParticleSystem::MATERIAL_WAVE);
		Effect none(locator, "Nothing");
		none.Create(100);
		none.SetHealth(50);
		none.SetRender(true);
		none.Update(1.0f);
		CHECK_FALSE(none.HasSettings());
		CHECK(none.Count() == -1);
	}
}
