#include "game/AAnimatableObject.h"
#include "game/AFireParticles.h"
#include "game/AParkStatistics.h"
#include "game/AScrollingState.h"
#include "game/ASmokeParticles.h"
#include "game/AUnitOrders.h"
#include "game/JeepPark.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/TestParticles.h"
#include "game/UnitLink.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <filesystem>
#include <string>
#include <vector>

using jpog::test::g_aChannels;
using jpog::test::g_aEvents;
using jpog::test::g_apParticles;
using jpog::test::JeepPark;
using jpog::test::SafariSteerAccess;
using Toshi::TVector3;
using Events = std::vector<int>;

struct jpog::test::VehicleAccess
{
	explicit VehicleAccess(AUnitVehicle& vehicle) : m_oVehicle(vehicle) {}

	int GetExplodeState() const { return m_oVehicle.m_eExplodeState; }
	float GetSkin() const { return m_oVehicle.m_fSkinTransition; }
	float& HornTime() { return m_oVehicle.m_fHornTime; }
	float GetMinHornTime() const { return m_oVehicle.m_fMinHornTime; }
	float GetWheelTurn() const { return m_oVehicle.m_fWheelTurn; }
	float GetSteering() const { return m_oVehicle.m_fSteeringAngle; }
	float GetTyreHeight(int tyre) const { return m_oVehicle.m_aoTyres[tyre].m_fHeight; }
	void SetTyreHeights(float height) const
	{
		for (auto& tyre : m_oVehicle.m_aoTyres)
			tyre.m_fHeight = height;
	}
	AVisibleUnit& Wheel(int wheel) { return *m_oVehicle.m_apWheels[wheel]; }
	float Angle(const TVector3& a, const TVector3& b) { return m_oVehicle.AngleBetweenVectors(a, b); }
	void BreakDownAfter(float time) { m_oVehicle.UpdateBreakDownProbability(time); }
	void AddParticle(AAnimParticleLibrary::AAnimParticleSetting& setting)
	{
		m_oVehicle.AddParticle(TVector3::VEC_ZERO, &setting);
	}
	void RecreateParticles() { m_oVehicle.RecreateParticleState(); }

private:
	AUnitVehicle& m_oVehicle;
};

using Access = jpog::test::VehicleAccess;

namespace
{

constexpr auto BY_DINOSAUR = AUnit::UnitHurtType{};

std::vector<int> GetSounds()
{
	std::vector<int> sounds;
	for (const auto& channel : g_aChannels)
		sounds.push_back(channel.second.sound);
	return sounds;
}

struct ParticlePark : JeepPark
{
	ParticlePark()
	{
		for (const char* name : {"Jeep_Dust", "Medium_Splash", "Explosion_Smoke", "Explosion_Fire"})
			jpog::test::g_aParticleSettings[name].m_fLifeLostPerSecond = 2.0f;
		jpog::test::g_aParticleSettings["Jeep_Dust"].m_fLifeLostPerSecond = 0.5f;
		jpog::test::g_aParticleSettings["Explosion_Fire"].m_iNumParticles = 25;
		// The settings are found when a car is created.
		car = &CreateJeep();
		car->SetRender(true);
	}
	~ParticlePark()
	{
		units->DestroyAllUnits();
		g_apParticles.clear();
		jpog::test::g_aParticleSettings.clear();
	}
	void Drive(float speed)
	{
		SafariSteerAccess(car->Steer()).Speed() = speed;
		car->Imp_UpdateAesthetics(0.05f);
	}

	TestJeep* car;
};

} // namespace

TEST_SUITE("AUnitVehicle")
{
#if JPOG_TEST_TERRAIN
	TEST_CASE_FIXTURE(JeepPark, "a new car")
	{
		CHECK(jeep->GetUnitHealth() == 100.0f);
		CHECK(jeep->GetNormalisedHealth() == 1.0f);
		CHECK(jeep->GetNormalisedFuelLeft() == 1.0f);
		CHECK_FALSE(jeep->IsUnitDead());
		CHECK_FALSE(jeep->IsJeepInactive());
		CHECK_FALSE(jeep->HasBeenRemoved());
		CHECK_FALSE(jeep->UserHasControl());
		CHECK_FALSE(jeep->SoundState_IsEngineRunning());
		CHECK(jeep->GetVisibility() == 0.6f);
		CHECK(jeep->GetInactiveReason() == AUnitVehicle::REASON_NONE);
		CHECK(jeep->IsUserControlAllowed());
		CHECK(jeep->FinishedBurning());
		CHECK(jeep->IsSerialiseable());
		CHECK(jeep->GetVisitorAttachPoint() != nullptr);
		CHECK(jeep->AreFrontTyresOnGround());
		CHECK(jeep->AreRearTyresOnGround());
		for (int i = 0; i < 4; ++i)
			CHECK(std::string(Access(*jeep).Wheel(i).GetTypeInfo()->GetTypeName().GetCString().GetString(0)) ==
			      "wheel");
	}

	TEST_CASE_FIXTURE(JeepPark, "dinosaurs damage it")
	{
		TestDinosaur& carnivore = Create("trex", TVector3(40.0f, 0.0f, 30.0f));
		TestDinosaur& herbivore = Create("steg", TVector3(20.0f, 0.0f, 30.0f));
		g_aChannels.clear();
		g_aEvents.clear();
		jeep->HurtUnit(10.0f, BY_DINOSAUR, &carnivore);
		CHECK(jeep->GetUnitHealth() == 90.0f);
		CHECK(g_aEvents == Events{0x20});
		CHECK(GetSounds() == std::vector<int>{0x2C4});
		CHECK(jeep->Steer().IsFlagSet(ASafariSteer::FLAG_FLEES));
		// The next message only after 20 seconds.
		jeep->HurtUnit(10.0f, BY_DINOSAUR, &herbivore);
		jeep->Imp_UpdateAesthetics(19.5f);
		jeep->HurtUnit(10.0f, BY_DINOSAUR, &herbivore);
		CHECK(g_aEvents.size() == 1);
		jeep->Imp_UpdateAesthetics(1.0f);
		jeep->HurtUnit(10.0f, BY_DINOSAUR, &herbivore);
		CHECK(g_aEvents == Events{0x20, 0x21});
		// Without a word if nobody did it.
		g_aChannels.clear();
		jeep->HurtUnit(10.0f, BY_DINOSAUR, nullptr);
		CHECK(jeep->GetUnitHealth() == 50.0f);
		CHECK(g_aChannels.empty());

		jeep->HurtUnit(50.0f, BY_DINOSAUR, &carnivore);
		CHECK(jeep->IsUnitDead());
		CHECK(g_aEvents == Events{0x20, 0x21, 0x22});
		CHECK(jeep->GetInactiveReason() == AUnitVehicle::REASON_DESTROYED);
		CHECK(jeep->IsJeepInactive());
		jeep->HurtUnit(50.0f, BY_DINOSAUR, &carnivore);
		CHECK(g_aEvents.size() == 3);
	}

	TEST_CASE_FIXTURE(JeepPark, "negative damage destroys it")
	{
		jeep->HurtUnit(-1.0f, BY_DINOSAUR, &Create("steg", TVector3(20.0f, 0.0f, 30.0f)));
		CHECK(jeep->IsUnitDead());
		CHECK(g_aEvents.back() == 0x23);
	}

	TEST_CASE_FIXTURE(JeepPark, "it burns and is taken away")
	{
		Access access(*jeep);
		jeep->MakeJeepExplode();
		CHECK(access.GetExplodeState() == 1);
		CHECK_FALSE(jeep->FinishedBurning());
		jeep->Imp_UpdateAesthetics(0.5f);
		CHECK(access.GetExplodeState() == 2);
		g_aChannels.clear();
		jeep->Imp_UpdateAesthetics(0.5f);
		CHECK(access.GetExplodeState() == 3);
		CHECK(GetSounds() == std::vector<int>{0x2D6, 0x2D6}); // twice, as in the original
		jeep->Imp_UpdateAesthetics(0.5f);
		CHECK(access.GetSkin() == 0.5f);
		jeep->Imp_UpdateAesthetics(2.0f);
		CHECK(access.GetSkin() == 1.0f);
		CHECK(access.GetExplodeState() == 3);
		jeep->Imp_UpdateAesthetics(1.0f);
		CHECK(access.GetExplodeState() == 4);
		jeep->Imp_UpdateAesthetics(1.5f);
		CHECK(access.GetExplodeState() == 5);
		jeep->Imp_UpdateAesthetics(0.5f);
		CHECK(access.GetExplodeState() == 6);
		CHECK(jeep->FinishedBurning());
		CHECK_FALSE(jeep->HasBeenRemoved());
		jeep->Imp_UpdateAesthetics(0.5f);
		CHECK(jeep->HasBeenRemoved());

		jeep->ActivateJeepRemoveState();
		CHECK(access.GetExplodeState() == 7);
		jeep->Imp_UpdateAesthetics(0.5f);
		CHECK(access.GetExplodeState() == 9);
		jeep->Imp_UpdateAesthetics(8.5f);
		CHECK(access.GetExplodeState() == 8);

		jeep->ResetJeep();
		jeep->RepairJeep();
		CHECK(access.GetExplodeState() == 0);
		CHECK_FALSE(jeep->HasBeenRemoved());
		CHECK(jeep->GetUnitHealth() == 100.0f);
		jeep->ActivateJeepRemoveState();
		CHECK(access.GetExplodeState() == 9);
	}

	TEST_CASE_FIXTURE(JeepPark, "breaks down in bad weather")
	{
		// With 0 it always does.
		Access access(*jeep);
		const auto breaksDown = [&](float time)
		{
			access.BreakDownAfter(time);
			return jeep->GetInactiveReason() == AUnitVehicle::REASON_BROKEN_DOWN;
		};
		jpog::test::g_eWeather = AWeatherManager::WEATHER_HEAVY_RAIN;
		CHECK_FALSE(breaksDown(6.0f)); // not at its depot
		SafariSteerAccess(jeep->Steer()).SetState(ASafariSteer::STATE_RIDE);
		CHECK_FALSE(breaksDown(5.0f));
		jpog::test::g_eWeather = AWeatherManager::WEATHER_LIGHT_RAIN;
		CHECK_FALSE(breaksDown(1.0f));
		jpog::test::g_eWeather = AWeatherManager::WEATHER_HEAT;
		CHECK_FALSE(breaksDown(5.0f)); // it starts again after each try
		CHECK(breaksDown(0.5f));
		CHECK(g_aEvents == Events{0x24});
		jeep->BreakDown();
		CHECK(g_aEvents.size() == 1);
	}

	TEST_CASE_FIXTURE(JeepPark, "the horn")
	{
		Access access(*jeep);
		CHECK(jeep->BeepHorn());
		CHECK(GetSounds() == std::vector<int>{0x2C3});
		CHECK(jeep->Steer().IsFlagSet(ASafariSteer::FLAG_HORN));
		CHECK(access.GetMinHornTime() >= 0.1f);
		CHECK(access.GetMinHornTime() <= 0.2f);
		CHECK_FALSE(jeep->BeepHorn());
		jeep->Imp_UpdateAesthetics(0.25f);
		CHECK(jeep->BeepHorn());
		jeep->Imp_UpdateAesthetics(0.25f);
		jeep->MakeJeepExplode();
		CHECK_FALSE(jeep->BeepHorn());
	}

	TEST_CASE_FIXTURE(JeepPark, "the engine")
	{
		jeep->SoundState_StartEngine();
		CHECK(jeep->SoundState_IsEngineRunning());
		jeep->Imp_UpdateAesthetics(1.0f);
		CHECK(g_aChannels.empty()); // it only starts
		jeep->Imp_UpdateAesthetics(0.5f);
		REQUIRE(GetSounds() == std::vector<int>{0x2C5});
		const jpog::test::TestSound& sound = g_aChannels.begin()->second;
		CHECK_FALSE(sound.isPaused);
		CHECK(sound.pitch == 0.5f);
		SafariSteerAccess(jeep->Steer()).Speed() = 24.0f; // four times its speed, half of which is its pitch
		for (int i = 0; i < 40; ++i)
			jeep->Imp_UpdateAesthetics(0.05f);
		CHECK(sound.pitch == doctest::Approx(2.0f).epsilon(0.01));
		jeep->SoundState_StopEngine();
		CHECK(g_aChannels.empty());
		CHECK_FALSE(jeep->SoundState_IsEngineRunning());
	}

	TEST_CASE_FIXTURE(JeepPark, "the wheels turn and steer")
	{
		Access access(*jeep);
		SafariSteerAccess steer(jeep->Steer());
		steer.Speed() = 5.0f;
		steer.AngularSpeed() = 0.8f;
		jeep->Imp_UpdateAesthetics(0.05f);
		CHECK(access.GetWheelTurn() == doctest::Approx(0.5f));
		CHECK(access.GetSteering() == doctest::Approx(0.3f * 0.4f));
		jeep->Imp_UpdateAesthetics(1.0f); // no more than 0.1 seconds count
		CHECK(access.GetWheelTurn() == doctest::Approx(1.5f));
		CHECK(access.GetSteering() == doctest::Approx(0.12f + 0.3f * 0.28f));
	}

	TEST_CASE_FIXTURE(JeepPark, "falls to the ground")
	{
		Access access(*jeep);
		TVector3 high(30.0f, -5.0f, 30.0f); // y points down
		jeep->Steer().SetPosition(high);
		jeep->GetAnimatableObject()->SetTranslateDirect(high);
		access.SetTyreHeights(-5.0f);
		jeep->Imp_UpdateAesthetics(0.1f);
		CHECK_FALSE(jeep->AreFrontTyresOnGround());
		CHECK_FALSE(jeep->AreRearTyresOnGround());
		float last = -5.0f;
		int steps = 0;
		for (; steps < 60 && !jeep->AreFrontTyresOnGround(); ++steps)
		{
			jeep->Imp_UpdateAesthetics(0.05f);
			CHECK(access.GetTyreHeight(0) >= last);
			last = access.GetTyreHeight(0);
		}
		CHECK(steps > 8); // sqrt(2 * 5 / 24.8) is 0.63 seconds
		CHECK(steps < 16);
		CHECK(jeep->AreRearTyresOnGround());
		CHECK(jeep->Steer().GetPosition().y > -0.2f);
	}

	TEST_CASE_FIXTURE(JeepPark, "the angle between directions")
	{
		Access access(*jeep);
		CHECK(access.Angle(TVector3(2.0f, 0.0f, 0.0f), TVector3(0.0f, 0.0f, 3.0f)) ==
		      doctest::Approx(Toshi::TMath::HALF_PI));
	}

	TEST_CASE_FIXTURE(JeepPark, "trees move when it drives through them")
	{
		jpog::test::g_aShakenTrees.clear();
		terrain.Get().SetUIFlags(30, 30, ASimJPTerrain::s_uiModernTree);
		jeep->Imp_UpdateAesthetics(0.05f);
		CHECK(jpog::test::g_aShakenTrees.empty());
		SafariSteerAccess(jeep->Steer()).Speed() = 1.0f;
		jeep->Imp_UpdateAesthetics(0.05f);
		CHECK(jpog::test::g_aShakenTrees == std::vector<float>{0.3f});
	}

	TEST_CASE_FIXTURE(JeepPark, "the player takes the wheel")
	{
		Toshi::TSystem::GetLocale()->Insert(0x2448, Toshi::TSystem::GetWStringPool()->Get(Toshi::TWString("Empty")));
		Toshi::TSystem::GetLocale()->Insert(0x2449, Toshi::TSystem::GetWStringPool()->Get(Toshi::TWString("Ruined")));
		const auto getHint = [&]
		{
			return std::string(
			    Toshi::TCString(states->GetCurrentHUDState().GetHintMessage().GetLocalisedString()).GetString(0));
		};
		std::vector<AScrollingState*> games;
		jpog::test::g_makeSafariGame = [&]
		{
			games.push_back(new AScrollingState);
			return games.back();
		};
		SafariSteerAccess(jeep->Steer()).Fuel() = 5.0f;
		CHECK(jeep->ExecuteOrder_Move());
		REQUIRE(games.size() == 1);
		CHECK(&states->GetCurrentGameState() == games[0]);
		CHECK(jeep->UserHasControl());
		CHECK(jeep->GetNormalisedFuelLeft() == 1.0f); // the first time only
		SafariSteerAccess(jeep->Steer()).Fuel() = 60.0f;
		CHECK(jeep->ExecuteOrder_DriveControlOrder());
		CHECK(jeep->GetNormalisedFuelLeft() == 0.25f);
		CHECK(games.size() == 2);
		jpog::test::g_makeSafariGame = nullptr;

		// Not at its depot, unless the player drives already.
		SafariSteerAccess(jeep->Steer()).SetState(ASafariSteer::STATE_PARKED);
		TVector3 rest(64.0f, 0.0f, 50.0f);
		jeep->Steer().SetPosition(rest);
		CHECK_FALSE(jeep->IsOrderAllowed_Move());
		g_aChannels.clear();
		CHECK_FALSE(jeep->ExecuteOrder_Move());
		CHECK(GetSounds() == std::vector<int>{0xB});
		rest.z = 48.0f;
		jeep->Steer().SetPosition(rest);
		CHECK(jeep->IsOrderAllowed_Move());

		jeep->AllowUserControl(false);
		CHECK_FALSE(jeep->ExecuteOrder_Move());
		jeep->AllowUserControl(true);
		jeep->SetInactiveReason(AUnitVehicle::REASON_NO_FUEL);
		CHECK_FALSE(jeep->ExecuteOrder_Move());
		CHECK(getHint() == "Empty");
		jeep->ResetJeep();
		jeep->RepairJeep();
		jeep->ActivateJeepRemoveState();
		CHECK_FALSE(jeep->ExecuteOrder_Move());
		CHECK(getHint() == "Ruined");
		jeep->ResetJeep();
		jeep->MakeJeepExplode();
		CHECK_FALSE(jeep->IsOrderAllowed_Move());
	}

	TEST_CASE_FIXTURE(JeepPark, "the safari ends when it is destroyed")
	{
		auto* game = new AScrollingState;
		states->TransferControl(game);
		jpog::test::g_pSafariGameVehicle = jeep;
		jeep->MakeJeepExplode();
		CHECK(states->GetCurrentGameState().IsA(ADefaultState::m_sClass));
		jpog::test::g_pSafariGameVehicle = nullptr;
	}

	TEST_CASE_FIXTURE(JeepPark, "its orders")
	{
		CHECK(AUnitVehicle::StaticGetOrders() == jeep->GetOrders());
		CHECK(jeep->GetOrders() != AUnit::StaticGetOrders());
		CHECK(jeep->IsOrderAllowed_JumpToSafariDepot());
		jpog::test::g_bMissionSafari = true;
		CHECK_FALSE(jeep->IsOrderAllowed_JumpToSafariDepot());
	}

	TEST_CASE_FIXTURE(ParticlePark, "dust")
	{
		Drive(0.0f);
		CHECK(g_apParticles.empty());
		Drive(3.0f);
		REQUIRE(g_apParticles.size() == 4);
		for (const auto& particles : g_apParticles)
		{
			ASplashParticles& dust = dynamic_cast<ASplashParticles&>(*particles.particles);
			CHECK(dust.GetLifeLostPerSecond() == 0.5f);
			CHECK(dust.GetNumParticles() == 48); // 60 * (3 / 6 + 0.3)
			CHECK(dust.GetMaterial() == AParticleSystem::MATERIAL_SMOKE);
			CHECK(dust.GetEmitTime() == 2.0f);
			CHECK(dust.GetOwner() == car);
			CHECK(dust.GetLocator() != nullptr);
			CHECK(dust.IsLooping());
			CHECK(dust.IsConstant());
		}
		Drive(-6.0f);
		CHECK(g_apParticles.size() == 4);
		CHECK(g_apParticles[0].particles->GetNumParticles() == 60);
		Drive(0.0f);
		CHECK_FALSE(g_apParticles[3].AsSplash().IsLooping());
		CHECK(g_apParticles[3].AsSplash().GetEmitTime() == 0.0f);

		terrain.Get().SetUIFlags(30, 30, ASimJPTerrain::s_uiRoad);
		Drive(3.0f);
		CHECK(g_apParticles.size() == 4);
	}

	TEST_CASE_FIXTURE(ParticlePark, "splashes")
	{
		Drive(0.0f);
		jpog::test::g_fnGroundHeight = [](float, float) { return -0.5f; };
		for (int i = 0; i < 20; ++i)
			Drive(0.0f);
		g_aChannels.clear();
		Drive(3.0f);
		REQUIRE(g_apParticles.size() >= 4);
		const ASplashParticles& last = g_apParticles.back().AsSplash();
		CHECK(last.GetMaterial() == AParticleSystem::MATERIAL_SPLASH);
		CHECK(last.GetLifeLostPerSecond() == 0.5f); // that of the dust
		CHECK(last.GetEmitTime() == 2.0f);
		CHECK(last.GetNumParticles() == 48);
		CHECK(GetSounds() == std::vector<int>{0xA6, 0xA9});
		CHECK(g_aChannels.begin()->second.pitch == 2.0f);
		Drive(3.0f);
		CHECK(g_aChannels.size() == 2);
		Drive(0.0f);
		CHECK_FALSE(last.IsLooping());
	}

	TEST_CASE_FIXTURE(ParticlePark, "fire")
	{
		car->MakeJeepExplode();
		car->Imp_UpdateAesthetics(0.5f);
		car->Imp_UpdateAesthetics(0.5f);
		REQUIRE(g_apParticles.size() == 1);
		const auto* fire = dynamic_cast<const AFireParticles*>(g_apParticles[0].particles.get());
		REQUIRE(fire != nullptr);
		CHECK(fire->GetMaterial() == AParticleSystem::MATERIAL_FIRE);
		CHECK(fire->GetNumParticles() == 25);
		car->Imp_UpdateAesthetics(3.5f);
		car->Imp_UpdateAesthetics(1.5f);
		CHECK_FALSE(g_apParticles[0].isStopped);
		car->Imp_UpdateAesthetics(0.5f);
		CHECK(g_apParticles[0].isStopped);

		Access access(*car);
		access.RecreateParticles();
		REQUIRE(g_apParticles.size() == 2);
		CHECK(dynamic_cast<const ASmokeParticles*>(g_apParticles[1].particles.get()) != nullptr);
		CHECK(g_apParticles[1].particles->GetNumParticles() == 20);
		access.AddParticle(jpog::test::g_aParticleSettings["Medium_Splash"]);
		REQUIRE(g_apParticles.size() == 3);
		CHECK(g_apParticles[2].particles->GetMaterial() == AParticleSystem::MATERIAL_SPLASH);
	}

	TEST_CASE_FIXTURE(JeepPark, "saving and loading")
	{
		jeep->HurtUnit(25.0f, BY_DINOSAUR, nullptr);
		jeep->AllowUserControl(false);
		const jpog::test::TemporaryFolder saves("jpog_save_vehicle");
		const std::string text = jpog::test::SaveText(saves, [&](ASaveData& data) { CHECK(jeep->Serialise(data)); });
		TestJeep& loaded = CreateJeep();
		jpog::test::LoadText(saves, [&](ASaveData& data) { CHECK(loaded.Deserialise(data)); });
		CHECK(loaded.GetUnitHealth() == 75.0f);
		CHECK_FALSE(loaded.IsUserControlAllowed());
		CHECK(jpog::test::SaveText(saves, [&](ASaveData& data) { CHECK(loaded.Serialise(data)); }) == text);
	}

	TEST_CASE_FIXTURE(JeepPark, "the original's saves")
	{
		if (!std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands"))
			return;
		Toshi::TPCString name;
		unsigned int id = 0;
		// Without its depot, whose number is in UnitPtr.
		const int count = jpog::test::CheckOriginalSaves(
		    "Unit",
		    [&](ASaveData& data)
		    {
			    data.GetValue("Name", name);
			    data.GetValue("UnitUID", id);
			    jeep->Deserialise(data);
		    },
		    [&](ASaveData& data)
		    {
			    data.PutValue("Name", name);
			    data.PutValue("UnitUID", id);
			    jeep->Serialise(data);
		    },
		    "UnitPtr = ", "$^", "Name = jeep;", "", "AUnitVehicle");
		CHECK(count == 3);
	}
#endif
}
