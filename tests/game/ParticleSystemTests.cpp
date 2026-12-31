#include "game/AAnimatableObject.h"
#include "game/AAvoidanceBeconParticles.h"
#include "game/ABloodParticles.h"
#include "game/ACamera.h"
#include "game/AFireParticles.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/ALensFlareLocatorParticles.h"
#include "game/AModel.h"
#include "game/AMusterPulseParticles.h"
#include "game/AOptions.h"
#include "game/AParticleSystem.h"
#include "game/ARopeParticles.h"
#include "game/AShellParticles.h"
#include "game/ASmokeParticles.h"
#include "game/ASparkParticles.h"
#include "game/AWorldCamera.h"
#include "game/ParticlePark.h"
#include "game/TestSoundManager.h"
#include "render/FakeRenderer.h"
#include "toshi/render/TRenderContext.h"

#include <cmath>
#include <doctest/doctest.h>
#include <filesystem>
#include <string>
#include <vector>

using jpog::test::FakeSysMesh;
using Toshi::TPlane;
using Toshi::TVector3;

using jpog::test::ParticlePark;

TEST_SUITE("AParticleSystem")
{
	TEST_CASE("the materials have names")
	{
		CHECK(AParticleSystem::FindMaterial("Data/Particle/Fire") == AParticleSystem::MATERIAL_FIRE);
		CHECK(AParticleSystem::FindMaterial("data/particle/ROPE") == AParticleSystem::MATERIAL_ROPE);
		CHECK(AParticleSystem::FindMaterial("Fire") == AParticleSystem::MATERIAL_NONE);
	}

	TEST_CASE("splashes come out over time and end")
	{
		ParticlePark park;
		park.CreateSystem();
		ASplashParticles* splash = park.system->CreateSplashParticles(TVector3(0.0f, 0.0f, 0.0f), TVector3::VEC_NEGY,
		                                                              1.0f, 2.0f, 0.5f, 1.0f, 3.0f, 0.4f);
		REQUIRE(splash != nullptr);
		CHECK(splash->GetNumParticles() == 40);
		splash->SetLifeLostPerSecond(1.0f);
		splash->SetEmission(AAnimParticleLibrary::EMIT_LINEAR, 1.0f);
		CHECK(splash->Update(0.25f));
		CHECK(splash->GetNumParticles() == 10); // 39 * 0.25 + 1
		CHECK(splash->Update(0.125f));          // the time goes twice as fast
		CHECK(splash->GetNumParticles() == 25);
		for (int i = 0; i < 3; ++i)
			CHECK(splash->Update(0.125f));
		CHECK(splash->GetNumParticles() == 40);
		CHECK_FALSE(splash->Update(1.0f));

		splash->SetConstant(true);
		CHECK(splash->Update(1.0f));
		splash->SetConstant(false);
		splash->SetLooping(true);
		CHECK(splash->Update(2.0f));
		CHECK(splash->Update(0.5f));
		splash->SetLooping(false);
		CHECK_FALSE(splash->Update(2.0f));
	}

	TEST_CASE("too many particles change nothing")
	{
		ASmokeParticles smoke;
		smoke.SetNumParticles(33);
		CHECK(smoke.GetNumParticles() == 33);
		smoke.SetNumParticles(321);
		CHECK(smoke.GetNumParticles() == 64); // two blocks
		smoke.SetNumParticles(320);
		CHECK(smoke.GetNumParticles() == 320);
	}

	TEST_CASE("a setting")
	{
		AAnimParticleLibrary::AAnimParticleSetting setting;
		setting.m_iNumParticles = 25;
		setting.m_bLoop = true;
		setting.m_fEmitTime = 3.0f;
		ASplashParticles splash;
		splash.SetSetting(setting);
		CHECK(splash.GetNumParticles() == 25);
		CHECK(splash.IsLooping());
		CHECK_FALSE(splash.IsConstant());
		CHECK(splash.GetEmitTime() == 3.0f);
		CHECK(splash.GetLifeLostPerSecond() == 1.2f);
		splash.Deinitialize();
		CHECK(splash.GetNumParticles() == 0);
		CHECK_FALSE(splash.IsLooping());
	}

	TEST_CASE("the effects draw a picture for each particle")
	{
		ParticlePark park;
		park.CreateSystem();
		const TVector3 place(0.0f, 0.0f, 0.0f);
		AParticles* effect = nullptr;
		int count = 0;
		SUBCASE("smoke")
		{
			effect = park.system->CreateSmokeParticles(place);
			count = 100;
		}
		SUBCASE("fire")
		{
			effect = park.system->CreateFireParticles(place);
			count = 20;
		}
		SUBCASE("sparks")
		{
			effect = park.system->CreateSparkParticles(place, TVector3::VEC_NEGY, 0.1f, 1.0f, 2.0f, 0.3f);
			count = 30;
		}
		SUBCASE("blood")
		{
			effect = park.system->CreateBloodParticles(place, TVector3::VEC_NEGY, 1.0f, 2.0f, 0.1f, 1.0f, 2.0f, 0.3f);
			count = 30;
		}
		REQUIRE(effect != nullptr);
		CHECK(effect->Update(0.01f)); // the blood comes out only now
		effect->SetNumVisibleParticles(count);
		CHECK(effect->GetNumParticles() == count);
		park.Render();
		REQUIRE_FALSE(FakeSysMesh::s_apRendered.empty());
		const FakeSysMesh& mesh = *FakeSysMesh::s_apRendered.front();
		const int drawn = effect->GetNumVisibleParticles();
		CHECK(drawn > 0);
		CHECK(mesh.m_uiNumVertices == drawn * 4);
		park.system->StopParticles(effect);
		park.Render();
		CHECK(FakeSysMesh::s_apRendered.empty());
	}

	TEST_CASE("the lamps of the park")
	{
		ALensFlareGroupParticles::SetLight(9, TVector3(1.0f, -5.0f, 0.0f));
		ALensFlareGroupParticles lamps;
		lamps.Initialize();
		CHECK(lamps.Add(9, TVector3::VEC_ZERO, 0.0f) == 0);
		CHECK(lamps.Add(9, TVector3::VEC_ZERO, 0.0f) == 1);
		CHECK(lamps.Add(9, TVector3::VEC_ZERO, 0.0f) == 2);
		CHECK(lamps.GetNumLights() == 3);
		lamps.Remove(9, 1);
		lamps.Remove(9, -1);
		CHECK(lamps.GetNumLights() == 2);
		CHECK(lamps.Add(9, TVector3::VEC_ZERO, 0.0f) == 1); // the free place
		CHECK(lamps.Add(9, TVector3::VEC_ZERO, 0.0f) == 3);
		for (int i = lamps.GetNumLights(); i < 255; ++i)
			lamps.Add(9, TVector3::VEC_ZERO, 0.0f);
		CHECK(lamps.GetNumLights() == 255);
		CHECK(lamps.Add(9, TVector3::VEC_ZERO, 0.0f) == -1);
	}

	TEST_CASE("the lamps are turned and get smaller far away")
	{
		ParticlePark park;
		park.CreateSystem();
		ALensFlareGroupParticles::SetLight(9, TVector3(1.0f, -5.0f, 0.0f));
		ALensFlareGroupParticles* lamps = park.system->CreateLensFlareGroupParticles();
		REQUIRE(lamps != nullptr);
		const TVector3 camera = park.cameras->GetActiveCamera()->GetPosition();
		lamps->Add(9, camera, 1.5707964f);
		lamps->Add(9, camera + TVector3(200.0f, 0.0f, 0.0f), 0.0f);
		park.Render();
		CHECK(FakeSysMesh::s_apRendered.empty()); // not until they are shown
		lamps->Show();
		CHECK(lamps->Update(0.1f));
		park.Render();
		REQUIRE(FakeSysMesh::s_apRendered.size() == 1);
		const FakeSysMesh& mesh = *FakeSysMesh::s_apRendered[0];
		CHECK(mesh.m_uiNumVertices == 8);
		const auto& corners = mesh.m_aVertices;
		CHECK((corners[0].x + corners[3].x) / 2.0f == doctest::Approx(camera.x));
		CHECK((corners[0].z + corners[3].z) / 2.0f == doctest::Approx(camera.z - 1.0f));
		CHECK((corners[0].y + corners[3].y) / 2.0f == doctest::Approx(camera.y - 5.0f));
		CHECK(corners[4].x == corners[7].x); // too far
		CHECK(corners[4].y == corners[7].y);
	}

	TEST_CASE("lens flares fade")
	{
		ALensFlareParticles flares;
		flares.Initialize();
		flares.FadeIn(1.0f);
		CHECK_FALSE(flares.IsLit());
		flares.LightUp(1.0f);
		CHECK(flares.Update(0.5f));
		CHECK(flares.IsLit());
		flares.Dim(1.0f);
		CHECK_FALSE(flares.IsLit());
		CHECK(flares.Update(2.0f));
		flares.FadeOut(1.0f);
		CHECK(flares.Update(0.5f));
		CHECK_FALSE(flares.Update(1.0f));

		ALensFlareLocatorParticles vehicle;
		vehicle.Initialize();
		CHECK(vehicle.IsLit());
		CHECK_FALSE(vehicle.Update(0.1f)); // without a unit
	}

	TEST_CASE("a rope is drawn as two strips between its points")
	{
		ParticlePark park;
		park.CreateSystem();
		ARopeParticles* rope = park.system->CreateRopeParticles();
		REQUIRE(rope != nullptr);
		CHECK(park.system->GetAnimParticleLibrary() != nullptr);
		rope->SetRopeWidth(2.0f);
		rope->AddPoint(TVector3(0.0f, 0.0f, 0.0f));
		park.Render(); // one point is no rope
		CHECK(FakeSysMesh::s_apRendered.empty());

		rope->AddPoint(TVector3(0.0f, -4.0f, 0.0f));
		rope->AddPoint(TVector3(0.0f, -4.0f, 0.0f));
		CHECK(rope->GetVertsPerNumParticles(1) == 16);
		park.Render();
		REQUIRE(FakeSysMesh::s_apRendered.size() == 1);
		const FakeSysMesh& mesh = *FakeSysMesh::s_apRendered[0];
		CHECK(mesh.m_uiNumVertices == 16);
		CHECK(mesh.m_uiNumIndices == 24);
		CHECK(mesh.m_aVertices[0].y == -4.0f); // the far end first
		CHECK(mesh.m_aVertices[1].y == 0.0f);
		CHECK(mesh.m_aVertices[0].z == -mesh.m_aVertices[2].z);
		CHECK(std::abs(mesh.m_aVertices[0].z) == 1.0f);
		CHECK(std::abs(mesh.m_aVertices[4].x) == 1.0f);
		CHECK(mesh.m_aVertices[0].uiColour == 0xFFFFFFFF);
		CHECK(mesh.m_aVertices[8].y == 0.0f); // a section without a length
		const std::vector<unsigned short> indices(mesh.m_aIndices.begin(), mesh.m_aIndices.begin() + 12);
		CHECK(indices == std::vector<unsigned short>{0, 0, 1, 2, 3, 3, 4, 4, 5, 6, 7, 7});

		park.system->StopParticles(rope);
		park.Render();
		CHECK(FakeSysMesh::s_apRendered.empty());
	}

	TEST_CASE("there is a fixed number of each effect")
	{
		ParticlePark park;
		park.CreateSystem();
		std::vector<ARopeParticles*> ropes;
		while (ARopeParticles* rope = park.system->CreateRopeParticles())
			ropes.push_back(rope);
		CHECK(ropes.size() == 10);
		park.system->StopParticles(ropes[3]);
		CHECK(park.system->CreateRopeParticles() == ropes[3]);
		CHECK(park.system->CreateRopeParticles() == nullptr);
		park.system->StopAllParticles();
		CHECK(park.system->CreateRopeParticles() != nullptr);
		CHECK(park.system->CreateRainParticles() == nullptr);
	}

	TEST_CASE("a gun shell falls to the ground")
	{
		ParticlePark park;
		park.CreateSystem();
		// Up is negative.
		AShellParticles* shell = park.system->CreateShell(TVector3(20.0f, -3.0f, 20.0f), TVector3(1.0f, -1.0f, 0.0f),
		                                                  AParticleSystem::MESH_GUNSHELL);
		REQUIRE(shell != nullptr);
		CHECK(shell->GetMeshType() == AParticleSystem::MESH_GUNSHELL);
		int updates = 0;
		while (updates < 1000 && shell->Update(1.0f / 30.0f))
			++updates;
		CHECK(updates > 10);
		CHECK(updates < 200);

		// The system then keeps it for the next shot.
		int shells = 1;
		while (park.system->CreateShell(TVector3(20.0f, 1.0f, 20.0f), TVector3(0.0f, 0.0f, 0.0f),
		                                AParticleSystem::MESH_GUNSHELL) != nullptr)
			++shells;
		CHECK(shells == 10);
		park.GetScheduler().Update();
		CHECK(park.system->CreateShell(TVector3(20.0f, 1.0f, 20.0f), TVector3(0.0f, 0.0f, 0.0f),
		                               AParticleSystem::MESH_GUNSHELL) != nullptr);
	}

	TEST_CASE("models are lent for a frame")
	{
		ParticlePark park;
		park.CreateSystem();
		REQUIRE(park.system->CreateModels());
		REQUIRE(park.system->CreateShell(TVector3(20.0f, -50.0f, 20.0f), TVector3(0.0f, -1.0f, 0.0f),
		                                 AParticleSystem::MESH_GUNSHELL) != nullptr);
		for (int i = 0; i < 40; ++i) // more often than there are models
			park.Render();
		CHECK(park.system->GetVisibleWildlifeScore() == 0.0f);
		park.system->InitModelParents();
		CHECK(park.system->DestroyModels());
		park.Render(); // without a model
	}

	TEST_CASE("another detail makes everything again")
	{
		ParticlePark park;
		park.CreateSystem();
		REQUIRE(park.system->CreateRopeParticles() != nullptr);
		AParticleSystem::SetDetail(AParticleSystem::PARTICLEDETAIL_HIGH);
		int ropes = 0;
		while (park.system->CreateRopeParticles() != nullptr)
			++ropes;
		CHECK(ropes == 10);
		CHECK(park.system->OnLostDevice());
		CHECK(park.system->CreateRopeParticles() == nullptr);
		CHECK(park.system->OnResetDevice());
		CHECK(park.system->CreateRopeParticles() != nullptr);
		AParticleSystem::SetDetail(AParticleSystem::PARTICLEDETAIL_LOW);
	}

	TEST_CASE("pictures face the camera")
	{
		ParticlePark park;
		park.CreateSystem();
		park.Render();
		const TVector3 middle = park.system->GetTLVertOffset() + park.system->GetBRVertOffset();
		CHECK(middle.Magnitude() == doctest::Approx(0.0f));
		const TVector3 edge = park.system->GetTRVertOffset() - park.system->GetTLVertOffset();
		CHECK(edge.Magnitude() == doctest::Approx(1.0f));
		CHECK(park.system->GetRightVertOffset().Magnitude() == doctest::Approx(0.5f));
		CHECK(park.system->GetNumClipPlanes() == 0);
	}

	TEST_CASE("the rings of a beacon")
	{
		ParticlePark park;
		ASoundManager sounds;
		jpog::test::g_aChannels.clear();
		park.CreateSystem();
		const TVector3 place(1.0f, 0.0f, 2.0f);
		AAvoidanceBeconParticles* rings = park.system->CreateAvoidanceBeconParticles(place);
		REQUIRE(rings != nullptr);
		CHECK(rings->GetNumParticles() == 2);
		CHECK(rings->GetPosition() == place);
		CHECK(rings->GetMaterial() == AParticleSystem::MATERIAL_WAVE);
		CHECK(rings->IsPulsing());
		// The first ring has a life of 0.8, loses 0.6 each second and starts again at -0.2, with a sound.
		CHECK(rings->Update(1.6f));
		CHECK(jpog::test::g_aChannels.empty());
		CHECK(rings->Update(0.1f));
		CHECK(jpog::test::g_aChannels.size() == 1);
		rings->StopPulsing();
		CHECK(rings->Update(0.1f));
		CHECK(rings->IsPulsing());
		rings->StopNow();
		CHECK(rings->Update(0.1f)); // it waits
		CHECK_FALSE(rings->IsPulsing());
		rings->StartPulsing();
		CHECK(rings->IsPulsing());
		jpog::test::g_aChannels.clear();
	}

	TEST_CASE("the ring of a splash ends")
	{
		ParticlePark park;
		park.CreateSystem();
		AAvoidanceBeconParticles* ring = park.system->CreateWaterSplashParticles(TVector3::VEC_ZERO);
		REQUIRE(ring != nullptr);
		CHECK(ring->GetNumParticles() == 1);
		CHECK(ring->Update(1.3f));
		CHECK_FALSE(ring->Update(0.1f)); // 0.8 / 0.6 s
	}

	TEST_CASE("the wave of a ranger")
	{
		ParticlePark park;
		park.CreateSystem();
		AMusterPulseParticles* wave = park.system->CreateMusterPulseParticles();
		REQUIRE(wave != nullptr);
		CHECK(wave->GetNumParticles() == 0);
		wave->Pulse(TVector3(3.0f, 0.0f, 4.0f), TVector3(0.0f, 0.0f, 1.0f), 100.0f);
		CHECK(wave->GetNumParticles() == 2);
		CHECK(wave->GetFadeFactor() == 1.0f / 40000.0f); // the range is 40
		CHECK(wave->Update(1.1f));
		CHECK(wave->Update(0.7f));
		CHECK_FALSE(wave->Update(0.1f));
	}
}
