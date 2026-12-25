#pragma once

// Stand-ins for what draws the terrain. They log what they get.

#include "terrain/QuietTerrainShader.h"
#include "terrain/TerrainLog.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TTerrainMesh.h"

#include <cstddef>

namespace jpog::test
{

inline constexpr std::size_t NUM_SECTION_VERTICES = 17 * 17;

class FakeTerrainRenderer : public Toshi::TRenderInterface
{
public:
	bool BeginScene() override
	{
		Log("BeginScene\n");
		return true;
	}
	bool EndScene() override
	{
		Log("EndScene\n");
		return true;
	}

	bool CreateDisplay(const DisplayParams*) override { return true; }
	bool DestroyDisplay() override { return true; }
	bool Update(float) override { return true; }
	Toshi::TRenderAdapter::Mode::Device* GetCurrentDevice() const override { return nullptr; }
	const DisplayParams* GetCurrentDisplayParams() const override { return nullptr; }
	Toshi::TRenderContext* CreateRenderContext() override { return nullptr; }
	Toshi::TRenderCapture* CreateCapture() override { return nullptr; }
	void DestroyCapture(Toshi::TRenderCapture*) override {}
	Toshi::TModel* CreateModel(const char*, bool) override { return nullptr; }
};

class FakeTerrainMesh : public Toshi::TTerrainMesh
{
public:
	bool Render() override { return true; }
	bool RenderDecal(Toshi::TTerrainDecal*) override { return true; }
	bool Allocate() override { return true; }
	void Deallocate() override {}
	bool Lock(LockBuffer* buffer) override
	{
		buffer->oVertices.apStreams[0] = m_auiVertices;
		return m_bCanLock;
	}
	void Unlock(unsigned short numVertices, unsigned short numIndices) override
	{
		LogBytes("Unlock", m_auiVertices, sizeof(m_auiVertices));
		Log("%u vertices, %u indices\n", numVertices, numIndices);
	}
	const Toshi::TVector3& GetPosition() const { return m_oPosition; }

	bool m_bCanLock = true;

private:
	unsigned int m_auiVertices[NUM_SECTION_VERTICES] = {};
};

class FakeTerrainShader : public QuietTerrainShader
{
public:
	void RenderToTexture(Toshi::TTerrainMesh* mesh, unsigned int mask, unsigned char* types, unsigned char* strengths,
	                     unsigned char* lights) override
	{
		const Toshi::TVector3& position = static_cast<FakeTerrainMesh*>(mesh)->GetPosition();
		Log("RenderToTexture %a %a %a, mask %x\n", static_cast<double>(position.x), static_cast<double>(position.y),
		    static_cast<double>(position.z), mask);
		LogBytes("types", types, NUM_SECTION_VERTICES);
		LogBytes("strengths", strengths, NUM_SECTION_VERTICES);
		LogBytes("lights", lights, NUM_SECTION_VERTICES);
	}
	void Unknown69(float a, float b) override
	{
		LogValue("water depth", a);
		LogValue("water depth", b);
	}
};

} // namespace jpog::test
