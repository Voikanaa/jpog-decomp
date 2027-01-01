// Drawing a section of the terrain.

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/TGrassMesh.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TTerrainMesh.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainSection.h"
#include "toshi/terrain/Truncation.h"

using namespace Toshi;

namespace
{

constexpr unsigned int SIZE = 17; // the elements of a section, with the first ones of the next
constexpr unsigned int SECTION_SIZE = 16;
constexpr float HEIGHT_SCALE = 0.125f;
constexpr float UV_SCALE = 1.0f / 1024.0f;
constexpr float DETAIL_UV_SCALE = 1.0f / 16.0f;
constexpr float HILLY_EXTENT = 2.2f;      // grass on flatter sections uses the most detailed ground
constexpr unsigned int NO_GRASS = 15;     // ComputeGrassMask's result for a section without any
constexpr unsigned int CLIP_FLAGS = 0x3F; // of a section's flags
constexpr unsigned int LOD_STATE = 0xFFC; // a section's LOD state without its own level and the counter

// The vertices of low-end terrain, without and with the detail pass.
struct LowEndVertex
{
	float x;
	float y;
	float z;
	float u;
	float v;
};

struct DetailVertex : LowEndVertex
{
	float fDetailU;
	float fDetailV;
};

signed char s_aiOffsets[SIZE * SIZE]; // of the section whose mesh is filled

// Which of the 8 textures the section has: the first and last one. Not exported.
void GetStrataBounds(const TStrataFieldBuffer& buffer, signed char& low, signed char& high)
{
	int lowest = 0xFF;
	int highest = 0;
	const unsigned int step = 1u << (buffer.m_ui8LOD & 0x1F);
	for (unsigned int z = 0; z < SIZE; z += step)
	{
		for (unsigned int x = 0; x < SIZE; x += step)
		{
			const int value = buffer.m_aui8Strata[z * SIZE + x];
			highest = value > highest ? value : highest;
			lowest = value < lowest ? value : lowest;
		}
	}
	low = static_cast<signed char>(TMath::FloorToInt(static_cast<float>(lowest) * (7.0f / 255.0f)));
	high = static_cast<signed char>(TMath::CeilToInt(static_cast<float>(highest) * (7.0f / 255.0f)));
	if (high > 7)
		high = 7;
	if (low == high)
	{
		if (low == 0)
			high = 1;
		else if (low == 7)
			low = 6;
	}
}

void FillHighEnd(unsigned int* vertices, const unsigned short* remap, const TStrataFieldBuffer& strata,
                 const TShadowFieldBuffer& shadow)
{
	for (unsigned int i = 0; i < SIZE * SIZE; i++)
	{
		vertices[remap[i]] = static_cast<unsigned int>(shadow.m_aui8Sunlight[i]) << 24 |
		                     static_cast<unsigned int>(shadow.m_aui8Strengths[i]) << 16 |
		                     static_cast<unsigned int>(s_aiOffsets[i] + 0x80) << 8 | strata.m_aui8Strata[i];
	}
}

// The start of the 16 x 16 cells that the coordinate is in.
float GetDetailStart(float coordinate)
{
	return static_cast<float>(static_cast<int>(jpog::TruncateThroughDouble(coordinate) & 0xFFFFFFF0u));
}

template <typename Vertex> void FillLowEnd(Vertex* vertices, const unsigned short* remap, const TVector3& corner)
{
	const float detailX = corner.x - GetDetailStart(corner.x);
	const float detailZ = corner.z - GetDetailStart(corner.z);
	unsigned int i = 0;
	for (unsigned int row = 0; row < SIZE; row++)
	{
		const float z = static_cast<float>(row);
		for (unsigned int column = 0; column < SIZE; column++, i++)
		{
			const float x = static_cast<float>(column);
			Vertex& vertex = vertices[remap[i]];
			vertex.x = corner.x + x;
			vertex.y = -static_cast<float>(s_aiOffsets[i]) * HEIGHT_SCALE - corner.y;
			vertex.z = corner.z + z;
			vertex.u = (x + corner.x) * UV_SCALE;
			vertex.v = (corner.z + z) * UV_SCALE;
			if constexpr (sizeof(Vertex) == sizeof(DetailVertex))
			{
				vertex.fDetailU = (x + detailX) * DETAIL_UV_SCALE;
				vertex.fDetailV = (z + detailZ) * DETAIL_UV_SCALE;
			}
		}
	}
}

} // namespace

namespace jpog
{

// The parts of ActivateTerrainSection. The original has them inline.
struct TerrainActivation
{
	// Takes a mesh for the section and fills it. False if there are no more.
	static bool ActivateMesh(TTerrainInterface& terrain, unsigned int x, unsigned int z, TTerrainSection* section);
	static void UpdateSectionTexture(TTerrainInterface& terrain, unsigned int x, unsigned int z,
	                                 TTerrainSection* section);
	static void ActivateGrass(TTerrainInterface& terrain, unsigned int x, unsigned int z, TTerrainSection* section,
	                          const TVector3& eye);
	static void UseGrassMesh(TTerrainInterface& terrain, TTerrainGrassMesh* grass);
};

bool TerrainActivation::ActivateMesh(TTerrainInterface& terrain, unsigned int x, unsigned int z,
                                     TTerrainSection* section)
{
	const TStrataFieldBuffer* strata = terrain.CacheStrataBuffer(x, z, section);
	const TShadowFieldBuffer* shadow = terrain.CacheShadowBuffer(x, z, section);
	if (strata == nullptr)
		return true;
	signed char low;
	signed char high;
	section->GetBounds(low, high);
	if (low < 0 && high < 0)
	{
		GetStrataBounds(*strata, low, high);
		section->SetBounds(low, high);
	}
	if (shadow == nullptr)
		return true;
	TTerrainMeshEx* entry = terrain.GetFreeMesh();
	if (entry == nullptr)
	{
		terrain.DeactivateTerrainSectionMesh(section);
		terrain.IncreaseVertexCacheTStamp();
		terrain.m_bOutOfMeshes = true;
		return false;
	}

	TTerrainMesh::LockBuffer buffer = {};
	TVector3 corner(static_cast<float>(x * SECTION_SIZE), 0.0f, static_cast<float>(z * SECTION_SIZE));
	entry->m_pSection = section;
	entry->m_pNextInSection = section->m_pMeshList;
	section->m_pMeshList = entry;
	terrain.m_pHeightField->GetSectionDataRaw(x, z, corner.y, s_aiOffsets);
	entry->m_pMesh->SetPosition(corner);
	entry->m_pMesh->SetUnknownFlag4000(!(section->m_fMinHeight > 0.0f));
	if (!entry->m_pMesh->Lock(&buffer))
		return true;
	void* vertices = buffer.oVertices.apStreams[0];
	const unsigned short* remap = terrain.GetVRemapTable();
	if (terrain.m_pTerrainShader->IsHighEndTerrain())
		FillHighEnd(static_cast<unsigned int*>(vertices), remap, *strata, *shadow);
	else if (!terrain.m_pTerrainShader->IsTerrainDetailPass())
		FillLowEnd(static_cast<LowEndVertex*>(vertices), remap, corner);
	else
		FillLowEnd(static_cast<DetailVertex*>(vertices), remap, corner);
	entry->m_pMesh->Unlock(SIZE * SIZE, 0);
	return true;
}

// Draws the ground of a section that changed onto its texture.
void TerrainActivation::UpdateSectionTexture(TTerrainInterface& terrain, unsigned int x, unsigned int z,
                                             TTerrainSection* section)
{
	const unsigned int mask = terrain.ComputeGrassMask(section);
	if (mask < NO_GRASS)
		section->m_uiFlags |= TTerrainSection::FLAG_GRASS;
	else
		section->m_uiFlags &= ~static_cast<unsigned int>(TTerrainSection::FLAG_GRASS);
	// Quirk `terrain-texture-mesh`: expects that the section has got a mesh. Differs: checks it.
	if (section->m_pMeshList == nullptr || section->m_pMeshList->m_pMesh == nullptr)
		return;
	TStrataFieldBuffer* strata = terrain.CacheStrataBuffer(x, z, section);
	TShadowFieldBuffer* shadow = terrain.CacheShadowBuffer(x, z, section);
	if (strata == nullptr || shadow == nullptr)
		return;
	section->SetDirty(false);
	terrain.m_pTerrainShader->RenderToTexture(section->m_pMeshList->m_pMesh, mask, strata->m_aui8Strata,
	                                          shadow->m_aui8Strengths, shadow->m_aui8Sunlight);
}

// Gives the section the grass mesh that wasn't drawn for the longest time, if it is close enough.
void TerrainActivation::ActivateGrass(TTerrainInterface& terrain, unsigned int x, unsigned int z,
                                      TTerrainSection* section, const TVector3& eye)
{
	const unsigned int centreX = x * SECTION_SIZE + SECTION_SIZE / 2;
	const unsigned int centreZ = z * SECTION_SIZE + SECTION_SIZE / 2;
	const TVector3 centre(static_cast<float>(centreX), -terrain.m_pHeightField->GetHeight(centreX, centreZ),
	                      static_cast<float>(centreZ));
	const float distance = TVector3::DistanceSq(centre, eye);
	const float range = terrain.m_pGrassShader->GetAlphaFar();
	if (distance >= range * range || !terrain.m_pGrassShader->IsGrass())
		return;
	TTerrainGrassMesh* grass = terrain.m_oActiveGrassMeshes.Tail();
	if (grass == nullptr || grass->m_uiTimeStamp == terrain.m_uiActivationStamp)
		return;
	if (grass->m_pSection != nullptr)
		grass->m_pSection->m_pGrassMesh = nullptr;
	grass->m_pSection = section;
	section->m_pGrassMesh = grass;
	UseGrassMesh(terrain, grass);
	TGrassMesh* mesh = grass->m_pMesh;
	mesh->SetPosition(TVector3(static_cast<float>(x) * 16.0f, 0.0f, static_cast<float>(z) * 16.0f));

	// The mesh takes its heights from the section's level of detail.
	const unsigned int lod = section->m_uiLODState & 3;
	const unsigned int grassLOD = section->m_fExtentY > HILLY_EXTENT ? 3 : 0;
	section->m_uiLODState = (section->m_uiLODState & LOD_STATE) | grassLOD | TTerrainSection::sm_ui32Counter;
	mesh->Invalidate();
	mesh->Validate();
	section->m_uiLODState = (section->m_uiLODState & LOD_STATE) | lod | TTerrainSection::sm_ui32Counter;
}

void TerrainActivation::UseGrassMesh(TTerrainInterface& terrain, TTerrainGrassMesh* grass)
{
	TDList<TTerrainGrassMesh>::Remove(grass);
	grass->m_uiTimeStamp = terrain.m_uiActivationStamp;
	terrain.m_oActiveGrassMeshes.InsertHead(grass);
}

} // namespace jpog

namespace Toshi
{

using jpog::TerrainActivation;

TTerrainSection* TTerrainInterface::ActivateTerrainSection(unsigned int x, unsigned int z, TTerrainSection* section,
                                                           TVector3* eye)
{
	if (section == nullptr)
		section = GetSection(x, z);
	if (section == nullptr)
		return nullptr;
	const unsigned short lods = eye != nullptr ? section->ComputePackedLOD(*this, *eye) : 0;
	// The water doesn't reflect flat sections that are completely on one side of height 0.
	if (m_bRenderEnvMap && !(section->m_fExtentY > HILLY_EXTENT) &&
	    (section->m_fCentreY - section->m_fExtentY >= 0.0f || !(section->m_fExtentY + section->m_fCentreY > 0.0f)))
		return section;
	ComputeAuxBuffer(x, z);
	if (section->m_pMeshList == nullptr && (m_bOutOfMeshes || !TerrainActivation::ActivateMesh(*this, x, z, section)))
		return section;

	TDList<TTerrainSection>::Remove(section);
	section->m_uiTimeStamp = m_uiActivationStamp;
	m_aActiveSections[2].InsertHead(section);
	if (section->m_pMeshList != nullptr && section->m_pMeshList->m_pMesh != nullptr)
		section->m_pMeshList->m_pMesh->SetLODs(lods);
	if (!m_bRenderEnvMap)
		section->m_oDecalMesh.Render(section);
	if ((section->m_uiFlags & TTerrainSection::FLAG_DIRTY) != 0 &&
	    (m_pGrassShader->IsGrass() || !m_pTerrainShader->IsHighEndTerrain()))
		TerrainActivation::UpdateSectionTexture(*this, x, z, section);
	if (section->m_pGrassMesh == nullptr && eye != nullptr)
		TerrainActivation::ActivateGrass(*this, x, z, section, *eye);
	if (m_pTerrainShader->IsHighEndTerrain())
	{
		DeactivateTerrainSectionShadow(section);
		DeactivateTerrainSectionStrata(section);
	}

	TRenderContext* context = m_pRenderer->GetCurrentRenderContext();
	const int oldClipFlags = context->GetClipFlags();
	context->SetClipFlags(static_cast<int>(section->m_uiFlags & CLIP_FLAGS));
	for (TTerrainMeshEx* entry = section->m_pMeshList; entry != nullptr; entry = entry->m_pNextInSection)
	{
		entry->m_pMesh->Render();
		m_iActiveMeshCount++;
	}
	if (!m_bRenderEnvMap)
		section->RenderDecals();
	if ((section->m_uiFlags & TTerrainSection::FLAG_GRASS) != 0 && m_pGrassShader->IsGrass() &&
	    (!m_bRenderEnvMap || !(section->m_fMinHeight > 0.0f)) && section->m_pGrassMesh != nullptr)
	{
		TTerrainGrassMesh* grass = section->m_pGrassMesh;
		grass->m_pMesh->SetSectionFlags(static_cast<int>(section->m_uiFlags));
		grass->m_pMesh->Render();
		TerrainActivation::UseGrassMesh(*this, grass);
	}
	context->SetClipFlags(oldClipFlags);
	return section;
}

} // namespace Toshi
