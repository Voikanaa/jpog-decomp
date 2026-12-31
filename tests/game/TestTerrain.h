#pragma once

// The park's terrain for the tests: flat, with what stands on it and its roads. TTerrainInterface can't be constructed
// yet (#66), so only call functions of it that aren't virtual (CreateDecal does call one).

#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "terrain/TerrainTestSupport.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainQuadTree.h"
#include "toshi/terrain/TTerrainSection.h"

#include <cstddef>
#include <cstdint>
#include <doctest/doctest.h>
#include <memory>
#include <vector>

// The sanitizer of GCC and Clang doesn't accept an object without a constructor call.
#if defined(__SANITIZE_ADDRESS__) && !defined(_MSC_VER)
#define JPOG_TEST_TERRAIN 0
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(undefined_behavior_sanitizer)
#define JPOG_TEST_TERRAIN 0
#endif
#endif
#ifndef JPOG_TEST_TERRAIN
#define JPOG_TEST_TERRAIN 1
#endif

namespace jpog::test
{

struct TerrainAccess
{
	static void Set(Toshi::TTerrainInterface& terrain, ASimJPHeightField* field, Toshi::TTerrainSection* sections,
	                std::unique_ptr<TerrainQuadTree>& tree)
	{
		terrain.m_pHeightField = field;
		terrain.m_pSections = sections;
		field->m_pTerrain = static_cast<ASimJPTerrain*>(&terrain);
		if (field->GetFieldSectionsX() > 2 && field->GetFieldSectionsZ() > 2)
			tree = std::make_unique<TerrainQuadTree>(&terrain);
		terrain.m_pQuadTree = tree.get();
	}
	static void SetShader(Toshi::TTerrainInterface& terrain, Toshi::TTerrainShader* shader)
	{
		terrain.m_pTerrainShader = shader;
	}
};

class TestTerrain
{
public:
	// The size is in sections of 16x16.
	explicit TestTerrain(unsigned int size) : m_oMemory(sizeof(ASimJPTerrain))
	{
		const std::size_t numSections = std::size_t{size} * size;
		m_pSections = std::make_unique<Toshi::TTerrainSection[]>(numSections);
		std::vector<std::uint8_t> bytes;
		Append<std::uint32_t>(bytes, size);
		Append<std::uint32_t>(bytes, size);
		bytes.resize(bytes.size() + 4 + numSections * (sizeof(float) + 16 * 16)); // all heights are 0
		BufferFile file(bytes);
		REQUIRE(m_oField.Deserialise(&file));
		for (unsigned int i = 0; i < size * size; ++i)
			m_pSections[i].SetPos(i % size, i / size);
		Initialise();
	}

	// As the game saves it.
	explicit TestTerrain(const std::vector<std::uint8_t>& save) : m_oMemory(sizeof(ASimJPTerrain))
	{
		BufferFile file(save);
		REQUIRE(m_oField.Deserialise(&file));
		m_pSections = std::make_unique<Toshi::TTerrainSection[]>(std::size_t{m_oField.GetFieldSectionsX()} *
		                                                         m_oField.GetFieldSectionsZ());
		for (unsigned int z = 0; z < m_oField.GetFieldSectionsZ(); ++z)
			for (unsigned int x = 0; x < m_oField.GetFieldSectionsX(); ++x)
				m_pSections[x + z * m_oField.GetFieldSectionsX()].SetPos(x, z);
		Initialise();
	}

	~TestTerrain() { std::destroy_at(&Get().GetNoiseTexture()); }
	TestTerrain(const TestTerrain&) = delete;
	TestTerrain& operator=(const TestTerrain&) = delete;

	ASimJPTerrain& Get() { return m_oMemory.As<ASimJPTerrain>(); }

	// From `x` on the ground is `height` higher than before.
	void SetCliff(unsigned int x, float height)
	{
		for (unsigned int sectionZ = 0; sectionZ < m_oField.GetFieldSectionsZ(); ++sectionZ)
		{
			for (unsigned int sectionX = x / 16; sectionX < m_oField.GetFieldSectionsX(); ++sectionX)
			{
				Toshi::THeightFieldBuffer* buffer = m_oField.LockBuffer(sectionX, sectionZ);
				for (float& value : buffer->m_afHeights)
					value += height;
				m_oField.UnlockBuffer(buffer);
			}
		}
	}

private:
	void Initialise()
	{
		TerrainAccess::Set(Get(), &m_oField, m_pSections.get(), m_pQuadTree);
		std::construct_at(&Get().GetNoiseTexture())
		    ->InitializeTexture(1, 4, 2.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 16.0f, 16.0f);
	}

	Memory m_oMemory;
	ASimJPHeightField m_oField;
	std::unique_ptr<Toshi::TTerrainSection[]> m_pSections;
	std::unique_ptr<TerrainQuadTree> m_pQuadTree; // only for more than 2x2 sections, as it needs that
};

} // namespace jpog::test
