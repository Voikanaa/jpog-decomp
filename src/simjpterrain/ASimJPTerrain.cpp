#include "simjpterrain/ASimJPTerrain.h"

#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/HeightGrid.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TTerrainMesh.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>
#include <cmath>

using jpog::simjpterrain::Truncate;
using Toshi::TClass;
using Toshi::THeightField;
using Toshi::TObject;
using Toshi::TTerrainInterface;
using Toshi::TTerrainSection;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr unsigned int SECTION_SIZE = Toshi::THeightFieldBuffer::SIZE;
constexpr unsigned int SECTION_VERTICES = Toshi::TStrataFieldBuffer::SIZE;

ASimJPHeightField& GetGameHeightField(const ASimJPTerrain& terrain)
{
	return *static_cast<ASimJPHeightField*>(terrain.GetHeightField());
}

} // namespace

JPOG_DEFINE_CLASS_WITH_VERSION(ASimJPTerrain, TTerrainInterface, 0x20000)

const TVector3 ASimJPTerrain::s_vSunlight(0.0f, -0.70710677f, 0.70710677f);
ASimJPTerrain::ASimJPTerrain()
{
}

ASimJPTerrain::~ASimJPTerrain()
{
}

void ASimJPTerrain::Destroy()
{
}

void ASimJPTerrain::Create(unsigned int sectionsX, unsigned int sectionsZ, Toshi::TRenderInterface* renderer,
                           const char* name)
{
	TTerrainInterface::Create(ASimJPHeightField::m_sClass, sectionsX, sectionsZ, renderer, name);
	GetGameHeightField(*this).m_pTerrain = this;

	const float sizeX = 0.0005f * static_cast<float>(sectionsX * SECTION_SIZE);
	const float sizeZ = 0.0005f * static_cast<float>(sectionsZ * SECTION_SIZE);
	m_oNoise.init(m_uiSeed);
	m_oNoise.InitializePerlinNoise(1, 320.0f, 0.2f, 0.0f, 0.0f, sizeX, sizeZ, 2000.0f, 2000.0f);
	m_oNoiseTexture.InitializeTexture(0xCA0, 1, 60.0f, 0.02f, 0.0f, 0.0f, sizeX, sizeZ, 2000.0f, 2000.0f);
	m_oNoise.init(m_uiSeed); // the original does this with another object; all share the gradients
}

void ASimJPTerrain::Precache()
{
	Toshi::TRenderInterface* renderer = GetRenderer();
	Toshi::TTerrainShader* shader = GetTerrainShader();
	const THeightField& heights = *GetHeightField();
	const unsigned short* vertexOrder = GetVRemapTable();
	constexpr unsigned int NUM_VERTICES = SECTION_VERTICES * SECTION_VERTICES;

	renderer->BeginScene();
	for (unsigned int z = 0; z < heights.GetFieldSectionsZ(); ++z)
	{
		for (unsigned int x = 0; x < heights.GetFieldSectionsX(); ++x)
		{
			TTerrainSection* section = GetSection(x, z);
			section->SetDirty(true);
			const unsigned int grassMask = ComputeGrassMask(section);
			section->SetGrass(grassMask < 0xF);
			Toshi::TTerrainMeshEx* item = GetFreeMesh();
			item->m_pSection = section;
			item->m_pNextInSection = section->GetMeshList();
			section->SetMeshList(item);
			if (Toshi::TTerrainMesh* mesh = item->m_pMesh)
			{
				mesh->SetPosition(
				    TVector3(static_cast<float>(x * SECTION_SIZE), 0.0f, static_cast<float>(z * SECTION_SIZE)));
				Toshi::TStrataFieldBuffer* strata = CacheStrataBuffer(x, z, section);
				Toshi::TShadowFieldBuffer* shadow = CacheShadowBuffer(x, z, section);
				if (strata != nullptr && shadow != nullptr)
				{
					section->SetDirty(false);
					Toshi::TTerrainMesh::LockBuffer lock = {};
					if (shader->IsHighEndTerrain() && mesh->Lock(&lock))
					{
						auto* vertices = static_cast<unsigned int*>(lock.oVertices.apStreams[0]);
						float average;
						signed char offsets[NUM_VERTICES];
						heights.GetSectionDataRaw(x, z, average, offsets);
						for (unsigned int i = 0; i < NUM_VERTICES; ++i)
						{
							vertices[vertexOrder[i]] = static_cast<unsigned int>(shadow->m_aui8Sunlight[i]) << 24 |
							                           static_cast<unsigned int>(shadow->m_aui8Strengths[i]) << 16 |
							                           static_cast<unsigned int>(offsets[i] + 128) << 8 |
							                           strata->m_aui8Strata[i];
						}
						mesh->Unlock(NUM_VERTICES, 0);
					}
					shader->RenderToTexture(mesh, grassMask, strata->m_aui8Strata, shadow->m_aui8Strengths,
					                        shadow->m_aui8Sunlight);
				}
			}
			DeactivateTerrainSectionMesh(section);
			if (shader->IsHighEndTerrain())
			{
				DeactivateTerrainSectionShadow(section);
				DeactivateTerrainSectionStrata(section);
			}
		}
	}
	renderer->EndScene();
}

void ASimJPTerrain::ComputeStrataBuffer(Toshi::TStrataFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
                                        unsigned int lod, unsigned int)
{
	CacheSectionHeights(sectionX, sectionZ);
	const float mountainScale = 1.0f / m_fPureMountainHeight;
	const float shoreScale = 1.0f / (m_fHillStartingHeight - m_fDeepWaterEnd);
	const float hillsScale = 1.0f / (m_fEndWaterBlend - m_fHillStartingHeight);
	const unsigned char* texture = m_oNoiseTexture.GetSectionTexture(sectionX, sectionZ);
	const unsigned int step = 1u << lod;
	const unsigned int width = GetHeightCacheWidth();
	for (unsigned int z = 0; z < SECTION_VERTICES; z += step)
	{
		const float* row = GetHeightCache() + width * (z + 1) + 1;
		for (unsigned int x = 0; x < SECTION_VERTICES; x += step)
		{
			const float height = row[x];
			const float noise = static_cast<float>(texture[z * SECTION_VERTICES + x]);
			float type;
			if (!(height >= m_fHillStartingHeight))
			{
				type = noise * m_fDeepWaterScale + m_fDeepWaterTranslate;
				if (height > m_fDeepWaterEnd)
				{
					const float share = (height - m_fDeepWaterEnd) * shoreScale;
					type = m_fBeach * share + (1.0f - share) * type;
				}
			}
			else if (height > m_fMountainStartingHeight)
			{
				const float share = (height - m_fMountainStartingHeight) * mountainScale;
				type = 1.0f;
				if (share < 1.0f)
				{
					const float mountainNoise = static_cast<float>(m_oNoiseTexture.GetCurSectionTextureValue(
					    static_cast<int>(sectionX * 2), static_cast<int>(sectionZ * 2), static_cast<int>(x * 2),
					    static_cast<int>(z * 2)));
					type = std::min((1.0f - share) * (noise * m_fHillScale + m_fHillTranslate) +
					                    share * (mountainNoise * m_fMountainScale + m_fMountainTranslate),
					                1.0f);
				}
			}
			else
			{
				type = noise * m_fHillScale + m_fHillTranslate;
				if (height < m_fEndWaterBlend)
					type = std::max((height - m_fHillStartingHeight) * hillsScale * type, m_fBeach);
			}
			buffer.m_aui8Strata[z * SECTION_VERTICES + x] = static_cast<unsigned char>(Truncate(type * 253.0f));
		}
	}
}

void ASimJPTerrain::ComputeShadowBuffer(Toshi::TShadowFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
                                        unsigned int lod, unsigned int)
{
	CacheSectionHeights(sectionX, sectionZ);
	const float detailScale = 255.0f / m_fDetailBegin;
	const unsigned char* texture = m_oNoiseTexture.GetSectionTexture(sectionX + 13, sectionZ + 5);
	const unsigned int step = 1u << lod;
	const unsigned int width = GetHeightCacheWidth();
	for (unsigned int z = 0; z < SECTION_VERTICES; z += step)
	{
		const float* row = GetHeightCache() + width * (z + 1) + 1;
		for (unsigned int x = 0; x < SECTION_VERTICES; x += step)
		{
			const float* point = row + x;
			const float height = *point;
			const float slopeZ = point[-static_cast<int>(width)] - point[width];
			Toshi::TVector4 normal(((height - point[1]) - (height - point[-1])) * 2.0f, -4.0f, slopeZ * 2.0f, 0.0f);
			normal.Normalise();
			const float light = std::max(normal.z * s_vSunlight.z + normal.y * s_vSunlight.y, 0.0f);
			const unsigned int i = z * SECTION_VERTICES + x;
			buffer.m_aui8Sunlight[i] = static_cast<unsigned char>(Truncate(light * light * light * 255.0f));

			int strength = 0;
			if (height >= m_fDetailBegin)
			{
				const float flatness = normal.y * normal.y;
				strength = Truncate(flatness * flatness * 255.0f);
				if (texture[i] < 100)
					strength -= (100 - texture[i]) * 2; // below 0 it starts again at 255, as in the original
			}
			else if (height > 0.0f)
			{
				strength = Truncate(height * detailScale);
			}
			buffer.m_aui8Strengths[i] = static_cast<unsigned char>(strength);
		}
	}
}

unsigned int ASimJPTerrain::ComputeGrassMask(TTerrainSection* section)
{
	// No grass if everything is less than 2 m above the sea.
	if (!(-section->GetHighestPoint() + -2.0f > 0.0f))
		return 0xF;
	const unsigned int shifts[] = {s_uiBLUIShift, s_uiBRUIShift, s_uiTLUIShift, s_uiTRUIShift};
	unsigned int mask = 0;
	for (int i = 0; i < 4; ++i)
	{
		const unsigned int content = section->GetFlags() >> shifts[i] & s_uiUIMask;
		if (IsBuildingOrFenceFlag(content) || content == s_uiRoad || content == s_uiSafariPoint)
			mask |= 1u << i;
	}
	return mask;
}

void ASimJPTerrain::ComputeAuxBuffer(unsigned int sectionX, unsigned int sectionZ)
{
	AddSectionFlags(sectionX, sectionZ, TerrainSectionIsActive);
}

float ASimJPTerrain::GetShadow(unsigned int x, unsigned int z) const
{
	const THeightField& heights = *GetHeightField();
	const float height = heights.GetHeight(x, z);
	const float left = height - heights.GetHeight(x == 0 ? 0 : x - 1, z);
	const float right = height - heights.GetHeight(x + 1, z);
	const float slopeZ = heights.GetHeight(x, z == 0 ? 0 : z - 1) - heights.GetHeight(x, z + 1);
	TVector3 normal(2.0f * right + -left * 2.0f, -4.0f, slopeZ + slopeZ);
	normal.Normalise();
	return std::max(normal.DotProduct(s_vSunlight), 0.0f);
}

void ASimJPTerrain::SetKernel(Toshi::TKernelInterface* kernel)
{
	m_pKernel = kernel;
}

Toshi::TKernelInterface* ASimJPTerrain::GetKernel()
{
	return m_pKernel;
}

void ASimJPTerrain::LoadTerrainTextures()
{
}

void ASimJPTerrain::UnloadTerrainTextures()
{
}

void ASimJPTerrain::SaveUIDataAsPPM(const Toshi::TCString&)
{
}

bool ASimJPTerrain::Serialise(Toshi::TFile* file)
{
	GetHeightField()->Serialise(file);
	return true;
}

bool ASimJPTerrain::Deserialise(Toshi::TFile* file)
{
	THeightField& heights = *GetHeightField();
	for (unsigned int z = 0; z < heights.GetFieldSectionsZ(); ++z)
	{
		for (unsigned int x = 0; x < heights.GetFieldSectionsX(); ++x)
		{
			TTerrainSection* section = GetSection(x, z);
			DeactivateTerrainSection(section);
			section->SetFlags(section->GetFlags() & s_uiSerialise4Mask);
		}
	}
	ResetSections();
	heights.Deserialise(file);
	UpdateQuadTree(0, 0, heights.GetFieldSectionsX(), heights.GetFieldSectionsZ());
	UpdateWaterDepth();
	RefreshGrassFlags(0, 0, heights.GetFieldSizeX() - 1, heights.GetFieldSizeZ() - 1);
	return false;
}

void ASimJPTerrain::GenerateIslaNublar()
{
	ASimJPHeightField& heights = GetGameHeightField(*this);
	heights.SetKernel(m_pKernel);
	ResetSections();
	heights.GenerateIslaNublar();
	UpdateQuadTree(0, 0, heights.GetFieldSectionsX(), heights.GetFieldSectionsZ());
	UpdateWaterDepth();
	InitializeGrass();
	InitializeUIFlags();
	Precache();
}

void ASimJPTerrain::GenerateCustom(unsigned int seed, float beachHeight, float falloff, float roundness,
                                   float hillHeight, int mountains, int maxMountainSize, int mountainHeight, int rivers,
                                   int maxBranches, float minFreeLand, float maxFreeLand, float waterHeight)
{
	ASimJPHeightField& heights = GetGameHeightField(*this);
	heights.SetKernel(m_pKernel);
	ResetSections();
	heights.GenerateCustomHeightField(seed, beachHeight, falloff, roundness, hillHeight, mountains, maxMountainSize,
	                                  mountainHeight, rivers, maxBranches, minFreeLand, maxFreeLand, waterHeight);
	UpdateQuadTree(0, 0, heights.GetFieldSectionsX(), heights.GetFieldSectionsZ());
	UpdateWaterDepth();
	InitializeGrass();
	InitializeUIFlags();
	Precache();
}

void ASimJPTerrain::Copy(ASimJPHeightFieldGeneration* source)
{
	ASimJPHeightField& heights = GetGameHeightField(*this);
	heights.SetKernel(m_pKernel);
	ResetSections();
	heights.Copy(source);
	UpdateQuadTree(0, 0, heights.GetFieldSectionsX(), heights.GetFieldSectionsZ());
	UpdateWaterDepth();
	InitializeGrass();
	InitializeUIFlags();
	Precache();
}

void ASimJPTerrain::GetHeightWithOffset(TVector3& position)
{
	position.y = -GetHeightField()->GetHeight(position.x, position.z);
	ApplyOffsetToPos(position);
}

void ASimJPTerrain::GetLODHeightWithOffset(TVector3& position)
{
	position.y = -GetLODHeight(position.x, position.z);
	ApplyOffsetToPos(position);
}

void ASimJPTerrain::ApplyOffsetToPos(TVector3& position)
{
	const auto cellX = static_cast<unsigned int>(Truncate(position.x));
	const auto cellZ = static_cast<unsigned int>(Truncate(position.z));
	const unsigned int content = GetUIFlags(cellX, cellZ);
	if (content < s_uiFreeBuildingHighRectBL)
		return;

	// The platform is over four cells: all are handled like the one at the bottom left. Both shapes are the same if x
	// and z are swapped.
	const bool rectangle = content < s_uiFreeBuildingHighPlusBL;
	const unsigned int cell = content - (rectangle ? s_uiFreeBuildingHighRectBL : s_uiFreeBuildingHighPlusBL);
	float x = position.x - static_cast<float>(cellX & ~7u);
	float z = position.z - static_cast<float>(cellZ & ~7u);
	if (cell == 1 || cell == 3)
		x = 8.0f - x;
	if (cell == 2 || cell == 3)
		z = 8.0f - z;
	const float inner = std::max(x, z);
	const float outer = std::min(x, z);

	// A ramp, then the platform.
	constexpr float HEIGHT = 0.3f;
	float offset = 0.0f;
	if (rectangle)
	{
		constexpr float RAMP_START = 2.0f;
		constexpr float RAMP_END = 8.0f - 4.5f;
		if (outer >= RAMP_START)
			offset = outer < RAMP_END ? ((outer - RAMP_START) * HEIGHT) / (RAMP_END - RAMP_START) : HEIGHT;
	}
	else
	{
		constexpr float ARM_START = 4.0f; // the ramp at the end of an arm
		constexpr float ARM_END = 8.0f - 2.75f;
		constexpr float SIDE_START = 1.5f; // and at its side
		constexpr float SIDE_WIDTH = 1.0f;
		constexpr float ARM_SCALE = 1.0f / (ARM_END - ARM_START);
		if (ARM_SCALE * SIDE_WIDTH * (inner - ARM_START) + SIDE_START <= outer)
		{
			if (inner > ARM_START)
				offset = inner < ARM_END ? (inner - ARM_START) * (HEIGHT * ARM_SCALE) : HEIGHT;
		}
		else if (outer > SIDE_START)
		{
			offset = outer < SIDE_WIDTH + SIDE_START ? (outer - SIDE_START) * (HEIGHT / SIDE_WIDTH) : HEIGHT;
		}
	}
	position.y = position.y - offset;
}

void ASimJPTerrain::InitializeGrass()
{
	const THeightField& heights = *GetHeightField();
	for (unsigned int z = SECTION_SIZE / 2; z < heights.GetFieldSizeZ(); z += SECTION_SIZE)
	{
		for (unsigned int x = SECTION_SIZE / 2; x < heights.GetFieldSizeX(); x += SECTION_SIZE)
		{
			const float strata = ComputeStrataPoint(x, z);
			if (strata > 0.25f && strata < 0.6f)
				AddFlags(x, z, TerrainSectionGrass);
		}
	}
}

void ASimJPTerrain::InitializeUIFlags()
{
	const THeightField& heights = *GetHeightField();
	const unsigned int cellSize = s_uiTerrainUIBlockSize;
	const auto isWater = [&](unsigned int startX, unsigned int startZ)
	{
		for (unsigned int z = startZ; z < startZ + cellSize; ++z)
		{
			for (unsigned int x = startX; x < startX + cellSize; ++x)
			{
				if (!(heights.GetHeight(x, z) > 0.0f))
					return true;
			}
		}
		return false;
	};
	for (unsigned int sectionZ = 0; sectionZ < heights.GetFieldSectionsZ(); ++sectionZ)
	{
		for (unsigned int sectionX = 0; sectionX < heights.GetFieldSectionsX(); ++sectionX)
		{
			// Sections that can't have water because of their average height are water too, so nothing can be built
			// on high mountains.
			const float average = heights.GetSection(sectionX, sectionZ)->m_fBaseHeight;
			const bool allWater = average - 128.0f * THeightField::s_fSectionHRangeOn128 > 0.0f;
			const bool someLand = 127.0f * THeightField::s_fSectionHRangeOn128 + average > 0.0f;
			for (unsigned int i = 0; i < 4 && someLand; ++i)
			{
				const unsigned int x = sectionX * SECTION_SIZE + i % 2 * cellSize;
				const unsigned int z = sectionZ * SECTION_SIZE + i / 2 * cellSize;
				if (allWater || isWater(x, z))
					SetUIFlags(x, z, s_uiWater);
			}
			GetSection(sectionX, sectionZ)->SetDirty(true);
		}
	}
}
