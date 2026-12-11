#include "toshi/terrain/TTerrainInterface.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TResource.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainDecal.h"
#include "toshi/terrain/TTerrainDecalMesh.h"
#include "toshi/terrain/TTerrainQuadTree.h"
#include "toshi/terrain/TTerrainSection.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <new>

namespace Toshi
{

namespace
{

// For each element of a section's 17x17 grid (row by row), its position in the order the
// terrain's vertices are sent (the original's table).
unsigned short s_aui16VRemap[17 * 17] = {
    3,   166, 49,  162, 13,  155, 43,  139, 1,   132, 37,  119, 10,  107, 31,  81,  0,   165, 163, 160, 156, 150, 143,
    142, 133, 129, 123, 122, 111, 110, 102, 101, 82,  83,  48,  164, 47,  157, 44,  140, 41,  134, 38,  117, 35,  108,
    32,  96,  26,  84,  25,  161, 158, 149, 145, 144, 135, 130, 125, 124, 113, 112, 104, 103, 87,  86,  85,  275, 14,
    159, 45,  141, 12,  136, 39,  118, 11,  109, 33,  97,  9,   88,  27,  276, 22,  154, 147, 146, 137, 131, 127, 126,
    115, 114, 106, 105, 91,  90,  89,  95,  267, 266, 46,  148, 42,  138, 40,  128, 36,  116, 34,  99,  29,  92,  28,
    273, 77,  268, 76,  152, 151, 204, 200, 199, 191, 190, 120, 121, 100, 94,  93,  98,  270, 269, 258, 257, 2,   153,
    58,  197, 16,  188, 54,  180, 4,   167, 30,  274, 21,  264, 74,  259, 7,   205, 202, 201, 193, 192, 185, 184, 170,
    169, 168, 218, 272, 271, 261, 260, 246, 245, 59,  198, 57,  189, 55,  181, 51,  171, 50,  219, 63,  265, 75,  254,
    72,  247, 71,  203, 195, 194, 187, 186, 174, 173, 172, 178, 220, 225, 263, 262, 250, 249, 248, 277, 17,  196, 56,
    182, 15,  175, 52,  221, 19,  228, 65,  255, 20,  251, 73,  256, 23,  217, 215, 214, 183, 177, 176, 179, 222, 226,
    229, 233, 253, 252, 243, 279, 278, 284, 62,  211, 60,  206, 53,  223, 64,  230, 66,  235, 68,  242, 70,  244, 78,
    282, 79,  216, 209, 208, 207, 212, 224, 227, 231, 234, 236, 238, 240, 281, 280, 286, 285, 288, 5,   210, 61,  213,
    18,  232, 67,  237, 6,   239, 69,  241, 24,  283, 80,  287, 8};

// Counted by CacheStrataBuffer and CacheShadowBuffer, reset at the start of each scene.
int s_iNumThrashedStrata = 0;
int s_iNumThrashedShadow = 0;

// fistp with truncation into 64 bits, keeping the low half: NaN and values out of range give the
// integer indefinite, whose low half is 0.
unsigned int TruncateLow32(float value)
{
	const double truncated = std::trunc(static_cast<double>(value));
	if (!(truncated >= -9223372036854775808.0 && truncated < 9223372036854775808.0))
		return 0;
	return static_cast<unsigned int>(static_cast<int64_t>(truncated));
}

// The original's inlined truncation through the bits of the double: 0 below 1 in magnitude, and
// for magnitudes of 2^31 and more the mantissa shifted modulo 32 (NaN and infinity included).
int TruncateThroughDouble(float value)
{
	const uint64_t bits = std::bit_cast<uint64_t>(static_cast<double>(value));
	const uint32_t high = static_cast<uint32_t>(bits >> 32);
	const uint32_t low = static_cast<uint32_t>(bits);
	const uint32_t exponent = (high >> 20) & 0x7FF;
	if (exponent < 0x3FF)
		return 0;
	uint32_t result = ((high << 11) | (low >> 21) | 0x80000000u) >> ((0x41Eu - exponent) & 0x1F);
	if (static_cast<int32_t>(high) < 0)
		result = 0u - result;
	return static_cast<int>(result);
}

// The height at a point of a level of detail cell: (fx, fz) is the point in the cell (0-1) and
// height(dx, dz) gives the cell's corners. Even cells are split from (0, 0) to (1, 1), odd ones from
// (1, 0) to (0, 1). Comparisons with NaN take the second triangle, like the original's.
template <typename Height> float InterpolateLODCell(float fx, float fz, bool odd, Height height)
{
	if (!odd)
	{
		const float h00 = height(0, 0);
		const float h11 = height(1, 1);
		if (fx > fz)
		{
			const float h10 = height(1, 0);
			return h00 - ((h10 - h11) * fz + (h00 - h10) * fx);
		}
		const float h01 = height(0, 1);
		return h00 - ((h00 - h01) * fz + (h01 - h11) * fx);
	}
	const float h10 = height(1, 0);
	const float h01 = height(0, 1);
	const float gx = 1.0f - fx;
	if (gx > fz)
	{
		const float h00 = height(0, 0);
		return h10 - ((h00 - h01) * fz + -gx * (h00 - h10));
	}
	const float h11 = height(1, 1);
	return h10 - ((h10 - h11) * fz + -gx * (h01 - h11));
}

// The parts of a TTerrainMeshEx and a TTerrainGrassMesh the interface touches: the entries of its
// mesh and grass mesh caches.
struct MeshLinks : TGenericDList::TNode
{
	unsigned char m_aUnknown8[4];
	TResource* m_pMesh;
	TTerrainMeshEx* m_pNextInSection;
};

struct GrassMeshLinks : TGenericDList::TNode
{
	TGrassMesh* m_pMesh;
	TTerrainSection* m_pSection;
	unsigned int m_uiTimeStamp; // cleared with the sections' when the activation stamp wraps
};

MeshLinks* MeshCache(unsigned char* cache)
{
	return reinterpret_cast<MeshLinks*>(cache);
}

GrassMeshLinks* GrassMeshCache(unsigned char* cache)
{
	return reinterpret_cast<GrassMeshLinks*>(cache);
}

template <typename T> T* UnlinkHead(TDList<T>& list)
{
	T* head = list.Head();
	if (head != nullptr)
		TDList<T>::Remove(head);
	return head;
}

// Unlinks and frees every item of the list.
template <typename T> void FreeAll(TDList<T>& list)
{
	while (T* item = UnlinkHead(list))
		tfree(item);
}

// The smaller (larger) of two values the way the original picks them: NaN picks `b`.
float MinOf(float a, float b)
{
	return b >= a ? a : b;
}

float MaxOf(float a, float b)
{
	return a >= b ? a : b;
}

MeshLinks* LinksOf(TTerrainMeshEx* mesh)
{
	return reinterpret_cast<MeshLinks*>(mesh);
}

TTerrainMeshEx* MeshOf(TGenericDList::TNode* node)
{
	return reinterpret_cast<TTerrainMeshEx*>(node);
}

} // namespace

TTerrainInterface::TERRAINLOD TTerrainInterface::sm_eLOD = TERRAINLOD_HIGH;
float TTerrainInterface::sm_fLowLODDist = 120.0f;
float TTerrainInterface::sm_fLev2LODDist = 70.0f;
float TTerrainInterface::sm_fLev1LODDist = 40.0f;
float TTerrainInterface::sm_fLowMountLODDist = 100000000.0f;
float TTerrainInterface::sm_fLev2MountLODDist = 150.0f;
float TTerrainInterface::sm_fLev1MountLODDist = 100.0f;
float TTerrainInterface::sm_fMountainBounds = 4.0f;
float TTerrainInterface::sm_fWaterHeight = 2.1f;
float TTerrainInterface::sm_fLowLODHeightChange = 2.0f;

// Set by the constructor.
unsigned int TTerrainInterface::s_ui32DefaultMeshBufferCacheSize = 0;
unsigned int TTerrainInterface::s_ui32DefaultStrataBufferCacheSize = 0;
unsigned int TTerrainInterface::s_ui32DefaultShadowBufferCacheSize = 0;
unsigned int TTerrainInterface::s_ui32DefaultGrassMeshCacheSize = 0;

TTerrainInterface* TTerrainInterface::ms_pTerrainInterface = nullptr;
unsigned int TTerrainInterface::s_ui32TStamp = 1;
TTerrainVertexCache TTerrainInterface::s_oTTerrainVertexCache[2023];
TVector2 TTerrainInterface::s_avSectionUV[17 * 17];

void TSTDCALL TTerrainInterface::InitialiseStatic()
{
}

void TSTDCALL TTerrainInterface::DeinitialiseStatic()
{
}

TTerrainInterface* TSTDCALL TTerrainInterface::GetTerrainInterface()
{
	return ms_pTerrainInterface;
}

TTerrainInterface::TERRAINLOD TSTDCALL TTerrainInterface::GetLODDetail()
{
	return sm_eLOD;
}

void TSTDCALL TTerrainInterface::SetLODDetail(TERRAINLOD lod)
{
	TTerrainInterface* terrain = ms_pTerrainInterface;
	sm_eLOD = lod;
	if (lod == TERRAINLOD_LOW)
	{
		sm_fLowLODDist = 80.0f;
		sm_fLev2LODDist = 40.0f;
		sm_fLev1LODDist = 0.0f;
		sm_fLowLODHeightChange = 2.0f;
		sm_fLowMountLODDist = 120.0f;
		sm_fLev2MountLODDist = 0.0f;
		sm_fLev1MountLODDist = 0.0f;
		sm_fMountainBounds = 4.0f;
		sm_fWaterHeight = 2.1f;
	}
	else if (lod == TERRAINLOD_MEDIUM)
	{
		sm_fLowLODDist = 110.0f;
		sm_fLev2LODDist = 60.0f;
		sm_fLev1LODDist = 30.0f;
		sm_fLowLODHeightChange = 2.0f;
		sm_fLowMountLODDist = 1000000.0f;
		sm_fLev2MountLODDist = 140.0f;
		sm_fLev1MountLODDist = 100.0f;
		sm_fMountainBounds = 4.0f;
		sm_fWaterHeight = 2.1f;
	}
	else if (lod == TERRAINLOD_HIGH)
	{
		sm_fLowLODDist = 220.0f;
		sm_fLev2LODDist = 120.0f;
		sm_fLev1LODDist = 80.0f;
		sm_fLowLODHeightChange = 2.0f;
		sm_fLowMountLODDist = 1000000.0f;
		sm_fLev2MountLODDist = 170.0f;
		sm_fLev1MountLODDist = 130.0f;
		sm_fMountainBounds = 4.0f;
		sm_fWaterHeight = 2.1f;
	}

	// The sections are drawn again at the new distances.
	if (ms_pTerrainInterface == nullptr || ms_pTerrainInterface->m_pHeightField == nullptr)
		return;
	for (unsigned int x = 0; x < terrain->m_pHeightField->GetFieldSectionsX(); x++)
	{
		for (unsigned int z = 0; z < terrain->m_pHeightField->GetFieldSectionsZ(); z++)
		{
			TTerrainSection* section = &terrain->m_pSections[x + terrain->m_pHeightField->GetFieldSectionsX() * z];
			terrain->DeactivateTerrainSectionMesh(section);
			terrain->DeactivateTerrainSectionStrata(section);
			terrain->DeactivateTerrainSectionShadow(section);
		}
	}
}

THeightField* TTerrainInterface::GetHeightField() const
{
	return m_pHeightField;
}

TTerrainSection* TTerrainInterface::GetSection(unsigned int x, unsigned int z) const
{
	return &m_pSections[z * m_pHeightField->GetFieldSectionsX() + x];
}

unsigned int TTerrainInterface::GetSizeX() const
{
	return m_pHeightField->GetFieldSizeX();
}

unsigned int TTerrainInterface::GetSizeZ() const
{
	return m_pHeightField->GetFieldSizeZ();
}

float* TTerrainInterface::GetHeightCache()
{
	return m_pHeightCache;
}

unsigned int TTerrainInterface::GetHeightCacheWidth()
{
	return m_uiHeightCacheWidth;
}

int TTerrainInterface::GetActiveMeshCount()
{
	return m_iActiveMeshCount;
}

TRenderInterface* TTerrainInterface::GetRenderer()
{
	return m_pRenderer;
}

TTerrainShader* TTerrainInterface::GetTerrainShader()
{
	return m_pTerrainShader;
}

TGrassShader* TTerrainInterface::GetGrassShader()
{
	return m_pGrassShader;
}

const TVector3& TTerrainInterface::GetSunColour() const
{
	return m_oSunColour;
}

const TVector3& TTerrainInterface::GetAmbientColour() const
{
	return m_oAmbientColour;
}

unsigned int TTerrainInterface::GetVertexCacheTStamp() const
{
	return s_ui32TStamp;
}

void TTerrainInterface::SetMaterial(int index, TMaterial* material)
{
	m_apMaterials[index] = material;
}

void TTerrainInterface::EnableRenderEnvMap(bool enable)
{
	m_bRenderEnvMap = enable;
}

float TTerrainInterface::GetShadow(unsigned int, unsigned int) const
{
	return 1.0f;
}

float TTerrainInterface::GetShadow(float x, float z) const
{
	return GetShadow(TruncateLow32(x), TruncateLow32(z));
}

void TTerrainInterface::ComputeStrataBuffer(TStrataFieldBuffer& buffer, unsigned int x0, unsigned int z0, unsigned int,
                                            unsigned int)
{
	int i = 0;
	for (unsigned int z = z0 * 16; z < z0 * 16 + TStrataFieldBuffer::SIZE; z++)
	{
		for (unsigned int x = x0 * 16; x < x0 * 16 + TStrataFieldBuffer::SIZE; x++)
			buffer.m_aui8Strata[i++] = 0;
	}
}

void TTerrainInterface::ComputeShadowBuffer(TShadowFieldBuffer& buffer, unsigned int x0, unsigned int z0, unsigned int,
                                            unsigned int)
{
	// Fully lit; 16x16 of each plane, packed.
	int i = 0;
	for (unsigned int z = z0 * 16; z < z0 * 16 + 16; z++)
	{
		for (unsigned int x = x0 * 16; x < x0 * 16 + 16; x++)
		{
			buffer.m_aui8Shadow[i] = 0xff;
			buffer.m_aui8Shadow2[i] = 0xff;
			i++;
		}
	}
}

void TTerrainInterface::ComputeAuxBuffer(unsigned int, unsigned int)
{
}

unsigned int TTerrainInterface::ComputeGrassMask(TTerrainSection*)
{
	return 0;
}

float TTerrainInterface::GetHeight(int x, int z) const
{
	return m_pHeightField->GetHeight(static_cast<unsigned int>(x), static_cast<unsigned int>(z));
}

float TTerrainInterface::GetHeight(unsigned int x, unsigned int z) const
{
	return m_pHeightField->GetHeight(x, z);
}

float TTerrainInterface::GetHeight(float x, float z) const
{
	return m_pHeightField->GetHeight(x, z);
}

void TTerrainInterface::GetHeight(TVector3& position) const
{
	position.y = -m_pHeightField->GetHeight(position.x, position.z);
}

float TTerrainInterface::GetLODHeight(float x, float z) const
{
	// The element under the point and the section's level of detail. The original converts the
	// cell's corner through double as unsigned; for points on the field that is exact in float.
	const unsigned int elementX = TruncateLow32(x);
	const unsigned int elementZ = TruncateLow32(z);
	const THeightField* field = m_pHeightField;
	const unsigned int lod =
	    m_pSections[(elementZ >> 4) * field->GetFieldSectionsX() + (elementX >> 4)].m_uiLODState & 3;
	const unsigned int mask = 7u >> (3 - lod);
	const unsigned int x0 = elementX - (elementX & mask);
	const unsigned int z0 = elementZ - (elementZ & mask);
	const unsigned int step = 1u << lod;
	const float scale = 1.0f / static_cast<float>(static_cast<int>(step));
	const float fx = (x - static_cast<float>(x0)) * scale;
	const float fz = (z - static_cast<float>(z0)) * scale;
	return InterpolateLODCell(fx, fz, ((x0 ^ z0) >> lod) & 1, [&](unsigned int dx, unsigned int dz)
	                          { return field->GetHeight(x0 + dx * step, z0 + dz * step); });
}

void TTerrainInterface::GetLODHeight(TVector3& position) const
{
	position.y = -GetLODHeight(position.x, position.z);
}

float TTerrainInterface::GetLODHeightFromCache(float x, float z)
{
	const int elementX = TruncateThroughDouble(x);
	const int elementZ = TruncateThroughDouble(z);
	const int lod =
	    m_pSections[(elementZ >> 4) * static_cast<int>(m_pHeightField->GetFieldSectionsX()) + (elementX >> 4)]
	        .m_uiLODState &
	    3;
	// The cache starts one element before the cached section, in both directions.
	const float* cache = GetHeightCache() + m_uiHeightCacheWidth + 1;
	const int width = static_cast<int>(m_uiHeightCacheWidth);
	const int mask = 7 >> (3 - lod);
	const int x0 = elementX - (elementX & mask);
	const int z0 = elementZ - (elementZ & mask);
	const int step = 1 << lod;
	const float scale = 1.0f / static_cast<float>(step);
	const int localX = x0 - static_cast<int>(m_uiCachedSectionX * 16);
	const int localZ = z0 - static_cast<int>(m_uiCachedSectionZ * 16);
	const float fx = (x - static_cast<float>(x0)) * scale;
	const float fz = (z - static_cast<float>(z0)) * scale;
	return InterpolateLODCell(fx, fz, ((x0 ^ z0) >> lod) & 1,
	                          [&](int dx, int dz) { return cache[(localZ + dz * step) * width + localX + dx * step]; });
}

void TTerrainInterface::CacheSectionHeights(unsigned int sectionX, unsigned int sectionZ)
{
	if (sectionX == m_uiCachedSectionX && sectionZ == m_uiCachedSectionZ)
		return;
	m_iHeightCacheStamp--;
	// 19x19 elements from one before the section; the field clamps the ones beyond its edges.
	int i = 0;
	unsigned int z = sectionZ * 16 - 1;
	for (unsigned int row = 0; row < 19; row++, z++)
	{
		unsigned int x = sectionX * 16 - 1;
		for (unsigned int column = 0; column < 19; column++, x++)
			m_pHeightCache[i++] = m_pHeightField->GetHeight(x, z);
	}
	m_uiCachedSectionX = sectionX;
	m_uiCachedSectionZ = sectionZ;
}

bool TTerrainInterface::SafeGetHeight(TVector3& position) const
{
	// A NaN x gets past the first test (and fails the third); a NaN z fails the second.
	const float x = position.x;
	const float z = position.z;
	if (0.0f > x)
		return false;
	if (!(z >= 0.0f))
		return false;
	const THeightField* field = m_pHeightField;
	if (!(static_cast<float>(field->GetFieldSizeX()) - TMath::FLOATEPSILON > x))
		return false;
	if (z >= static_cast<float>(field->GetFieldSizeZ()) - TMath::FLOATEPSILON)
		return false;
	position.y = -field->GetHeight(x, z);
	return true;
}

void TTerrainInterface::SafeGetHeightPositionSet(TVector3& position) const
{
	// A NaN coordinate is moved to the far edge in x and to 0 in z.
	float x = position.x;
	if (0.0f > x)
	{
		x = 0.0f;
		position.x = 0.0f;
	}
	else
	{
		const float limit = static_cast<float>(m_pHeightField->GetFieldSizeX()) - TMath::FLOATEPSILON;
		if (!(limit >= x))
		{
			x = limit;
			position.x = limit;
		}
	}
	float z = position.z;
	if (!(z >= 0.0f))
	{
		z = 0.0f;
		position.z = 0.0f;
	}
	else
	{
		const float limit = static_cast<float>(m_pHeightField->GetFieldSizeZ()) - TMath::FLOATEPSILON;
		if (!(limit >= z))
		{
			z = limit;
			position.z = limit;
		}
	}
	position.y = -m_pHeightField->GetHeight(x, z);
}

unsigned int TTerrainInterface::StataFromTexture(float value) const
{
	return TruncateLow32(value);
}

unsigned int TTerrainInterface::GetSectionFlags(unsigned int x, unsigned int z) const
{
	return m_pSections[m_pHeightField->GetFieldSectionsX() * z + x].m_uiFlags;
}

void TTerrainInterface::SetSectionFlags(unsigned int x, unsigned int z, unsigned int flags)
{
	m_pSections[m_pHeightField->GetFieldSectionsX() * z + x].m_uiFlags = flags;
}

void TTerrainInterface::AddSectionFlags(unsigned int x, unsigned int z, unsigned int flags)
{
	m_pSections[m_pHeightField->GetFieldSectionsX() * z + x].m_uiFlags |= flags;
}

void TTerrainInterface::SetUVMatrix(TMatrix44* matrix, int index)
{
	m_aUVMatrices[index] = *matrix;
}

void TTerrainInterface::GetUVMatrix(TMatrix44* matrix, int index)
{
	*matrix = m_aUVMatrices[index];
}

void TTerrainInterface::CompileUVMatrices()
{
}

THeightFieldBuffer* TTerrainInterface::LockBuffer(unsigned int sectionX, unsigned int sectionZ)
{
	return m_pHeightField->LockBuffer(sectionX, sectionZ);
}

TTerrainDecal* TTerrainInterface::CreateDecal(int flags, TVector2* positions, TVector2* uvs, unsigned int count,
                                              TMaterial* material, int zBias, float alpha, TLightingNode* lightingNode)
{
	return CreateDecal(flags, positions, uvs, count, material, m_oSunColour, zBias, alpha, lightingNode);
}

TTerrainDecal* TTerrainInterface::CreateDecal(int flags, TVector2* positions, TVector2* uvs, unsigned int count,
                                              TMaterial* material, const TVector3& colour, int zBias, float alpha,
                                              TLightingNode* lightingNode)
{
	void* memory = tmalloc(sizeof(TTerrainDecal), nullptr, -1);
	if (memory == nullptr)
		return nullptr;
	return new (memory) TTerrainDecal(this, static_cast<unsigned int>(flags), positions, uvs,
	                                  static_cast<signed char>(count), material, colour, zBias, alpha, lightingNode);
}

TTerrainDecal* TTerrainInterface::CreateDecal(int flags, const TVector2& centre, const TVector2& size,
                                              TMaterial* material, const TVector3& colour, int zBias, float alpha,
                                              TLightingNode* lightingNode)
{
	void* memory = tmalloc(sizeof(TTerrainDecal), nullptr, -1);
	if (memory == nullptr)
		return nullptr;
	return new (memory) TTerrainDecal(this, static_cast<unsigned int>(flags), centre, size, material, colour, zBias,
	                                  alpha, lightingNode);
}

void TTerrainInterface::DestroyDecal(TTerrainDecal* decal)
{
	if (decal == nullptr)
		return;
	decal->~TTerrainDecal();
	tfree(decal);
}

void TTerrainInterface::AddRoadDecal(unsigned char, unsigned char, TMaterial*)
{
}

void TTerrainInterface::DeactivateTerrainSection(TTerrainSection* section)
{
	DeactivateTerrainSectionMesh(section);
	DeactivateTerrainSectionStrata(section);
	DeactivateTerrainSectionShadow(section);
}

void TTerrainInterface::DeactivateTerrainSectionMesh(TTerrainSection* section)
{
	// The meshes go to the end of the free list, in the section's order.
	while (TTerrainMeshEx* mesh = section->m_pMeshList)
	{
		MeshLinks* links = LinksOf(mesh);
		section->m_pMeshList = links->m_pNextInSection;
		TDList<TGenericDList::TNode>::Remove(links);
		m_oFreeMeshes.InsertTail(links);
	}
	section->InvalidateDecals();
	if (section->m_pGrassMesh != nullptr)
	{
		reinterpret_cast<GrassMeshLinks*>(section->m_pGrassMesh)->m_pSection = nullptr;
		section->m_pGrassMesh = nullptr;
	}
	section->Remove();
	section->m_uiTimeStamp = 0;
}

void TTerrainInterface::DeactivateTerrainSectionStrata(TTerrainSection* section)
{
	TStrataFieldBuffer* buffer = section->m_pStrataBuffer;
	if (buffer == nullptr)
		return;
	TDList<TStrataFieldBuffer>::Remove(buffer);
	buffer->m_ui8LOD = 0xff;
	section->m_pStrataBuffer = nullptr;
	m_oFreeStrataBuffers.InsertHead(buffer);
	m_uiNumStrataBuffers--;
}

void TTerrainInterface::DeactivateTerrainSectionShadow(TTerrainSection* section)
{
	TShadowFieldBuffer* buffer = section->m_pShadowBuffer;
	if (buffer == nullptr)
		return;
	TDList<TShadowFieldBuffer>::Remove(buffer);
	buffer->m_ui8LOD = 0xff;
	section->m_pShadowBuffer = nullptr;
	m_oFreeShadowBuffers.InsertHead(buffer);
	m_uiNumShadowBuffers--;
}

void TTerrainInterface::ResetSections()
{
	for (unsigned int i = 0; i < m_pHeightField->GetFieldSectionsX() * m_pHeightField->GetFieldSectionsZ(); i++)
	{
		TTerrainSection* section = &m_pSections[i];
		DeactivateTerrainSectionMesh(section);
		DeactivateTerrainSectionStrata(section);
		DeactivateTerrainSectionShadow(section);
		section->m_iBoundsLow = -1;
		section->m_iBoundsHigh = -1;
		section->SetDirty(true);
	}
}

TTerrainMeshEx* TTerrainInterface::GetFreeMesh()
{
	if (TGenericDList::TNode* mesh = m_oFreeMeshes.Head())
	{
		TDList<TGenericDList::TNode>::Remove(mesh);
		return MeshOf(mesh);
	}
	TTerrainSection* victim;
	if (!m_aActiveSections[0].IsEmpty())
		victim = m_aActiveSections[0].Tail();
	else if (!m_aActiveSections[1].IsEmpty())
		victim = m_aActiveSections[1].Head();
	else
		return nullptr;
	DeactivateTerrainSectionMesh(victim);
	TGenericDList::TNode* mesh = m_oFreeMeshes.Head();
	if (mesh == nullptr)
		return nullptr;
	TDList<TGenericDList::TNode>::Remove(mesh);
	return MeshOf(mesh);
}

unsigned int TTerrainInterface::IncreaseVertexCacheTStamp()
{
	unsigned int stamp = s_ui32TStamp + 1;
	if (stamp < s_ui32TStamp)
	{
		// Wrapped: no slot may look current, and 0 is skipped.
		for (TTerrainVertexCache& entry : s_oTTerrainVertexCache)
		{
			for (TTerrainVertexCache::Slot& slot : entry.m_aSlots)
				slot.m_uiTimeStamp = 0;
		}
		stamp = s_ui32TStamp + 2;
	}
	s_ui32TStamp = stamp;
	return stamp;
}

int TTerrainInterface::GetNumThrashedShadow()
{
	return s_iNumThrashedShadow;
}

int TTerrainInterface::GetNumThrashedStrata()
{
	return s_iNumThrashedStrata;
}

void TTerrainInterface::Destroy()
{
	m_oBeginSceneListener.Disconnect();
	ResetSections();
	for (unsigned int i = 0; i < s_ui32DefaultMeshBufferCacheSize; i++)
	{
		MeshLinks& entry = MeshCache(m_pMeshCache)[i];
		if (entry.m_pMesh != nullptr)
		{
			entry.m_pMesh->DestroyResource();
			entry.m_pMesh = nullptr;
		}
	}
	for (unsigned int i = 0; i < s_ui32DefaultGrassMeshCacheSize; i++)
	{
		GrassMeshLinks& entry = GrassMeshCache(m_pGrassMeshCache)[i];
		if (entry.m_pMesh != nullptr)
		{
			entry.m_pMesh->DestroyResource();
			entry.m_pMesh = nullptr;
		}
	}
	FreeAll(m_oFreeStrataBuffers);
	FreeAll(m_oUsedStrataBuffers);
	FreeAll(m_oFreeShadowBuffers);
	FreeAll(m_oUsedShadowBuffers);
	FreeAll(m_oFreeSectionSetElems);
	m_uiNumStrataBuffers = 0;
	m_uiNumShadowBuffers = 0;
	// The meshes belong to the mesh cache.
	while (UnlinkHead(m_oFreeMeshes) != nullptr)
	{
	}
	for (TDList<TTerrainSection>& list : m_aActiveSections)
		list.RemoveAll();
	m_oActiveGrassMeshes.RemoveAll();
	for (TMaterial*& material : m_apMaterials)
	{
		material->DestroyResource();
		material = nullptr;
	}
	if (m_pGrassShader != nullptr)
		m_pGrassShader->DestroyResource();
	if (m_pSections != nullptr)
	{
		// An array with its count before it (see Create).
		uintptr_t* count = reinterpret_cast<uintptr_t*>(m_pSections) - 1;
		for (uintptr_t i = *count; i != 0; i--)
			m_pSections[i - 1].~TTerrainSection();
		tfree(count);
	}
	if (m_pQuadTree != nullptr)
	{
		m_pQuadTree->~TerrainQuadTree();
		tfree(m_pQuadTree);
	}
	if (m_pHeightField != nullptr)
		delete m_pHeightField;
	m_pSections = nullptr;
	m_pHeightField = nullptr;
	m_pQuadTree = nullptr;
	// A member of the terrain shader at 0x60 (not named in the original).
	*reinterpret_cast<unsigned int*>(reinterpret_cast<unsigned char*>(m_pTerrainShader) + 0x60) = 0;
	TTerrainDecalMesh::Destroy();
}

void TTerrainInterface::DiscardSectionList(TQList<TTerrainSectionSetElem>& list)
{
	while (TTerrainSectionSetElem* elem = list.UnlinkHead())
		m_oFreeSectionSetElems.InsertTail(reinterpret_cast<TGenericDList::TNode*>(elem));
}

void TTerrainInterface::GetSectionSetSphere(TVector3& centre, float radius, TVector3& eye, TVector2& direction,
                                            TQList<TTerrainSectionSetElem>& list)
{
	// A quad around the centre: from `back` (radius behind, along `direction`) to `forward`
	// (along the eye's offset, scaled by how high it is), `radius` to either side.
	float height = eye.y;
	if (!(height >= 0.0f))
		height = -height;
	const float scale = (radius + radius) / height;
	const TVector2 forward(eye.x * scale, eye.z * scale);
	const TVector2 back(direction.x * -radius, -radius * direction.y);
	const TVector2 side(radius * direction.y, direction.x * -radius);
	TVector2 corners[4] = {TVector2(centre.x, centre.z), TVector2(centre.x, centre.z), TVector2(centre.x, centre.z),
	                       TVector2(centre.x, centre.z)};
	corners[0].Add(forward - side);
	corners[1].Add(forward + side);
	corners[2].Add(back - side);
	corners[3].Add(back + side);

	const float minX = MinOf(MinOf(MinOf(corners[0].x, corners[1].x), corners[2].x), corners[3].x);
	const float maxX = MaxOf(MaxOf(MaxOf(corners[0].x, corners[1].x), corners[2].x), corners[3].x);
	const float minZ = MinOf(MinOf(MinOf(corners[0].y, corners[1].y), corners[2].y), corners[3].y);
	const float maxZ = MaxOf(MaxOf(MaxOf(corners[0].y, corners[1].y), corners[2].y), corners[3].y);
	int x0 = TMath::FloorToInt(0.0625f * minX);
	int z0 = TMath::FloorToInt(minZ * 0.0625f);
	int x1 = TMath::CeilToInt(maxX * 0.0625f);
	int z1 = TMath::CeilToInt(maxZ * 0.0625f);

	// Clamped to the field; the last row and column are never included.
	const unsigned int sectionsX = m_pHeightField->GetFieldSectionsX();
	const auto clamp = [](int value, unsigned int size)
	{
		if (value < 0)
			value = 0;
		if (static_cast<unsigned int>(value) >= size)
			value = static_cast<int>(size - 1);
		return value;
	};
	x0 = clamp(x0, sectionsX);
	x1 = clamp(x1, sectionsX);
	const unsigned int sectionsZ = m_pHeightField->GetFieldSectionsZ();
	z0 = clamp(z0, sectionsZ);
	z1 = clamp(z1, sectionsZ);

	for (int z = z0; z < z1; z++)
	{
		for (int x = x0; x < x1; x++)
		{
			TTerrainSection* section = GetSection(static_cast<unsigned int>(x), static_cast<unsigned int>(z));
			TTerrainSectionSetElem* elem;
			if (TGenericDList::TNode* node = UnlinkHead(m_oFreeSectionSetElems))
			{
				elem = reinterpret_cast<TTerrainSectionSetElem*>(node);
			}
			else
			{
				void* memory = tmalloc(sizeof(TTerrainSectionSetElem), nullptr, -1);
				if (memory == nullptr)
					continue;
				elem = new (memory) TTerrainSectionSetElem;
			}
			elem->m_pSection = section;
			elem->m_fWeight = 1.0f;
			list.LinkTail(elem);
		}
	}
}

TTerrainSection* TTerrainInterface::ActivateTerrainSection(TTerrainSection* section, TVector3* eye)
{
	return ActivateTerrainSection(section->m_ui8PosX, section->m_ui8PosZ, section, eye);
}

TTerrainSection* TTerrainInterface::ActivateTempSection(TVector3* eye)
{
	// The most recently activated section, activated again with a height extent of 40.
	TTerrainSection* section = m_aActiveSections[0].Head();
	if (section == nullptr)
		section = m_aActiveSections[1].Head();
	if (section == nullptr)
		section = m_aActiveSections[2].Head();
	if (section == nullptr)
		return nullptr;
	const float extent = section->m_fExtentY;
	section->m_fExtentY = 40.0f;
	TTerrainSection* result = ActivateTerrainSection(section->m_ui8PosX, section->m_ui8PosZ, section, eye);
	section->m_fExtentY = extent;
	return result;
}

void TTerrainInterface::CullTerrain(TPlane* planes, unsigned int planeCount, TTerrainSection** sections,
                                    unsigned int planeMask, TPlane* extraPlanes, int extraMask)
{
	*sections = nullptr;
	if (m_pQuadTree != nullptr)
		m_pQuadTree->Cull(planes, planeCount, sections, planeMask, extraPlanes, extraMask);
}

void TTerrainInterface::SetLightColours(const TVector3& ambient, const TVector3& sun)
{
	TVector3 grassAmbient = ambient;
	TVector3 grassSun = sun;
	m_oAmbientColour = ambient;
	m_oSunColour = sun;
	m_pTerrainShader->SetLightColours(m_oSunColour, m_oAmbientColour);
	if (m_pGrassShader != nullptr)
	{
		m_pGrassShader->SetAmbient(grassAmbient);
		m_pGrassShader->SetSun(grassSun);
	}
}

void TTerrainInterface::SetAmbientColour(const TVector3& colour)
{
	TVector3 grassAmbient = colour;
	m_oAmbientColour = colour;
	m_pTerrainShader->SetLightColours(m_oSunColour, m_oAmbientColour);
	if (m_pGrassShader != nullptr)
		m_pGrassShader->SetAmbient(grassAmbient);
}

void TTerrainInterface::SetSunColour(const TVector3& colour)
{
	TVector3 grassSun = colour;
	m_oSunColour = colour;
	m_pTerrainShader->SetLightColours(m_oSunColour, m_oAmbientColour);
	if (m_pGrassShader != nullptr)
		m_pGrassShader->SetSun(grassSun);
}

void TTerrainInterface::SetWaterHeight(float height)
{
	m_pTerrainShader->SetWaterHeight(height);
}

void TTerrainInterface::SetGrassModulateScale(float scale)
{
	m_pTerrainShader->SetGrassModulateScale(scale);
}

void TTerrainInterface::UpdateWaterDepth()
{
	const THeightField* field = m_pHeightField;
	const unsigned int lastX = field->GetFieldSizeX() - 1;
	const unsigned int lastZ = field->GetFieldSizeZ() - 1;
	float highest = field->GetHeight(0u, 0u);
	for (unsigned int x = 0; x <= lastX; x++)
		highest = MaxOf(highest, m_pHeightField->GetHeight(x, 0u));
	for (unsigned int x = 0; x <= lastX; x++)
		highest = MaxOf(highest, m_pHeightField->GetHeight(x, lastZ));
	for (unsigned int z = 0; z <= lastZ; z++)
		highest = MaxOf(highest, m_pHeightField->GetHeight(0u, z));
	for (unsigned int z = 0; z <= lastZ; z++)
		highest = MaxOf(highest, m_pHeightField->GetHeight(lastX, z));
	float depth = -highest;
	depth = depth >= 1.5f ? depth : 1.5f;
	depth = 4.5f >= depth ? depth : 4.5f;
	m_pTerrainShader->Unknown69(0, depth);
}

void TTerrainInterface::UnlockBuffer(THeightFieldBuffer* buffer)
{
	const unsigned int x = buffer->m_uiSectionX;
	const unsigned int z = buffer->m_uiSectionZ;
	TTerrainSection* section = GetSection(x, z);
	DeactivateTerrainSectionMesh(section);
	DeactivateTerrainSectionStrata(section);
	DeactivateTerrainSectionShadow(section);
	section->m_iBoundsLow = -1;
	section->m_iBoundsHigh = -1;
	m_pHeightField->UnlockBuffer(buffer);
	section->InvalidateDecals();
	m_pQuadTree->Update(x, z, x + 1, z + 1);
}

void TTerrainInterface::UpdateQuadTree(unsigned int x0, unsigned int z0, unsigned int x1, unsigned int z1)
{
	m_pQuadTree->Update(x0, z0, x1, z1);
}

TStrataFieldBuffer* TTerrainInterface::CacheStrataBuffer(unsigned int x, unsigned int z, TTerrainSection* section)
{
	TStrataFieldBuffer* buffer = section->m_pStrataBuffer;
	if (buffer != nullptr)
	{
		// Without the high end terrain, sections flagged 0x200 are always at full detail.
		if (!m_pTerrainShader->IsHighEndTerrain() && (section->m_uiFlags & 0x200) != 0 && buffer->m_ui8LOD != 0)
		{
			ComputeStrataBuffer(*buffer, x, z, 0, buffer->m_ui8LOD);
			buffer->m_ui8LOD = 0;
		}
		TDList<TStrataFieldBuffer>::Remove(buffer);
		m_oUsedStrataBuffers.InsertHead(buffer);
		return buffer;
	}

	buffer = UnlinkHead(m_oFreeStrataBuffers);
	if (buffer == nullptr)
	{
		if (m_uiNumStrataBuffers < m_uiStrataBufferCacheSize)
		{
			void* memory = tmalloc(sizeof(TStrataFieldBuffer), nullptr, -1);
			if (memory != nullptr)
			{
				buffer = new (memory) TStrataFieldBuffer;
				buffer->m_ui8LOD = 0xff;
				buffer->m_pSection = nullptr;
			}
		}
		else
		{
			// Full: take the least recently used one (the cache size must not be 0).
			s_iNumThrashedStrata++;
			DeactivateTerrainSectionStrata(m_oUsedStrataBuffers.Tail()->m_pSection);
			buffer = UnlinkHead(m_oFreeStrataBuffers);
		}
		if (buffer == nullptr)
			return nullptr;
	}
	buffer->m_ui8SectionX = static_cast<unsigned char>(x);
	buffer->m_ui8SectionZ = static_cast<unsigned char>(z);
	unsigned int lod = (section->m_uiLODState & 0xc00) >> 10;
	if (!m_pTerrainShader->IsHighEndTerrain() && (section->m_uiFlags & 0x200) != 0)
		lod = 0;
	ComputeStrataBuffer(*buffer, x, z, lod, 0xff);
	buffer->m_ui8LOD = static_cast<unsigned char>(lod);
	m_oUsedStrataBuffers.InsertHead(buffer);
	m_uiNumStrataBuffers++;
	buffer->m_pSection = section;
	section->m_pStrataBuffer = buffer;
	return buffer;
}

TShadowFieldBuffer* TTerrainInterface::CacheShadowBuffer(unsigned int x, unsigned int z, TTerrainSection* section)
{
	TShadowFieldBuffer* buffer = section->m_pShadowBuffer;
	if (buffer != nullptr)
	{
		if (!m_pTerrainShader->IsHighEndTerrain() && (section->m_uiFlags & 0x200) != 0 && buffer->m_ui8LOD != 0)
		{
			ComputeShadowBuffer(*buffer, x, z, 0, buffer->m_ui8LOD);
			buffer->m_ui8LOD = 0;
		}
		TDList<TShadowFieldBuffer>::Remove(buffer);
		m_oUsedShadowBuffers.InsertHead(buffer);
		return buffer;
	}

	buffer = UnlinkHead(m_oFreeShadowBuffers);
	if (buffer == nullptr)
	{
		if (m_uiNumShadowBuffers < m_uiShadowBufferCacheSize)
		{
			void* memory = tmalloc(sizeof(TShadowFieldBuffer), nullptr, -1);
			if (memory != nullptr)
			{
				buffer = new (memory) TShadowFieldBuffer;
				buffer->m_ui8LOD = 0xff;
			}
		}
		else
		{
			s_iNumThrashedShadow++;
			DeactivateTerrainSectionShadow(m_oUsedShadowBuffers.Tail()->m_pSection);
			buffer = UnlinkHead(m_oFreeShadowBuffers);
		}
		if (buffer == nullptr)
			return nullptr;
	}
	buffer->m_ui8SectionX = static_cast<unsigned char>(x);
	buffer->m_ui8SectionZ = static_cast<unsigned char>(z);
	unsigned int lod = (section->m_uiLODState & 0xc00) >> 10;
	if (!m_pTerrainShader->IsHighEndTerrain() && (section->m_uiFlags & 0x200) != 0)
		lod = 0;
	ComputeShadowBuffer(*buffer, x, z, lod, 0xff);
	buffer->m_ui8LOD = static_cast<unsigned char>(lod);
	m_oUsedShadowBuffers.InsertHead(buffer);
	m_uiNumShadowBuffers++;
	buffer->m_pSection = section;
	section->m_pShadowBuffer = buffer;
	return buffer;
}

bool TTerrainInterface::OnLostDevice()
{
	TTerrainInterface* terrain = ms_pTerrainInterface;
	if (terrain != nullptr && terrain->m_pHeightField != nullptr)
	{
		for (unsigned int x = 0; x < terrain->m_pHeightField->GetFieldSectionsX(); x++)
		{
			for (unsigned int z = 0; z < terrain->m_pHeightField->GetFieldSectionsZ(); z++)
			{
				TTerrainSection* section = terrain->GetSection(x, z);
				terrain->DeactivateTerrainSectionMesh(section);
				terrain->DeactivateTerrainSectionStrata(section);
				terrain->DeactivateTerrainSectionShadow(section);
				terrain->GetSection(x, z)->SetDirty(true);
			}
		}
	}
	for (unsigned int i = 0; i < s_ui32DefaultGrassMeshCacheSize; i++)
	{
		GrassMeshLinks& entry = GrassMeshCache(m_pGrassMeshCache)[i];
		if (entry.m_pMesh != nullptr)
		{
			entry.m_pMesh->DestroyResource();
			entry.m_pMesh = nullptr;
		}
	}
	return true;
}

bool TTerrainInterface::OnResetDevice()
{
	for (unsigned int i = 0; i < s_ui32DefaultGrassMeshCacheSize; i++)
	{
		if (GrassMeshCache(m_pGrassMeshCache)[i].m_pMesh == nullptr)
		{
			TGrassMesh* mesh = m_pGrassShader->CreateMesh(nullptr);
			mesh->Unknown11(0, TVector3::VEC_ZERO);
			GrassMeshCache(m_pGrassMeshCache)[i].m_pMesh = mesh;
		}
	}
	return true;
}

void TTerrainInterface::OutputIndex(TTPatchStrip* strips, unsigned int& count, TTerrainSection*, unsigned char a,
                                    unsigned char b, unsigned char c, unsigned char d, unsigned char e, unsigned char f,
                                    unsigned char g)
{
	unsigned char* entry = reinterpret_cast<unsigned char*>(strips) + count * 7;
	entry[0] = a;
	entry[1] = b;
	entry[2] = c;
	entry[3] = d;
	entry[4] = e;
	entry[5] = f;
	entry[6] = g;
	count++;
}

bool TTerrainInterface::BeginSceneCallback(TTerrainInterface* terrain, TRenderInterface*,
                                           TRenderInterface::BeginSceneEvent*)
{
	terrain->m_aActiveSections[1].MoveAllToHead(terrain->m_aActiveSections[0]);
	terrain->m_aActiveSections[2].MoveAllToHead(terrain->m_aActiveSections[1]);
	terrain->m_iActiveMeshCount = 0;
	terrain->m_bUnknownC = false;
	if (terrain->m_uiActivationStamp + 1 == 0)
	{
		// Wrapped: no section may look active.
		terrain->m_uiActivationStamp = 1;
		for (TTerrainSection* section = terrain->m_aActiveSections[1].Head(); section != nullptr;
		     section = terrain->m_aActiveSections[1].Next(section))
			section->m_uiTimeStamp = 0;
		for (TTerrainSection* section = terrain->m_aActiveSections[0].Head(); section != nullptr;
		     section = terrain->m_aActiveSections[0].Next(section))
			section->m_uiTimeStamp = 0;
		for (TGenericDList::TNode* node = terrain->m_oActiveGrassMeshes.Head(); node != nullptr;
		     node = terrain->m_oActiveGrassMeshes.Next(node))
			static_cast<GrassMeshLinks*>(node)->m_uiTimeStamp = 0;
	}
	else
	{
		terrain->m_uiActivationStamp++;
	}
	s_iNumThrashedStrata = 0;
	s_iNumThrashedShadow = 0;
	return true;
}

unsigned short* TTerrainInterface::GetVRemapTable()
{
	return s_aui16VRemap;
}

} // namespace Toshi
