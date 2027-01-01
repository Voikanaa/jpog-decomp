#pragma once

// The park's terrain for the tests: flat, with what stands on it and its roads, and without a renderer.

#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "terrain/QuietTerrainShader.h"
#include "terrain/TerrainTestSupport.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainInterface.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <vector>

namespace jpog::test
{

struct TerrainAccess
{
	static void SetShader(Toshi::TTerrainInterface& terrain, Toshi::TTerrainShader* shader)
	{
		terrain.m_pTerrainShader = shader;
	}
};

class TestTerrain
{
public:
	// The size is in sections of 16x16.
	explicit TestTerrain(unsigned int size) : TestTerrain(MakeFlatSave(size)) {}

	// As the game saves it.
	explicit TestTerrain(const std::vector<std::uint8_t>& save)
	{
		std::uint32_t size[2];
		REQUIRE(save.size() > sizeof(size));
		std::memcpy(size, save.data(), sizeof(size));
		m_oTerrain.Create(size[0], size[1], nullptr, "terrain");
		BufferFile file(save);
		REQUIRE(m_oTerrain.GetHeightField()->Deserialise(&file));
		m_oTerrain.UpdateQuadTree(0, 0, size[0], size[1]);
		TerrainAccess::SetShader(m_oTerrain, &m_oShader);
	}

	TestTerrain(const TestTerrain&) = delete;
	TestTerrain& operator=(const TestTerrain&) = delete;

	ASimJPTerrain& Get() { return m_oTerrain; }

	// From `x` on the ground is `height` higher than before.
	void SetCliff(unsigned int x, float height)
	{
		Toshi::THeightField& field = *m_oTerrain.GetHeightField();
		for (unsigned int sectionZ = 0; sectionZ < field.GetFieldSectionsZ(); ++sectionZ)
		{
			for (unsigned int sectionX = x / 16; sectionX < field.GetFieldSectionsX(); ++sectionX)
			{
				Toshi::THeightFieldBuffer* buffer = field.LockBuffer(sectionX, sectionZ);
				for (float& value : buffer->m_afHeights)
					value += height;
				field.UnlockBuffer(buffer);
			}
		}
	}

private:
	// Draws nothing in advance, as that needs a renderer.
	class Terrain : public ASimJPTerrain
	{
	public:
		void Precache() override {}
	};

	static std::vector<std::uint8_t> MakeFlatSave(unsigned int size)
	{
		std::vector<std::uint8_t> bytes;
		Append<std::uint32_t>(bytes, size);
		Append<std::uint32_t>(bytes, size);
		bytes.resize(bytes.size() + 4 + std::size_t{size} * size * (sizeof(float) + 16 * 16)); // all heights are 0
		return bytes;
	}

	QuietTerrainShader m_oShader;
	Terrain m_oTerrain;
};

} // namespace jpog::test
