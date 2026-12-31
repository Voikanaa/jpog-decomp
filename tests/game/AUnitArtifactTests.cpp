// A lure that is thrown onto the ground. Expected values are worked out by hand.

#include "game/AStationarySteer.h"
#include "game/AUnitArtifact.h"
#include "game/JeepPark.h"
#include "game/SaveFixture.h"
#include "game/TestParticles.h"
#include "game/TestSoundManager.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <string>

using jpog::test::g_aParticleSettings;
using jpog::test::g_apParticles;
using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

class TestLure : public AUnitArtifact
{
public:
	TClass& GetClass() const override;
	bool IsHerbivoreLure() override { return true; }
	void Move(float time) { Imp_UpdateAesthetics(time); }
	static TClass m_sClass;

protected:
	void LoadINX() override {}

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(TestLure, AUnitArtifact)

struct Park : jpog::test::JeepPark
{
	Park()
	{
		AddConstants("LureBounceFactor = 0.3; LureRollFriction = 0.5; LureCollisionRadius = 0.1; ", "");
		TestLure::m_sClass.InitialiseStatic();
		jpog::test::WriteUnit(folder, "testlure.ini",
		                      "Unit { TClass = TestLure; }\nTraits { Health = 1; }\nAnimations { Model = raptor; }\n");
		lure = Create();
	}
	~Park()
	{
		units->DestroyAllUnits();
		g_aParticleSettings.clear();
		g_apParticles.clear();
	}
	using JeepPark::Create;

	TestLure* Create()
	{
		AUnit* unit = units->CreateUnit("testlure", TVector3(40.0f, -2.0f, 40.0f), TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(unit != nullptr);
		return static_cast<TestLure*>(unit);
	}

	TestLure* lure;
};

} // namespace

TEST_SUITE("AUnitArtifact")
{
	TEST_CASE("rolls until it lies still")
	{
		Park park;
		TestLure& lure = *park.lure;
		CHECK_FALSE(lure.IsAtRest());
		CHECK(lure.IsSerialiseable());
		int steps = 0;
		while (steps < 1000 && !lure.IsAtRest())
		{
			lure.Move(0.05f);
			++steps;
		}
		CHECK(lure.IsAtRest());
		const TVector3 position = lure.GetSteer().GetPosition();
		CHECK(position.x > 40.0f); // it was thrown towards (3, 0, 1)
		CHECK(position.z > 40.0f);
		lure.RefreshObject(); // puts it on the ground
		lure.Move(0.05f);
		CHECK(lure.GetSteer().GetPosition().x == position.x);
	}

	TEST_CASE("its gas")
	{
		Park park;
		park.lure->EmitLureGas(); // there is no such effect
		CHECK(g_apParticles.empty());
		auto& setting = g_aParticleSettings["Lure_Herb"];
		setting.m_iNumParticles = 7;
		setting.m_fLifeLostPerSecond = 0.5f;
		park.lure->EmitLureGas();
		REQUIRE(g_apParticles.size() == 1);
		const ASplashParticles& gas = g_apParticles[0].AsSplash();
		CHECK(gas.IsLooping());
		CHECK(gas.IsConstant());
		CHECK(gas.GetLifeLostPerSecond() == 0.5f);
		CHECK(gas.GetMaterial() == AParticleSystem::MATERIAL_SMOKE);
		park.units->DestroyAllUnits();
		CHECK(g_apParticles[0].isStopped);
	}

	TEST_CASE("attracts those that like it")
	{
		Park park;
		TestDinosaur& herbivore = park.Create("steg", TVector3(50.0f, 0.0f, 40.0f));
		TestDinosaur& carnivore = park.Create("raptor", TVector3(60.0f, 0.0f, 40.0f));
		park.lure->CheckForNearbyDinos();
		CHECK(herbivore.IsNearLure());
		CHECK_FALSE(carnivore.IsNearLure());
		TestDinosaur& late = park.Create("steg", TVector3(45.0f, 0.0f, 40.0f));
		park.lure->Move(6.0f);
		park.lure->CheckForNearbyDinos();
		CHECK_FALSE(late.IsNearLure());
		park.lure->Move(1.0f);
		park.lure->CheckForNearbyDinos();
		CHECK(late.IsNearLure());
	}

	TEST_CASE("saving")
	{
		Park park;
		park.lure->SetVelocity(TVector3(1.0f, 0.0f, 2.0f));
		CHECK(park.lure->GetSteerClass().GetName() == AStationarySteer::m_sClass.GetName());
		const std::string text = jpog::test::CheckSaved<AUnitArtifact>(*park.lure, *park.Create());
		CHECK(!text.empty());
	}
}
