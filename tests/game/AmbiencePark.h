#pragma once

// A park with a terrain and the real effects, for ambience_tests.

#include "game/ParticlePark.h"
#include "game/TestParkManagers.h"
#include "game/TestSoundManager.h"
#include "game/TestTerrain.h"
#include "toshi/lineshader/TLineShader.h"

#include <doctest/doctest.h>
#include <typeinfo>
#include <vector>

#if JPOG_TEST_TERRAIN

namespace jpog::test
{

// The renderer finds these by name, so the linker would drop them.
struct RendererClasses
{
	RendererClasses() { REQUIRE(Toshi::TClass::Find("TLineShaderHAL", nullptr) == &Toshi::TLineShaderHAL::m_sClass); }
};

// 128x128 metres, which are 2x2 blocks.
struct AmbiencePark : RendererClasses, ParticlePark
{
	AmbiencePark()
	{
		// As in the game, which creates it when the detail is set already: one effect of each kind. Creating it with
		// another detail gives no fish.
		AParticleSystem::SetDetail(AParticleSystem::PARTICLEDETAIL_LOW);
		system = static_cast<AParticleSystem*>(GetScheduler().CreateTask(AParticleSystem::m_sClass, nullptr));
		REQUIRE(system->Create());
		REQUIRE(system->CreateModels());
		g_oRandom.SetSeed(1);
		g_eWeather = AWeatherManager::WEATHER_NORMAL;
		g_fWind = 0.0f;
		g_aChannels.clear();
	}
	~AmbiencePark()
	{
		ParkManagerAccess::SetTerrain(&terrain->Get()); // TestRoads removes it
		g_eWeather = AWeatherManager::WEATHER_NORMAL;
		g_fWind = 0.0f;
		g_aChannels.clear();
	}

	// The one effect of a kind, whether it plays or not.
	template <class T> const T& Find()
	{
		const T* found = nullptr;
		for (const auto& particles : ParticleSystemAccess::GetAll(*system))
		{
			const AParticles& effect = *particles;
			if (typeid(effect) == typeid(T))
				found = static_cast<const T*>(&effect);
		}
		REQUIRE(found != nullptr);
		return *found;
	}
	int CountFreeModels(AParticleSystem::MESH mesh) { return ParticleSystemAccess::CountFreeModels(*system, mesh); }
	static std::vector<AParticleSystem::Vertex> GetCorners() // of what was drawn
	{
		std::vector<AParticleSystem::Vertex> corners;
		for (const FakeSysMesh* mesh : FakeSysMesh::s_apRendered)
		{
			const auto* vertices = reinterpret_cast<const AParticleSystem::Vertex*>(mesh->m_aVertices.data());
			corners.insert(corners.end(), vertices, vertices + mesh->m_uiNumVertices);
		}
		return corners;
	}

	// Cells of 8x8 metres, from a corner in metres.
	void Fill(unsigned int left, unsigned int top, unsigned int cellsX, unsigned int cellsZ, unsigned int content)
	{
		for (unsigned int z = 0; z < cellsZ; ++z)
			for (unsigned int x = 0; x < cellsX; ++x)
				terrain->Get().SetUIFlags(left + x * 8, top + z * 8, content);
	}
};

} // namespace jpog::test

#endif
