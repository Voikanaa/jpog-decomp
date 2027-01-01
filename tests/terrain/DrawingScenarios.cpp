#include "terrain/DrawingScenarios.h"

#include "render/FakeRenderer.h"
#include "terrain/Numbers.h"
#include "terrain/QuietTerrainShader.h"
#include "terrain/TerrainLog.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TGrassMesh.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TTerrainMesh.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainDecal.h"
#include "toshi/terrain/TTerrainDecalMesh.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

using namespace Toshi;

namespace jpog::test
{

namespace
{

// What the fake shaders answer.
bool g_bHighEnd = true;
bool g_bDetail = false;
bool g_bGrass = true;
bool g_bCanLock = true;

void LogVector(const char* name, const TVector3& value)
{
	LogValues(name, {value.x, value.y, value.z});
}

const char* GetNameOf(TResource* resource)
{
	return resource == nullptr ? "nothing" : resource->GetName();
}

// The state that a mesh is drawn with.
void LogState()
{
	TRenderInterface* renderer = TRenderInterface::GetInterface();
	TRenderContext* context = renderer->GetCurrentRenderContext();
	LogBytes("  model view", &context->GetModelViewMatrix(), sizeof(TMatrix44));
	LogBytes("  light directions", &renderer->GetLightDirectionMatrix(), sizeof(TMatrix44));
	LogBytes("  light colours", &renderer->GetLightColourMatrix(), sizeof(TMatrix44));
	LogBytes("  ambient", &context->GetAmbientColour(), sizeof(TVector4));
	Log("  clip flags %x\n", static_cast<unsigned int>(context->GetClipFlags()));
}

class DrawnMaterial : public TTerrainMaterial
{
public:
	void SetUVMatrix(TMatrix44*, int) override {}
	void OnDestroy() override
	{
		TTerrainMaterial::OnDestroy();
		Log("destroy a terrain material\n");
	}
};
FakeClass<DrawnMaterial> g_oMaterialClass("TDrawnMaterial", TMaterial::m_sClass);

class DrawnMesh : public TTerrainMesh
{
public:
	bool Render() override
	{
		LogVector("TTerrainMesh::Render", m_oPosition);
		Log("  flags %x, levels %x, %s material\n", m_uiFlags, m_uiLODs, GetMaterial() == nullptr ? "no" : "a");
		LogState();
		return true;
	}
	bool RenderDecal(TTerrainDecal* decal) override
	{
		LogVector("RenderDecal", m_oPosition);
		Log("  type %x\n", decal->GetType());
		return true;
	}
	bool Create(unsigned int flags, unsigned short maxVertices, unsigned short maxIndices) override
	{
		if (s_iNumCreated++ == 0)
			Log("TTerrainMesh::Create %x %u %u\n", flags, maxVertices, maxIndices);
		return TTerrainMesh::Create(flags, maxVertices, maxIndices);
	}
	bool Allocate() override { return true; }
	void Deallocate() override {}
	bool Lock(LockBuffer* buffer) override
	{
		static const LockBuffer s_oEmpty = {};
		Log("Lock, %s\n", std::memcmp(buffer, &s_oEmpty, sizeof(LockBuffer)) == 0 ? "empty" : "not empty");
		std::memset(s_afVertices, 0, sizeof(s_afVertices));
		buffer->oVertices.apStreams[0] = s_afVertices;
		return g_bCanLock;
	}
	void Unlock(unsigned short numVertices, unsigned short numIndices) override
	{
		LogVector("Unlock", m_oPosition);
		const unsigned int size = g_bHighEnd ? 1 : g_bDetail ? 7 : 5;
		if (g_bHighEnd)
			LogBytes("  vertices", s_afVertices, numVertices * sizeof(unsigned int));
		else
			LogValues("  vertices", std::vector<float>(s_afVertices, s_afVertices + numVertices * size));
		LogBytes("  behind them", s_afVertices + numVertices * size,
		         sizeof(s_afVertices) - numVertices * size * sizeof(float));
		Log("  %u vertices, %u indices\n", numVertices, numIndices);
	}
	const TVector3& GetPosition() const { return m_oPosition; }

	static inline int s_iNumCreated = 0;

private:
	static inline float s_afVertices[17 * 17 * 8];
};
FakeClass<DrawnMesh> g_oMeshClass("TDrawnMesh", TMesh::m_sClass);

class DrawnTerrainShader : public QuietTerrainShader
{
public:
	bool Create() override
	{
		Log("TTerrainShader::Create\n");
		return QuietTerrainShader::Create();
	}
	bool IsHighEndTerrain() override { return g_bHighEnd; }
	bool IsTerrainDetailPass() override { return g_bDetail; }
	TTerrainMaterial* CreateMaterial(const char* name) override
	{
		Log("TTerrainShader::CreateMaterial %s\n", name == nullptr ? "(null)" : name);
		return static_cast<TTerrainMaterial*>(GetRenderer()->CreateResource(&g_oMaterialClass, name, this));
	}
	TTerrainMesh* CreateMesh(const char* name) override
	{
		return static_cast<TTerrainMesh*>(GetRenderer()->CreateResource(&g_oMeshClass, name, this));
	}
	void RenderToTexture(TTerrainMesh* mesh, unsigned int mask, unsigned char* types, unsigned char* strengths,
	                     unsigned char* lights) override
	{
		LogVector("RenderToTexture", static_cast<DrawnMesh*>(mesh)->GetPosition());
		Log("  mask %x\n", mask);
		LogBytes("  types", types, 17 * 17);
		LogBytes("  strengths", strengths, 17 * 17);
		LogBytes("  lights", lights, 17 * 17);
	}
	void SetSkySize(unsigned int a, unsigned int b, float c, float d) override
	{
		LogValues("SetSkySize", {static_cast<float>(a), static_cast<float>(b), c, d});
	}
	void SetWaterSize(unsigned int a, unsigned int b, float c, float d) override
	{
		LogValues("SetWaterSize", {static_cast<float>(a), static_cast<float>(b), c, d});
	}
	void SetSunTheta(float value) override { LogValue("SetSunTheta", value); }
	void SetSunIntensity(float value) override { LogValue("SetSunIntensity", value); }
	void SetBetaRayMult(float value) override { LogValue("SetBetaRayMult", value); }
	void SetBetaMieMult(float value) override { LogValue("SetBetaMieMult", value); }
	void SetInscatteringMult(float value) override { LogValue("SetInscatteringMult", value); }
	void SetHG(float value) override { LogValue("SetHG", value); }
	void EnableRenderEnvMap(bool enable) override { Log("EnableRenderEnvMap %d\n", enable); }
	bool HasTerrain() const { return m_pTerrain != nullptr; }
};

class DrawnGrassMesh : public TGrassMesh
{
public:
	bool Create(int type, const TVector3& position) override
	{
		if (s_iNumCreated++ == 0)
		{
			LogVector("TGrassMesh::Create", position);
			Log("  type %d\n", type);
		}
		m_iNumber = s_iNumCreated;
		return TGrassMesh::Create(type, position);
	}
	bool ComputeHeightStream() override
	{
		LogVector("ComputeHeightStream", m_oPosition);
		TTerrainInterface* terrain = TTerrainInterface::GetTerrainInterface();
		LogValue("  height", terrain->GetLODHeight(m_oPosition.x + 3.3f, m_oPosition.z + 4.6f));
		return true;
	}
	bool Render() override
	{
		LogVector("TGrassMesh::Render", m_oPosition);
		Log("  mesh %d, flags %x\n", m_iNumber, static_cast<unsigned int>(m_iSectionFlags));
		LogState();
		return true;
	}
	static inline int s_iNumCreated = 0;

protected:
	bool Allocate() override { return true; }
	void Deallocate() override {}

private:
	int m_iNumber = 0;
};
FakeClass<DrawnGrassMesh> g_oGrassMeshClass("TDrawnGrassMesh", TMesh::m_sClass);

class DrawnGrassShader : public TGrassShader
{
public:
	bool Create(TTerrainInterface* terrain) override
	{
		Log("TGrassShader::Create %d\n", terrain == TTerrainInterface::GetTerrainInterface());
		m_pTerrain = terrain;
		return TShader::Create();
	}
	void ResetGrass(TTerrainInterface* terrain) override
	{
		Log("ResetGrass %d\n", terrain == TTerrainInterface::GetTerrainInterface());
		m_pTerrain = terrain;
	}
	TGrassMesh* CreateMesh(const char* name) override
	{
		return static_cast<TGrassMesh*>(GetRenderer()->CreateResource(&g_oGrassMeshClass, name, this));
	}
	float GetAlphaFar() override { return 60.0f; }
	bool IsGrass() override { return g_bGrass; }

	void Flush() override {}
	void Render(TRenderPacket*) override {}
	bool IsLightScattering() override { return {}; }
	void SetLightScattering(bool) override {}
	TGrassMaterial* CreateMaterial(const char*) override { return {}; }
	void SetSunTheta(float) override {}
	void SetSunIntensity(float) override {}
	void SetBetaRayMult(float) override {}
	void SetBetaMieMult(float) override {}
	void SetInscatteringMult(float) override {}
	void SetHG(float) override {}
	void SetReflectance(float) override {}
	float GetSunTheta() override { return {}; }
	float GetSunIntensity() override { return {}; }
	float GetBetaRayMult() override { return {}; }
	float GetBetaMieMult() override { return {}; }
	float GetInscatteringMult() override { return {}; }
	float GetHG() override { return {}; }
	float GetReflectance() override { return {}; }
	void SetAmbient(TVector3&) override {}
	void SetSun(TVector3&) override {}
	void SetAlphaNear(float) override {}
	void SetAlphaFar(float) override {}
	float GetAlphaNear() override { return {}; }
	bool IsCapableGrass(TTerrainShader*) override { return {}; }
	void EnableGrass(bool) override {}
};

class DrawnWaterShader : public TWaterShader
{
public:
	bool Create(TTerrainInterface* terrain) override
	{
		Log("TWaterShader::Create %d\n", terrain == TTerrainInterface::GetTerrainInterface());
		return TWaterShader::Create(terrain);
	}
	void ResetWater(TTerrainInterface* terrain) override
	{
		Log("ResetWater %s\n", terrain == nullptr ? "nothing" : "a terrain");
		TWaterShader::ResetWater(terrain);
	}

	void Flush() override {}
	void Render(TRenderPacket*) override {}
	bool Render() override { return {}; }
	TWaterMaterial* CreateMaterial(const char*) override { return {}; }
	TWaterMesh* CreateMesh(const char*) override { return {}; }
	void SetSunTheta(float) override {}
	void SetSunIntensity(float) override {}
	void SetBetaRayMult(float) override {}
	void SetBetaMieMult(float) override {}
	void SetInscatteringMult(float) override {}
	void SetHG(float) override {}
	void SetReflectance(float) override {}
	float GetSunTheta() override { return {}; }
	float GetSunIntensity() override { return {}; }
	float GetBetaRayMult() override { return {}; }
	float GetBetaMieMult() override { return {}; }
	float GetInscatteringMult() override { return {}; }
	float GetHG() override { return {}; }
	float GetReflectance() override { return {}; }
	void SetAmbient(TVector3&) override {}
	void SetSun(TVector3&) override {}
	void SetLightColours(TVector3&, TVector3&) override {}
};

// A mesh of a decal.
class DrawnSysMesh : public FakeSysMesh
{
public:
	using FakeSysMesh::Create;
	bool Create(unsigned int flags, unsigned short maxVertices, unsigned short maxIndices) override
	{
		Log("TSysMesh::Create %x %u %u\n", flags, maxVertices, maxIndices);
		return FakeSysMesh::Create(flags, maxVertices, maxIndices);
	}
	void Unlock(unsigned short numVertices, unsigned short numIndices) override
	{
		Log("TSysMesh::Unlock %u %u\n", numVertices, numIndices);
		FakeSysMesh::Unlock(numVertices, numIndices);
		std::vector<float> positions;
		std::vector<unsigned int> colours;
		for (const SysVertex& vertex : m_aVertices)
		{
			positions.insert(positions.end(), {vertex.x, vertex.y, vertex.z, vertex.u, vertex.v});
			colours.push_back(vertex.uiColour);
		}
		LogValues("  vertices", positions);
		LogBytes("  colours", colours.data(), colours.size() * sizeof(unsigned int));
		LogBytes("  indices", m_aIndices.data(), m_aIndices.size() * sizeof(unsigned short));
	}
	void SetZBias(int bias) override { Log("SetZBias %d\n", bias); }
	bool Render() override
	{
		Log("TSysMesh::Render %u vertices, material %s, %d\n", m_uiNumVertices, GetNameOf(GetMaterial()), m_bUnknown51);
		LogState();
		return true;
	}
	void OnDestroy() override
	{
		FakeSysMesh::OnDestroy();
		Log("destroy a mesh\n");
	}
};
FakeClass<DrawnSysMesh> g_oSysMeshClass("TDrawnSysMesh", TMesh::m_sClass);

class DrawnSysShader : public FakeSysShader
{
public:
	TSysMesh* CreateMesh(const char* name) override
	{
		return static_cast<TSysMesh*>(GetRenderer()->CreateResource(&g_oSysMeshClass, name, this));
	}
};

class DrawnLineShader : public TNullResource
{
};

class DrawingRenderer : public FakeRenderer
{
public:
	bool CreateSystemResources() override
	{
		static FakeClass<FakeTextureFactory> s_oTextures("TTextureFactoryHAL", TTextureFactory::m_sClass);
		static FakeClass<FakeVertexFactory> s_oVertices("TVertexFactoryResource",
		                                                TVertexFactoryResourceInterface::m_sClass);
		static FakeClass<FakeIndexFactory> s_oIndices("TIndexFactoryResource",
		                                              TIndexFactoryResourceInterface::m_sClass);
		static FakeClass<FakeScene> s_oScene("TScene", TResource::m_sClass);
		static FakeClass<FakeSkinShader> s_oSkin("TSkinShaderHAL", TShader::m_sClass);
		static FakeClass<DrawnSysShader> s_oSys("TSysShaderHAL", TShader::m_sClass);
		static FakeClass<DrawnLineShader> s_oLine("TLineShaderHAL", TShader::m_sClass);
		static FakeClass<DrawnTerrainShader> s_oTerrain("TTerrainShaderHAL", TShader::m_sClass);
		static FakeClass<DrawnGrassShader> s_oGrass("TGrassShaderHAL", TShader::m_sClass);
		static FakeClass<DrawnWaterShader> s_oWater("TWaterShaderHAL", TShader::m_sClass);
		return TRenderInterface::CreateSystemResources();
	}
	TRenderContext* CreateRenderContext() override { return new FakeRenderContext(*this); }
};

class DrawnHeightField : public THeightField
{
};
FakeClass<DrawnHeightField> g_oHeightFieldClass("TDrawnHeightField", THeightField::m_sClass);

// Has ground, light and grass of ours on random heights.
class DrawnTerrain : public TTerrainInterface
{
public:
	DrawnTerrain(TRenderInterface& renderer, unsigned int size, unsigned int seed)
	{
		Create(g_oHeightFieldClass, size, size, &renderer, "terrain");
		// So that no section has random neighbours.
		for (unsigned int i = 0; i < size * size; ++i)
		{
			THeightField* field = GetHeightField();
			THeightFieldBuffer* buffer = field->LockBuffer(i % size, i / size);
			std::fill(std::begin(buffer->m_afHeights), std::end(buffer->m_afHeights), 0.0f);
			field->UnlockBuffer(buffer);
		}
		Numbers numbers(seed);
		for (unsigned int z = 0; z < size; ++z)
		{
			for (unsigned int x = 0; x < size; ++x)
			{
				THeightFieldBuffer* buffer = LockBuffer(x, z);
				const float base = numbers.Float(-4.0f, 9.0f);
				const float range = (x + z) % 3 == 0 ? 0.7f : 5.0f;
				for (float& height : buffer->m_afHeights)
					height = base + numbers.Float(-range, range);
				UnlockBuffer(buffer);
			}
		}
		UpdateQuadTree(0, 0, size, size);
		// Like the game, which marks what has to be drawn onto the textures.
		for (unsigned int i = 0; i < size * size; ++i)
			AddSectionFlags(i % size, i / size, numbers.UInt(0, 4) << 20);
	}

	void ComputeStrataBuffer(TStrataFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ, unsigned int lod,
	                         unsigned int) override
	{
		Log("ComputeStrataBuffer %u %u %u\n", sectionX, sectionZ, lod);
		// From one kind of ground up to all.
		const unsigned int first = sectionX * 37 % 256;
		const unsigned int range = sectionZ % 4 == 0 ? 1 : sectionZ * 50;
		for (unsigned int i = 0; i < std::size(buffer.m_aui8Strata); ++i)
			buffer.m_aui8Strata[i] = static_cast<unsigned char>(
			    std::min(255u, sectionX % 5 == 0 ? (sectionX == 0 ? 0u : 255u) : first + i * 7 % range));
		buffer.m_ui8LOD = static_cast<unsigned char>(lod);
	}
	void ComputeShadowBuffer(TShadowFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ, unsigned int lod,
	                         unsigned int) override
	{
		Log("ComputeShadowBuffer %u %u %u\n", sectionX, sectionZ, lod);
		for (unsigned int i = 0; i < std::size(buffer.m_aui8Sunlight); ++i)
		{
			buffer.m_aui8Sunlight[i] = static_cast<unsigned char>(i * 3 + sectionX * 11);
			buffer.m_aui8Strengths[i] = static_cast<unsigned char>(i * 5 + sectionZ * 13);
		}
		buffer.m_ui8LOD = static_cast<unsigned char>(lod);
	}
	void ComputeAuxBuffer(unsigned int x, unsigned int z) override { Log("ComputeAuxBuffer %u %u\n", x, z); }
	unsigned int ComputeGrassMask(TTerrainSection* section) override
	{
		unsigned int x;
		unsigned int z;
		section->GetPos(x, z);
		return (x * 5 + z * 3) % 16;
	}
	using TTerrainInterface::ActivateTerrainSection;
};

void LogSection(TTerrainSection* section)
{
	signed char low;
	signed char high;
	section->GetBounds(low, high);
	// Without its time stamp.
	Log("section: flags %x, ground %d to %d, LOD %u\n", section->GetFlags(), low, high, section->GetLOD());
}

void LogCounts(TTerrainInterface& terrain)
{
	Log("%d meshes, %d and %d buffers taken\n", terrain.GetActiveMeshCount(), terrain.GetNumThrashedStrata(),
	    terrain.GetNumThrashedShadow());
	Log("defaults %u %u %u %u\n", TTerrainInterface::s_ui32DefaultMeshBufferCacheSize,
	    TTerrainInterface::s_ui32DefaultStrataBufferCacheSize, TTerrainInterface::s_ui32DefaultShadowBufferCacheSize,
	    TTerrainInterface::s_ui32DefaultGrassMeshCacheSize);
}

// The names of the shaders in the order they draw in, and how many things each has made.
void LogShaders(TRenderInterface& renderer)
{
	TResource* first = renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHADERS)->Child();
	TResource* shader = first;
	do
	{
		int count = 0;
		TResource* child = shader->Child();
		if (child != nullptr)
		{
			TResource* next = child;
			do
			{
				++count;
				next = next->Next();
			} while (next != child);
		}
		Log("shader %s: %d\n", shader->GetName(), count);
		shader = shader->Next();
	} while (shader != first);
}

// Some of each type, over one section and over many.
std::vector<TTerrainDecal*> MakeDecals(DrawnTerrain& terrain, TMaterial* material, TLightingNode* node,
                                       Numbers& numbers, float size)
{
	std::vector<TTerrainDecal*> decals;
	for (unsigned int type : {TTerrainDecal::TYPE_TESSELATED, TTerrainDecal::TYPE_FLAT, TTerrainDecal::TYPE_SNAPPED,
	                          TTerrainDecal::TYPE_MESH, TTerrainDecal::TYPE_POLYS})
	{
		for (unsigned int i = 0; i < 6; ++i)
		{
			const int flags = static_cast<int>(type | i % 4);
			const TVector3 colour(numbers.Float(0.0f, 1.0f), numbers.Float(0.5f, 1.5f), numbers.Float(0.0f, 1.0f));
			const TVector2 centre(numbers.Float(5.0f, size - 5.0f), numbers.Float(5.0f, size - 5.0f));
			const TVector2 extent(numbers.Float(1.0f, i < 3 ? 14.0f : 40.0f), numbers.Float(1.0f, 30.0f));
			TLightingNode* light = i % 3 == 1 ? node : nullptr;
			const float alpha = numbers.Float(0.0f, 1.0f);
			const int zBias = static_cast<int>(i) - 1;
			if (i % 2 == 0)
			{
				decals.push_back(terrain.CreateDecal(flags, centre, extent, material, colour, zBias, alpha, light));
			}
			else
			{
				TVector2 positions[] = {{centre.x - extent.x, centre.y - numbers.Float(0.0f, 3.0f)},
				                        {centre.x + extent.x, centre.y - extent.y},
				                        {centre.x + extent.x, centre.y + extent.y},
				                        {centre.x - extent.x, centre.y + extent.y}};
				TVector2 uvs[] = {{0.1f, 0.2f}, {1.3f, 0.1f}, {0.9f, 1.1f}, {-0.2f, 0.8f}};
				decals.push_back(terrain.CreateDecal(flags, positions, uvs, 4, material, colour, zBias, alpha, light));
			}
		}
	}
	// The constructors remove this type, so that nothing can make such a decal.
	constexpr std::size_t FLAGS = 0x38;
	for (std::size_t i = 12; i < 18; ++i)
		*reinterpret_cast<unsigned int*>(reinterpret_cast<char*>(decals[i]) + FLAGS) |= TTerrainDecal::TYPE_SNAPPED;
	return decals;
}

void AddTriangles(TTerrainDecal& decal, Numbers& numbers, int count, float size)
{
	for (int i = 0; i < count; ++i)
	{
		TVector2 points[3];
		TVector2 uvs[3];
		for (int point = 0; point < 3; ++point)
		{
			points[point] = TVector2(numbers.Float(0.0f, size - 1.0f), numbers.Float(0.0f, size - 1.0f));
			uvs[point] = TVector2(numbers.Float(-1.0f, 1.0f), numbers.Float(-1.0f, 1.0f));
		}
		decal.AddTriangeToPolyList(points[0], points[1], points[2], uvs[0], uvs[1], uvs[2], numbers.UInt(0, 1000),
		                           numbers.UInt(0, 1000), numbers.UInt(0, 1000));
	}
}

void DrawSections(DrawnTerrain& terrain, TRenderInterface& renderer, unsigned int size, Numbers& numbers, int frames)
{
	for (int frame = 0; frame < frames; ++frame)
	{
		Log("frame %d\n", frame);
		renderer.BeginScene();
		TVector3 eye(numbers.Float(0.0f, 16.0f * static_cast<float>(size)), numbers.Float(-40.0f, -5.0f),
		             numbers.Float(0.0f, 16.0f * static_cast<float>(size)));
		TRenderContext* context = renderer.GetCurrentRenderContext();
		context->SetClipFlags(numbers.Int(0, 63));
		for (unsigned int i = 0; i < size * size; ++i)
		{
			const unsigned int x = i % size;
			const unsigned int z = i / size;
			if (frame % 3 == 1 && numbers.Int(0, 2) != 0)
				continue;
			TTerrainSection* section = terrain.GetSection(x, z);
			if (numbers.Int(0, 10) == 0)
				section->SetDirty(true);
			if (numbers.Int(0, 4) == 0)
				terrain.ActivateTerrainSection(x, z, nullptr, numbers.Int(0, 2) == 0 ? nullptr : &eye);
			else
				terrain.ActivateTerrainSection(section, &eye);
			LogSection(section);
		}
		LogCounts(terrain);
		LogState();
		renderer.EndScene();
	}
}

void LogTerrainWith(DrawingRenderer& renderer, unsigned int size, unsigned int seed)
{
	Log("terrain of %u sections: high end %d, detail %d, grass %d\n", size * size, g_bHighEnd, g_bDetail, g_bGrass);
	DrawnMesh::s_iNumCreated = 0;
	DrawnGrassMesh::s_iNumCreated = 0;
	Numbers numbers(seed);
	auto* terrain = new DrawnTerrain(renderer, size, seed);
	LogCounts(*terrain);
	LogShaders(renderer);
	LogVector("sun", terrain->GetSunColour());
	LogVector("ambient", terrain->GetAmbientColour());
	for (int i = 0; i < 4; ++i)
	{
		TMatrix44 matrix;
		terrain->GetUVMatrix(&matrix, i);
		LogBytes("UV matrix", &matrix, sizeof(matrix));
	}
	DrawSections(*terrain, renderer, size, numbers, 3);

	auto* shader = static_cast<TSysShader*>(renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS));
	TMaterial* material = shader->CreateMaterial("decal");
	TMaterial* road = shader->CreateMaterial("road");
	TMaterial* path = shader->CreateMaterial("path");
	auto* node = static_cast<TLightingNode*>(renderer.CreateResource(&TLightingNode::m_sClass, "light", nullptr));
	TMatrix44 lights;
	lights.Identity();
	lights.Translate(TVector3(1.0f, 2.0f, 3.0f));
	node->SetLightDirectionMatrix(lights);
	lights.Translate(TVector3(0.5f, 0.25f, 3.0f));
	node->SetLightColourMatrix(lights);
	node->SetAmbientColour(0.25f, 0.5f, 0.75f);

	const float length = 16.0f * static_cast<float>(size);
	std::vector<TTerrainDecal*> decals = MakeDecals(*terrain, material, node, numbers, length);
	for (TTerrainDecal* decal : decals)
	{
		if (decal->GetType() == TTerrainDecal::TYPE_POLYS)
			AddTriangles(*decal, numbers, numbers.Int(0, 3) * 12, length);
	}
	terrain->AddRoadDecal(1, 1, road); // does nothing
	TTerrainDecalMesh::SetMaterials(road, path);
	for (unsigned int i = 0; i < size * size; i += 3)
	{
		terrain->GetSection(i % size, i / size)
		    ->GetDecalMesh()
		    .SetMasks(numbers.UInt(0, 0x10000), static_cast<unsigned char>(numbers.Int(0, 0x100)));
	}
	DrawSections(*terrain, renderer, size, numbers, 4);

	for (TTerrainDecal* decal : decals)
	{
		decal->SetAlpha(0.5f);
		decal->Invalidate();
		if (decal->GetType() == TTerrainDecal::TYPE_POLYS)
		{
			AddTriangles(*decal, numbers, 5, length);
			if (decal == decals.back())
				decal->ClearPolyList();
		}
	}
	terrain->EnableRenderEnvMap(true);
	DrawSections(*terrain, renderer, size, numbers, 2);
	terrain->EnableRenderEnvMap(false);
	g_bCanLock = false;
	terrain->ResetSections();
	DrawSections(*terrain, renderer, size, numbers, 1);
	g_bCanLock = true;
	for (std::size_t i = 0; i < decals.size(); i += 2)
		terrain->DestroyDecal(decals[i]);
	DrawSections(*terrain, renderer, size, numbers, 2);

	Log("delete\n");
	delete terrain;
	Log("terrain %s\n", TTerrainInterface::GetTerrainInterface() == nullptr ? "gone" : "there");
	renderer.FlushDyingResources();
	LogShaders(renderer);
	for (const char* name : {"SHTERRAIN"})
	{
		auto* left = static_cast<DrawnTerrainShader*>(renderer.FindOrphanedResource(name, nullptr));
		Log("%s: %d\n", name, left == nullptr ? -1 : left->HasTerrain());
	}
}

} // namespace

void LogDrawing()
{
	// The terrain has a reference too; without ours it would delete the renderer.
	const TManagedPtr<TRenderInterface> reference(new DrawingRenderer());
	auto& renderer = static_cast<DrawingRenderer&>(*reference.Get());
	renderer.Create(nullptr);
	Log("system resources %d\n", renderer.CreateSystemResources());
	Log("renderer %d\n", renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS) != nullptr);
	// A terrain without a renderer doesn't need the rest.
	struct Case
	{
		bool isHighEnd;
		bool hasDetail;
		bool hasGrass;
		unsigned int size;
	};
	unsigned int seed = 70;
	for (const Case& test : {Case{true, false, true, 8}, Case{false, false, true, 8}, Case{false, true, true, 6},
	                         Case{true, true, false, 5}, Case{false, false, false, 7}, Case{false, false, true, 32}})
	{
		g_bHighEnd = test.isHighEnd;
		g_bDetail = test.hasDetail;
		g_bGrass = test.hasGrass;
		LogTerrainWith(renderer, test.size, ++seed);
	}
}

} // namespace jpog::test
