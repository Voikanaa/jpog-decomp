// How the terrain is made and destroyed.

#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGrassMesh.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TTerrainMesh.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainDecalMesh.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainQuadTree.h"
#include "toshi/terrain/TTerrainSection.h"

#include <cstdint>
#include <iterator>
#include <new>

namespace Toshi
{

namespace
{

constexpr unsigned int NUM_SECTION_VERTICES = 17 * 17;
constexpr unsigned int NUM_SECTION_INDICES = 48;
constexpr unsigned int TERRAIN_MESH_FLAGS = 0x12;
constexpr unsigned int HEIGHT_CACHE_WIDTH = 19;

// An array with its count before it, as the compiler of the original makes them.
template <typename T> T* NewArray(unsigned int count)
{
	auto* memory =
	    static_cast<uintptr_t*>(tmalloc(static_cast<int>(sizeof(uintptr_t) + count * sizeof(T)), nullptr, -1));
	*memory = count;
	T* items = reinterpret_cast<T*>(memory + 1);
	for (unsigned int i = 0; i < count; i++)
		new (&items[i]) T;
	return items;
}

} // namespace

JPOG_DEFINE_CLASS_WITH_STATICS(TTerrainInterface, TObject)

TTerrainInterface::TTerrainInterface()
    : m_uiStrataBufferCacheSize(s_ui32DefaultStrataBufferCacheSize),
      m_uiShadowBufferCacheSize(s_ui32DefaultShadowBufferCacheSize)
{
	ms_pTerrainInterface = this;
	s_ui32DefaultStrataBufferCacheSize = 1;
	s_ui32DefaultShadowBufferCacheSize = 1;
	s_ui32DefaultGrassMeshCacheSize = 350;
	m_uiStrataBufferCacheSize = 1;
	m_uiShadowBufferCacheSize = 1;
	for (unsigned int z = 0; z < 17; z++)
	{
		for (unsigned int x = 0; x < 17; x++)
			s_avSectionUV[z * 17 + x] = TVector2(static_cast<float>(x) * 0.0625f, static_cast<float>(z) * 0.0625f);
	}
	// The original only sets the first four.
	for (int i = 0; i < 4; i++)
		m_aUVMatrices[i].Identity();
	m_uiHeightCacheWidth = HEIGHT_CACHE_WIDTH;
	m_pHeightCache =
	    static_cast<float*>(tmemalign(64, HEIGHT_CACHE_WIDTH * HEIGHT_CACHE_WIDTH * static_cast<int>(sizeof(float))));
	m_iHeightCacheStamp = 0;
}

TTerrainInterface::~TTerrainInterface()
{
	ms_pTerrainInterface = nullptr;
	TTerrainInterface::Destroy();
	if (m_pMeshCache != nullptr)
	{
		uintptr_t* count = reinterpret_cast<uintptr_t*>(m_pMeshCache) - 1;
		for (uintptr_t i = *count; i != 0; i--)
			TDList<TTerrainMeshEx>::Remove(&m_pMeshCache[i - 1]);
		tfree(count);
	}
	if (m_pGrassMeshCache != nullptr)
		tfree(m_pGrassMeshCache);
	if (m_pWaterShader != nullptr)
		m_pWaterShader->ResetWater(nullptr);
	tfree(m_pHeightCache);
}

// The original also measures how long each part takes, and does nothing with it. The name is unused.
void TTerrainInterface::Create(TClass& heightField, unsigned int sectionsX, unsigned int sectionsZ,
                               TRenderInterface* renderer, const char*)
{
	m_pRenderer = TManagedPtr<TRenderInterface>(renderer);
	m_pHeightField = static_cast<THeightField*>(heightField.CreateObject());
	if (m_pHeightField != nullptr)
		m_pHeightField->Create(sectionsX, sectionsZ);

	m_pSections = NewArray<TTerrainSection>(sectionsX * sectionsZ);
	for (unsigned int z = 0; z < sectionsZ; z++)
	{
		for (unsigned int x = 0; x < sectionsX; x++)
			m_pSections[z * sectionsX + x].SetPos(x, z);
	}
	m_pQuadTree = new (tmalloc(sizeof(jpog::TerrainQuadTree), nullptr, -1)) jpog::TerrainQuadTree(this);
	if (renderer != nullptr)
		CreateResources(*renderer);
}

void TTerrainInterface::CreateResources(TRenderInterface& renderer)
{
	m_oBeginSceneListener.Connect(renderer.GetBeginSceneEmitter(), this, BeginSceneCallback, 0);

	// What a terrain before this one left, or new ones.
	const auto create = [&](const char* type, const char* name)
	{
		TResource* shaders = renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHADERS);
		return renderer.CreateResource(TClass::Find(type, nullptr), name, shaders);
	};
	m_pTerrainShader = static_cast<TTerrainShader*>(renderer.FindOrphanedResource("SHTERRAIN", nullptr));
	if (m_pTerrainShader == nullptr)
	{
		m_pTerrainShader = static_cast<TTerrainShader*>(create("TTerrainShaderHAL", "SHTERRAIN"));
		m_pTerrainShader->Create();
	}
	m_pTerrainShader->SetTerrain(this);

	const bool isHighEnd = m_pTerrainShader->IsHighEndTerrain();
	const unsigned int numBuffers = isHighEnd ? 1 : 400;
	s_ui32DefaultStrataBufferCacheSize = numBuffers;
	s_ui32DefaultShadowBufferCacheSize = numBuffers;
	s_ui32DefaultGrassMeshCacheSize = 350;
	s_ui32DefaultMeshBufferCacheSize = isHighEnd ? 3969 : 900;
	m_uiStrataBufferCacheSize = numBuffers;
	m_uiShadowBufferCacheSize = numBuffers;
	m_pSystemShader = renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS);
	m_pTerrainShader->SetSkySize(20, 20, 80.0f, 145.0f);
	m_pTerrainShader->SetWaterSize(24, 40, 0.5f, 0.5f);
	m_pTerrainShader->SetSunTheta(1.28f);
	m_pTerrainShader->SetSunIntensity(1.0f);
	m_pTerrainShader->SetBetaRayMult(2.0f);
	m_pTerrainShader->SetBetaMieMult(1.7f);
	m_pTerrainShader->SetInscatteringMult(2.25f);
	m_pTerrainShader->SetHG(-0.2f);
	for (TMaterial*& material : m_apMaterials)
	{
		material = m_pTerrainShader->CreateMaterial(nullptr);
		material->Create();
	}

	m_pMeshCache = NewArray<TTerrainMeshEx>(s_ui32DefaultMeshBufferCacheSize);
	m_pGrassMeshCache = static_cast<TTerrainGrassMesh*>(
	    tmalloc(static_cast<int>(s_ui32DefaultGrassMeshCacheSize * sizeof(TTerrainGrassMesh)), nullptr, -1));
	for (unsigned int i = 0; i < s_ui32DefaultGrassMeshCacheSize; i++)
		new (&m_pGrassMeshCache[i]) TTerrainGrassMesh;
	for (unsigned int i = 0; i < s_ui32DefaultMeshBufferCacheSize; i++)
	{
		TTerrainMeshEx& entry = m_pMeshCache[i];
		entry.m_pMesh = m_pTerrainShader->CreateMesh(nullptr);
		entry.m_pMesh->SetMaterial(m_apMaterials[0]);
		entry.m_pMesh->Create(TERRAIN_MESH_FLAGS, NUM_SECTION_VERTICES, NUM_SECTION_INDICES);
		m_oFreeMeshes.InsertTail(&entry);
	}

	m_pGrassShader = static_cast<TGrassShader*>(renderer.FindOrphanedResource("SHGRASS", nullptr));
	if (m_pGrassShader == nullptr)
	{
		m_pGrassShader = static_cast<TGrassShader*>(create("TGrassShaderHAL", "SHGRASS"));
		m_pGrassShader->Create(this);
	}
	else
	{
		m_pGrassShader->ResetGrass(this);
	}
	for (unsigned int i = 0; i < s_ui32DefaultGrassMeshCacheSize; i++)
	{
		TTerrainGrassMesh& entry = m_pGrassMeshCache[i];
		TGrassMesh* mesh = m_pGrassShader->CreateMesh(nullptr);
		mesh->Create(0, TVector3::VEC_ZERO);
		entry.m_pMesh = mesh;
		m_oActiveGrassMeshes.InsertTail(&entry);
	}

	m_pWaterShader = static_cast<TWaterShader*>(renderer.FindOrphanedResource("SHSSWATER", nullptr));
	if (m_pWaterShader == nullptr)
	{
		m_pWaterShader = static_cast<TWaterShader*>(create("TWaterShaderHAL", "SHSSWATER"));
		m_pWaterShader->Create(this);
	}
	m_pWaterShader->ResetWater(this);

	OrderShaders(renderer);
	TTerrainDecalMesh::Create();
}

// The order of the shaders is the one they draw in.
void TTerrainInterface::OrderShaders(TRenderInterface& renderer)
{
	TResource* system = renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS);
	TResource* skin = renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSKIN);
	TResource* line = renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHLINE);
	TResource* sprite = renderer.FindOrphanedResource("SHSPRITE", nullptr);
	const bool isHighEnd = m_pTerrainShader->IsHighEndTerrain();
	TResource* const order[] = {m_pTerrainShader,
	                            isHighEnd ? skin : m_pWaterShader,
	                            isHighEnd ? m_pWaterShader : skin,
	                            m_pGrassShader,
	                            system,
	                            line,
	                            sprite};
	for (TResource* shader : order)
	{
		if (shader != nullptr)
			renderer.SetAsLastChild(shader);
	}
}

} // namespace Toshi
