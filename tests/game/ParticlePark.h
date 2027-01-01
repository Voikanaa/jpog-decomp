#pragma once

#include "game/AModel.h"
#include "game/AOptions.h"
#include "game/AParticleSystem.h"
#include "game/ASplashParticles.h"
#include "game/AWorldCamera.h"
#include "game/CameraFixture.h"
#include "game/SwitchShaders.h"
#include "game/TestStates.h"
#include "render/FakeRenderer.h"
#include "toshi/render/TRenderContext.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <string>
#include <vector>

namespace jpog::test
{

struct ParticleSystemAccess
{
	// The effects that belong to a unit.
	static std::vector<ASplashParticles*> FindOwned(AParticleSystem& system, const AUnit* owner)
	{
		std::vector<ASplashParticles*> owned;
		for (const auto& particles : system.m_aParticles)
			if (auto* splash = dynamic_cast<ASplashParticles*>(particles.get()); splash && splash->GetOwner() == owner)
				owned.push_back(splash);
		return owned;
	}
	static const auto& GetAll(const AParticleSystem& system) { return system.m_aParticles; }
	static int CountFreeModels(const AParticleSystem& system, AParticleSystem::MESH mesh)
	{
		return system.m_aFreeModels[mesh].Count();
	}
};

inline Bytes ToBytes(const std::string& text)
{
	return {text.begin(), text.end()};
}

// What AParticleSystem::Create loads.
inline void WriteParticleFiles(const TemporaryFolder& folder)
{
	for (const char* model :
	     {"bird02", "fish", "object01", "object02", "object03", "object04", "object05", "object06", "object07",
	      "object08", "object09", "object10", "object11", "object12", "object14", "object15", "GunShell"})
		folder.Write((std::string("Data/Models/") + model + ".tmd").c_str(), MakeModel(MakeSkeleton()));
	SkeletonOptions wall;
	wall.moreBones = {"Object04_01", "Other", "object05_02"};
	for (const char* model : {"wall_s", "wall_m", "wall_l"})
		folder.Write((std::string("Data/Models/") + model + ".tmd").c_str(), MakeModel(MakeSkeleton(wall)));
	std::filesystem::create_directories(folder.Get() / "Data/Particle");
	folder.Write("Data/Particle/rope.dds", ToBytes("12345678"));
	folder.Write("Data/Particle/Smoke2.ppm", ToBytes("P6\n# test\n2 1\n255\n\x01\x02\x03\x04\x05\x06"));
	folder.Write("Data/Particle/Fire.ppm", ToBytes("P7\n1 1\n255\nBGRA"));
}

// A park with particles, at the default detail (low).
struct ParticlePark : CameraManagerFixture
{
	ParticlePark()
	    : CameraManagerFixture("ParticleSystem"), context(renderer), oldContext(renderer.GetCurrentRenderContext())
	{
		WriteParticleFiles(folder);
		REQUIRE(cameras->SetCameraType(&AWorldCamera::m_sClass));
		UseSwitchShaders();
		renderer.IncRefCount(nullptr); // or the last terrain would delete it
		renderer.SetCurrentRenderContext(&context);
		g_oStates.renderer = &renderer;
		FakeSysMesh::s_apRendered.clear();
	}
	~ParticlePark()
	{
		if (system != nullptr)
		{
			system->DestroyModels();
			GetScheduler().DestroyTask(*system);
			GetScheduler().Update();
		}
		FakeSysMesh::s_apRendered.clear();
		g_oStates.renderer = nullptr;
		renderer.SetCurrentRenderContext(oldContext);
	}

	void CreateSystem()
	{
		system = static_cast<AParticleSystem*>(GetScheduler().CreateTask(AParticleSystem::m_sClass, nullptr));
		AParticleSystem::SetDetail(
		    AParticleSystem::PARTICLEDETAIL_HIGH); // so that Create changes it, whatever ran before
		REQUIRE(system->Create());
	}

	void Render()
	{
		FakeSysMesh::s_apRendered.clear();
		system->Render(planes, 0);
	}

	AOptions options;
	FakeRenderContext context;
	Toshi::TRenderContext* oldContext;
	AParticleSystem* system = nullptr;
	Toshi::TPlane planes[6];
};

} // namespace jpog::test
