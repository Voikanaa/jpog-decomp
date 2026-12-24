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

// The bits of the cell at a position in its section's flags.
unsigned int GetCellShift(unsigned int x, unsigned int z)
{
	const bool left = x % SECTION_SIZE < ASimJPTerrain::s_uiTerrainUIBlockSize;
	const bool bottom = z % SECTION_SIZE < ASimJPTerrain::s_uiTerrainUIBlockSize;
	if (bottom)
		return left ? ASimJPTerrain::s_uiBLUIShift : ASimJPTerrain::s_uiBRUIShift;
	return left ? ASimJPTerrain::s_uiTLUIShift : ASimJPTerrain::s_uiTRUIShift;
}

unsigned int GetCell(unsigned int flags, unsigned int shift)
{
	return flags >> shift & ASimJPTerrain::s_uiUIMask;
}

unsigned int SetCell(unsigned int flags, unsigned int shift, unsigned int content)
{
	return (flags & ~(ASimJPTerrain::s_uiUIMask << shift)) | content << shift;
}

// Calls `action(x, z)` for the middle of each cell, row by row.
template <class Action>
void ForEachCellMiddle(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                       const Action& action)
{
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	for (unsigned int z = top / size * size + size / 2; z < bottom; z += size)
	{
		for (unsigned int x = left / size * size + size / 2; x < right; x += size)
			action(x, z);
	}
}

// True if `test(content)` is for any cell of a region, whose sides may be swapped.
template <class Test>
bool AnyInRegion(const ASimJPTerrain& terrain, unsigned int left, unsigned int top, unsigned int right,
                 unsigned int bottom, const Test& test)
{
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	for (unsigned int z = std::min(top, bottom); z < std::max(top, bottom); z += size)
	{
		for (unsigned int x = std::min(left, right); x < std::max(left, right); x += size)
		{
			if (test(GetCell(terrain.GetSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE), GetCellShift(x, z))))
				return true;
		}
	}
	return false;
}

bool ClampCoordinate(float& value, unsigned int size)
{
	if (!(value >= 0.0f))
	{
		value = 0.0f;
		return true;
	}
	if (value > static_cast<float>(size))
	{
		value = static_cast<float>(size);
		return true;
	}
	return false;
}

bool ClampCoordinate(int& value, unsigned int size)
{
	const int clamped = std::clamp(value, 0, static_cast<int>(size));
	const bool changed = clamped != value;
	value = clamped;
	return changed;
}

} // namespace

JPOG_DEFINE_CLASS_WITH_VERSION(ASimJPTerrain, TTerrainInterface, 0x20000)

const TVector3 ASimJPTerrain::s_vSunlight(0.0f, -0.70710677f, 0.70710677f);
const unsigned int ASimJPTerrain::s_uiNumBitsPerUI = 5;
const unsigned int ASimJPTerrain::s_uiUIMask = 0x1F;
const unsigned int ASimJPTerrain::s_uiTLUIShift = 10;
const unsigned int ASimJPTerrain::s_uiTRUIShift = 15;
const unsigned int ASimJPTerrain::s_uiBLUIShift = 20;
const unsigned int ASimJPTerrain::s_uiBRUIShift = 25;
const unsigned int ASimJPTerrain::s_uiBuilding = 1;
const unsigned int ASimJPTerrain::s_uiFreeBuilding = 2;
const unsigned int ASimJPTerrain::s_uiFence = 3;
const unsigned int ASimJPTerrain::s_uiPaleoTree = 4;
const unsigned int ASimJPTerrain::s_uiModernTree = 5;
const unsigned int ASimJPTerrain::s_uiRoad = 6;
const unsigned int ASimJPTerrain::s_uiWater = 7;
const unsigned int ASimJPTerrain::s_uiSafariPoint = 8;
const unsigned int ASimJPTerrain::s_uiDirtyRoad = 9;
const unsigned int ASimJPTerrain::s_uiRoadWithBench = 10;
const unsigned int ASimJPTerrain::s_uiDirtyRoadWithBench = 11;
const unsigned int ASimJPTerrain::s_uiRoadWithBin = 12;
const unsigned int ASimJPTerrain::s_uiDirtyRoadWithBin = 13;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighRectBL = 14;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighRectBR = 15;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighRectTL = 16;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighRectTR = 17;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighPlusBL = 18;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighPlusBR = 19;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighPlusTL = 20;
const unsigned int ASimJPTerrain::s_uiFreeBuildingHighPlusTR = 21;
const unsigned int ASimJPTerrain::s_uiPartialObstructedBuilding = 22;
const unsigned int ASimJPTerrain::s_uiRoad4Mask = 0x0C631800;
const unsigned int ASimJPTerrain::s_uiSerialise4Mask = 0xF9CE73FF;
const unsigned int ASimJPTerrain::TerrainSectionGrass = 0x40000000;
const unsigned int ASimJPTerrain::TerrainSectionIsActive = 0x80000000;
const unsigned int ASimJPTerrain::s_uiTerrainUIBlockSize = 8;
const unsigned int ASimJPTerrain::s_uiTerrainUIShift = 3;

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
	const float mountainScale = 1.0f / m_fMountainRange;
	const float shoreScale = 1.0f / (m_fSandEnd - m_fSeaFloorEnd);
	const float hillsScale = 1.0f / (m_fHillsBegin - m_fSandEnd);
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
			if (!(height >= m_fSandEnd))
			{
				type = noise * m_fSeaFloorNoise + m_fSeaFloor;
				if (height > m_fSeaFloorEnd)
				{
					const float share = (height - m_fSeaFloorEnd) * shoreScale;
					type = m_fSand * share + (1.0f - share) * type;
				}
			}
			else if (height > m_fMountainsBegin)
			{
				const float share = (height - m_fMountainsBegin) * mountainScale;
				type = 1.0f;
				if (share < 1.0f)
				{
					const float mountainNoise = static_cast<float>(m_oNoiseTexture.GetCurSectionTextureValue(
					    static_cast<int>(sectionX * 2), static_cast<int>(sectionZ * 2), static_cast<int>(x * 2),
					    static_cast<int>(z * 2)));
					type = std::min((1.0f - share) * (noise * m_fHillsNoise + m_fHills) +
					                    share * (mountainNoise * m_fMountainsNoise + m_fMountains),
					                1.0f);
				}
			}
			else
			{
				type = noise * m_fHillsNoise + m_fHills;
				if (height < m_fHillsBegin)
					type = std::max((height - m_fSandEnd) * hillsScale * type, m_fSand);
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
		const unsigned int content = GetCell(section->GetFlags(), shifts[i]);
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

APerlinNoise& ASimJPTerrain::GetNoiseTexture()
{
	return m_oNoiseTexture;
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

int ASimJPTerrain::GetFieldUIBlocksX()
{
	return static_cast<int>(GetHeightField()->GetFieldSizeX() >> s_uiTerrainUIShift);
}

int ASimJPTerrain::GetFieldUIBlocksZ()
{
	return static_cast<int>(GetHeightField()->GetFieldSizeZ() >> s_uiTerrainUIShift);
}

bool ASimJPTerrain::IsPositionValid(unsigned int x, unsigned int z) const
{
	return x / SECTION_SIZE < GetHeightField()->GetFieldSectionsX() &&
	       z / SECTION_SIZE < GetHeightField()->GetFieldSectionsZ();
}

void ASimJPTerrain::ConvertUISquareCoordsToPos(unsigned char cellX, unsigned char cellZ, int& x, int& z) const
{
	x = static_cast<int>(s_uiTerrainUIBlockSize / 2 + cellX * 8);
	z = static_cast<int>(s_uiTerrainUIBlockSize / 2 + cellZ * 8);
}

void ASimJPTerrain::ConvertPosToUISquareCoords(int x, int z, unsigned char& cellX, unsigned char& cellZ) const
{
	cellX = static_cast<unsigned char>(static_cast<unsigned int>(x) / 8);
	cellZ = static_cast<unsigned char>(static_cast<unsigned int>(z) / 8);
}

bool ASimJPTerrain::ClampPositionToTerrain(int& x, int& z) const
{
	const bool changedX = ClampCoordinate(x, GetHeightField()->GetFieldSizeX());
	return ClampCoordinate(z, GetHeightField()->GetFieldSizeZ()) || changedX;
}

bool ASimJPTerrain::ClampPositionToTerrain(TVector2& position) const
{
	const bool changedX = ClampCoordinate(position.x, GetHeightField()->GetFieldSizeX());
	return ClampCoordinate(position.y, GetHeightField()->GetFieldSizeZ()) || changedX;
}

bool ASimJPTerrain::ClampPositionToTerrain(TVector3& position) const
{
	const bool changedX = ClampCoordinate(position.x, GetHeightField()->GetFieldSizeX());
	return ClampCoordinate(position.z, GetHeightField()->GetFieldSizeZ()) || changedX;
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

float ASimJPTerrain::CalcTerrainIntersectDist(const TVector3& start, const TVector3& direction, float maxDistance) const
{
	float step = 10.0f;
	for (float distance = 0.0f; distance < maxDistance;)
	{
		const TVector3 position = start + direction * distance;
		const float height = GetHeightField()->GetHeight(static_cast<unsigned int>(Truncate(position.x)),
		                                                 static_cast<unsigned int>(Truncate(position.z)));
		if (-position.y < height) // go back and take smaller steps
		{
			distance = distance - step;
			step = step * 0.5f;
		}
		distance = distance + step;
		if (distance < maxDistance && step < 1.0f)
			return distance;
	}
	return -1.0f;
}

unsigned int ASimJPTerrain::GetFlags(unsigned int x, unsigned int z) const
{
	return GetSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE);
}

void ASimJPTerrain::SetFlags(unsigned int x, unsigned int z, unsigned int flags)
{
	SetSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE, flags);
	GetSection(x / SECTION_SIZE, z / SECTION_SIZE)->SetDirty(true);
}

void ASimJPTerrain::AddFlags(unsigned int x, unsigned int z, unsigned int flags)
{
	AddSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE, flags);
}

unsigned int ASimJPTerrain::GetUIFlags(unsigned int x, unsigned int z) const
{
	if (x >= GetHeightField()->GetFieldSizeX() || z >= GetHeightField()->GetFieldSizeZ())
		return 0;
	return GetCell(GetFlags(x, z), GetCellShift(x, z));
}

void ASimJPTerrain::SetUIFlags(unsigned int x, unsigned int z, unsigned int content)
{
	if (!IsPositionValid(x, z))
		return; // the original writes over other memory
	SetFlags(x, z, SetCell(GetFlags(x, z), GetCellShift(x, z), content));
}

void ASimJPTerrain::RefreshGrassFlags(unsigned int left, unsigned int, unsigned int right, unsigned int bottom)
{
	const THeightField& heights = *GetHeightField();
	const unsigned int lastX = std::min(right / SECTION_SIZE, heights.GetFieldSectionsX() - 1);
	const unsigned int lastZ = std::min(bottom / SECTION_SIZE, heights.GetFieldSectionsZ() - 1);
	// The original starts at `left` instead of `top` too. That changes what the player sees, so it stays.
	for (unsigned int sectionZ = left / SECTION_SIZE; sectionZ <= lastZ; ++sectionZ)
	{
		for (unsigned int sectionX = left / SECTION_SIZE; sectionX <= lastX; ++sectionX)
		{
			const unsigned int x = sectionX * SECTION_SIZE + SECTION_SIZE / 2;
			const unsigned int z = sectionZ * SECTION_SIZE + SECTION_SIZE / 2;
			const float strata = ComputeStrataPoint(x, z);
			const unsigned int flags = GetFlags(x, z);
			if (strata > 0.25f && strata < 0.6f)
				AddFlags(x, z, TerrainSectionGrass);
			else if ((flags & TerrainSectionGrass) != 0)
				SetFlags(x, z, flags & ~TerrainSectionGrass);
		}
	}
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

float ASimJPTerrain::ComputeStrataPoint(unsigned int x, unsigned int z)
{
	const THeightField& heights = *GetHeightField();
	if (x >= heights.GetFieldSizeX() || z >= heights.GetFieldSizeZ())
		return 0.0f;
	const float height = heights.GetHeight(x, z);
	const auto sectionX = static_cast<int>(x / SECTION_SIZE);
	const auto sectionZ = static_cast<int>(z / SECTION_SIZE);
	// As in the original, not the position in the section, so the noise is another than in ComputeStrataBuffer.
	const int offsetX = static_cast<int>(x) - sectionX;
	const int offsetZ = static_cast<int>(z) - sectionZ;
	const float noise =
	    static_cast<float>(m_oNoiseTexture.GetCurSectionTextureValue(sectionX, sectionZ, offsetX, offsetZ));
	if (height < m_fSeaFloorEnd)
		return m_fSeaFloorNoise * noise + m_fSeaFloor;
	if (!(height >= m_fSandEnd))
		return m_fSand;
	if (height > m_fMountainsBegin)
	{
		const float share = (height - m_fMountainsBegin) / m_fMountainRange;
		const float mountainNoise = static_cast<float>(
		    m_oNoiseTexture.GetCurSectionTextureValue(sectionX * 2, sectionZ * 2, offsetX * 2, offsetZ * 2));
		if (share < 1.0f)
			return std::min((1.0f - share) * (m_fHillsNoise * noise + m_fHills) + m_fMountains +
			                    mountainNoise * m_fMountainsNoise * share,
			                1.0f);
		return std::min(mountainNoise * m_fMountainsNoise + m_fMountains, 1.0f);
	}
	const float type = m_fHillsNoise * noise + m_fHills;
	return height < m_fHillsBegin ? std::max((1.0f - (m_fHillsBegin - height)) * type, m_fSand) : type;
}

float ASimJPTerrain::GetTerrainScore() const
{
	return GetTerrainScore(0, 0, GetHeightField()->GetFieldSizeX(), GetHeightField()->GetFieldSizeZ());
}

float ASimJPTerrain::GetTerrainScore(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const
{
	const THeightField& heights = *GetHeightField();
	float differences = 0.0f;
	for (unsigned int z = top; z < bottom; ++z)
	{
		for (unsigned int x = left; x < right; ++x)
		{
			const float height = heights.GetHeight(x, z);
			differences = std::fabs(height - heights.GetHeight(x + 1, z)) + differences;
			differences = std::fabs(height - heights.GetHeight(x, z + 1)) + differences;
		}
	}
	const float averageDifference = differences / static_cast<float>((bottom - top) * (right - left));

	float trees = 0.0f;
	const unsigned int firstX = left / SECTION_SIZE;
	const unsigned int firstZ = top / SECTION_SIZE;
	const unsigned int endX = right / SECTION_SIZE;
	const unsigned int endZ = bottom / SECTION_SIZE;
	for (unsigned int z = firstZ; z < endZ; ++z)
	{
		for (unsigned int x = firstX; x < endX; ++x)
		{
			const unsigned int flags = GetSectionFlags(x, z);
			for (const unsigned int shift : {s_uiTLUIShift, s_uiTRUIShift, s_uiBLUIShift, s_uiBRUIShift})
			{
				if (IsUIFlagATree(GetCell(flags, shift)))
					trees = trees + 0.25f;
			}
		}
	}
	const float treeShare = (1.0f / static_cast<float>((endZ - firstZ) * (endX - firstX))) * trees;
	const float score = ((averageDifference + averageDifference) + (treeShare + treeShare)) * 0.5f;
	return score < 1.0f ? score : 1.0f;
}

bool ASimJPTerrain::IsLand(unsigned int x, unsigned int z) const
{
	return GetHeightField()->GetHeight(x, z) > 0.0f;
}

bool ASimJPTerrain::IsCoast(unsigned int x, unsigned int z) const
{
	// The width is used for z too, as in the original; the game's fields are square.
	const unsigned int last = GetHeightField()->GetFieldSizeX() - 1;
	return IsLand(x, z) && ((z > 0 && !IsLand(x, z - 1)) || (x < last && !IsLand(x + 1, z)) ||
	                        (z < last && !IsLand(x, z + 1)) || (x > 0 && !IsLand(x - 1, z)));
}

bool ASimJPTerrain::IsGrass(unsigned int x, unsigned int z) const
{
	if (x >= GetHeightField()->GetFieldSizeX() || z >= GetHeightField()->GetFieldSizeZ())
		return false;
	const unsigned int flags = GetFlags(x, z);
	const unsigned int content = GetCell(flags, GetCellShift(x, z));
	return (flags & TerrainSectionGrass) != 0 && !IsBuildingOrFenceFlag(content) && content != s_uiRoad &&
	       content != s_uiWater;
}

bool ASimJPTerrain::IsWater(unsigned int x, unsigned int z) const
{
	return GetUIFlags(x, z) == s_uiWater;
}

bool ASimJPTerrain::IsRoad(unsigned int x, unsigned int z) const
{
	return GetUIFlags(x, z) == s_uiRoad;
}

bool ASimJPTerrain::IsFence(unsigned int x, unsigned int z) const
{
	return GetUIFlags(x, z) == s_uiFence;
}

bool ASimJPTerrain::IsTree(unsigned int x, unsigned int z) const
{
	return IsUIFlagATree(GetUIFlags(x, z));
}

bool ASimJPTerrain::IsSafariPoint(unsigned int x, unsigned int z) const
{
	return GetUIFlags(x, z) == s_uiSafariPoint;
}

bool ASimJPTerrain::IsBuilding(unsigned int x, unsigned int z) const
{
	return IsUIFlagABuilding(GetUIFlags(x, z));
}

bool ASimJPTerrain::IsObstructedBuilding(unsigned int x, unsigned int z) const
{
	return IsUIFlagAObstructedBuilding(GetUIFlags(x, z));
}

bool ASimJPTerrain::IsObstructed(unsigned int x, unsigned int z) const
{
	const unsigned int content = GetUIFlags(x, z);
	return content != 0 && !IsUIFlagATree(content);
}

bool ASimJPTerrain::IsRoadInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) const
{
	return IsInRegion(left, top, right, bottom, s_uiRoad);
}

bool ASimJPTerrain::IsRoadInRegionFast(unsigned int left, unsigned int top, unsigned int right,
                                       unsigned int bottom) const
{
	return IsInRegionFast(left, top, right, bottom, s_uiRoad4Mask, s_uiRoad);
}

bool ASimJPTerrain::IsBuildingInRegion(unsigned int left, unsigned int top, unsigned int right,
                                       unsigned int bottom) const
{
	return AnyInRegion(*this, left, top, right, bottom, &IsBuildingOrFenceFlag);
}

bool ASimJPTerrain::IsObstructedInRegion(unsigned int left, unsigned int top, unsigned int right,
                                         unsigned int bottom) const
{
	return AnyInRegion(*this, left, top, right, bottom, &IsUIFlagAObstructedBuilding);
}

bool ASimJPTerrain::IsInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                               unsigned int content) const
{
	return AnyInRegion(*this, left, top, right, bottom, [content](unsigned int cell) { return cell == content; });
}

bool ASimJPTerrain::IsInRegionFast(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                   unsigned int mask, unsigned int content) const
{
	if (right - left < 32 || bottom - top < 32)
		return IsInRegion(left, top, right, bottom, content);
	// Whole sections, with some errors of the original: anything with one of the bits counts, and which cells are in
	// the region is found from the wrong bit of `left` and `top` alone.
	const bool evenX = (left >> 7 & 1) == 0;
	const bool evenZ = (top >> 7 & 1) == 0;
	const unsigned int firstX = left / SECTION_SIZE;
	const unsigned int firstZ = top / SECTION_SIZE;
	const unsigned int lastX = right / SECTION_SIZE;
	const unsigned int lastZ = bottom / SECTION_SIZE;
	for (unsigned int x = firstX; x <= lastX; ++x)
	{
		const bool withLeft = evenX || x != firstX;
		const bool withRight = !evenX || x != lastX;
		for (unsigned int z = firstZ; z <= lastZ; ++z)
		{
			const unsigned int flags = GetSectionFlags(x, z);
			if ((flags & mask) == 0)
				continue;
			const bool withBottom = evenZ || z != firstZ;
			const bool withTop = !evenZ || z != lastZ;
			if (x != firstX && x != lastX && z != firstZ && z != lastZ)
				return true;
			const auto hasContent = [&](unsigned int shift) { return (GetCell(flags, shift) & content) != 0; };
			if ((withTop && ((withLeft && hasContent(s_uiTLUIShift)) || (withRight && hasContent(s_uiTRUIShift)))) ||
			    (withBottom && ((withLeft && hasContent(s_uiBLUIShift)) || (withRight && hasContent(s_uiBRUIShift)))))
				return true;
		}
	}
	return false;
}

bool ASimJPTerrain::IsLineObstructed(unsigned int startX, unsigned int startZ, unsigned int endX, unsigned int endZ,
                                     float* visibility, bool skipFirst, bool skipLast) const
{
	const int cellSize = static_cast<int>(s_uiTerrainUIBlockSize);
	const int distanceX = std::abs(static_cast<int>(endX - startX));
	const int distanceZ = std::abs(static_cast<int>(endZ - startZ));
	const int stepX = startX < endX ? cellSize : -cellSize;
	const int stepZ = startZ < endZ ? cellSize : -cellSize;
	const bool alongZ = distanceX < distanceZ;
	const int length = std::max(distanceX, distanceZ);
	const int width = std::min(distanceX, distanceZ);
	const int steps = length / cellSize;
	const int last = skipLast ? steps : steps + 1;

	// Cell by cell in the longer direction, and in the other one when it is time (Bresenham's algorithm).
	unsigned int x = startX;
	unsigned int z = startZ;
	int error = length / 2;
	const auto advance = [&]()
	{
		error += width;
		if (error >= length)
		{
			error -= length;
			x += static_cast<unsigned int>(alongZ ? stepX : 0);
			z += static_cast<unsigned int>(alongZ ? 0 : stepZ);
		}
		x += static_cast<unsigned int>(alongZ ? 0 : stepX);
		z += static_cast<unsigned int>(alongZ ? stepZ : 0);
	};
	int buildings = 0;
	int water = 0;
	int trees = 0;
	if (skipFirst)
		advance();
	for (int i = skipFirst ? 1 : 0; i <= last; ++i)
	{
		const unsigned int content = GetUIFlags(x, z);
		if (IsUIFlagAObstructedBuilding(content))
			++buildings;
		else if (IsUIFlagWater(content))
			++water;
		else if (IsUIFlagATree(content))
			++trees;
		advance();
	}

	if (visibility != nullptr)
	{
		*visibility = buildings > 0 ? 0.0f : 1.0f;
		if (trees > 1)
		{
			const float behindTrees = (static_cast<float>(trees) / static_cast<float>(last)) * -0.5f + 0.75f;
			*visibility = std::min(*visibility, behindTrees);
		}
	}
	return water > 0 || buildings > 0;
}

void ASimJPTerrain::PlaceBuilding(unsigned int x, unsigned int z)
{
	SetUIFlags(x, z, s_uiBuilding);
}

void ASimJPTerrain::PlaceRoad(unsigned int x, unsigned int z)
{
	SetUIFlags(x, z, s_uiRoad);
}

void ASimJPTerrain::PlaceSafariPoint(unsigned int x, unsigned int z)
{
	SetUIFlags(x, z, s_uiSafariPoint);
}

void ASimJPTerrain::PlaceRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                unsigned int content, bool redraw)
{
	for (unsigned int z = std::min(top, bottom); z < std::max(top, bottom); z += s_uiTerrainUIBlockSize)
	{
		for (unsigned int x = std::min(left, right); x < std::max(left, right); x += s_uiTerrainUIBlockSize)
		{
			if (!IsPositionValid(x, z))
				continue; // the original writes over other memory
			const unsigned int flags = SetCell(GetFlags(x, z), GetCellShift(x, z), content);
			if (redraw)
				SetFlags(x, z, flags);
			else
				SetSectionFlags(x / SECTION_SIZE, z / SECTION_SIZE, flags);
		}
	}
}

void ASimJPTerrain::PlaceBuildingRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                        ATerrainFootprintObstructionData& footprint)
{
	const unsigned int size = s_uiTerrainUIBlockSize;
	const unsigned int firstX = left / size;
	const unsigned int firstZ = top / size;
	ForEachCellMiddle(left, top, right, bottom,
	                  [&](unsigned int x, unsigned int z)
	                  {
		                  const unsigned int column = (x / size - firstX) * 2;
		                  const unsigned int row = (z / size - firstZ) * 2;
		                  const auto& obstructed = footprint.m_aucObstructed;
		                  if (row + 1 >= std::size(obstructed[0]) || column + 1 >= std::size(obstructed))
			                  return; // the original reads on
		                  const int quarters = obstructed[column][row] + obstructed[column + 1][row] +
		                                       obstructed[column][row + 1] + obstructed[column + 1][row + 1];
		                  SetUIFlags(x, z,
		                             quarters == 0   ? s_uiFreeBuilding
		                             : quarters >= 4 ? s_uiBuilding
		                                             : s_uiPartialObstructedBuilding);
	                  });
}

void ASimJPTerrain::PlaceBuildingRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                        bool replaceFences)
{
	if (replaceFences)
		PlaceRegion(left, top, right, bottom, s_uiBuilding, true);
	else
		PlaceBuildingOverFence(left, top, right, bottom);
}

void ASimJPTerrain::PlaceBuildingRegionFreeHigh(unsigned int left, unsigned int top, unsigned int right,
                                                unsigned int bottom, int shape)
{
	unsigned int content = shape == 1 ? s_uiFreeBuildingHighRectBL : shape == 2 ? s_uiFreeBuildingHighPlusBL : 0;
	ForEachCellMiddle(left, top, right, bottom, [&](unsigned int x, unsigned int z) { SetUIFlags(x, z, content++); });
}

void ASimJPTerrain::PlaceBuildingOverFence(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	ForEachCellMiddle(left, top, right, bottom,
	                  [&](unsigned int x, unsigned int z)
	                  {
		                  if (!IsFence(x, z))
			                  SetUIFlags(x, z, s_uiBuilding);
	                  });
}

void ASimJPTerrain::PlaceTreeRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                    bool paleo)
{
	PlaceRegion(left, top, right, bottom, paleo ? s_uiPaleoTree : s_uiModernTree, false);
}

void ASimJPTerrain::ClearRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	PlaceRegion(left, top, right, bottom, 0, true);
}

void ASimJPTerrain::ClearRegionLeaveFence(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	ForEachCellMiddle(left, top, right, bottom,
	                  [&](unsigned int x, unsigned int z)
	                  {
		                  if (!IsFence(x, z))
			                  SetUIFlags(x, z, 0);
	                  });
}

void ASimJPTerrain::ClearTreesInRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	ForEachCellMiddle(left, top, right, bottom,
	                  [&](unsigned int x, unsigned int z)
	                  {
		                  if (IsTree(x, z))
			                  SetUIFlags(x, z, 0);
	                  });
}

unsigned int ASimJPTerrain::GetTLUIFromFlags(unsigned int flags)
{
	return GetCell(flags, s_uiTLUIShift);
}

unsigned int ASimJPTerrain::GetTRUIFromFlags(unsigned int flags)
{
	return GetCell(flags, s_uiTRUIShift);
}

unsigned int ASimJPTerrain::GetBLUIFromFlags(unsigned int flags)
{
	return GetCell(flags, s_uiBLUIShift);
}

unsigned int ASimJPTerrain::GetBRUIFromFlags(unsigned int flags)
{
	return GetCell(flags, s_uiBRUIShift);
}

bool ASimJPTerrain::IsBuildingFlag(unsigned int content)
{
	return content == s_uiBuilding || content == s_uiFreeBuilding || content >= s_uiFreeBuildingHighRectBL;
}

bool ASimJPTerrain::IsBuildingOrFenceFlag(unsigned int content)
{
	return IsBuildingFlag(content) || content == s_uiFence;
}

bool ASimJPTerrain::IsFreeBuildingFlag(unsigned int content)
{
	return content == s_uiFreeBuilding ||
	       (content >= s_uiFreeBuildingHighRectBL && content <= s_uiFreeBuildingHighPlusTR);
}

bool ASimJPTerrain::IsUIFlagABuilding(unsigned int content)
{
	return IsBuildingOrFenceFlag(content);
}

bool ASimJPTerrain::IsUIFlagAObstructedBuilding(unsigned int content)
{
	return content == s_uiBuilding || content == s_uiFence || content == s_uiPartialObstructedBuilding;
}

bool ASimJPTerrain::IsUIFlagAPartiallyObstructedBuilding(unsigned int content)
{
	return content == s_uiPartialObstructedBuilding;
}

bool ASimJPTerrain::IsUIFlagATree(unsigned int content)
{
	return content == s_uiPaleoTree || content == s_uiModernTree;
}

bool ASimJPTerrain::IsUIFlagRoad(unsigned int content)
{
	return content == s_uiRoad;
}

bool ASimJPTerrain::IsUIFlagWater(unsigned int content)
{
	return content == s_uiWater;
}

bool ASimJPTerrain::IsOnLand(float height)
{
	return height > 0.0f;
}

bool ASimJPTerrain::IsUnderWater(float height)
{
	return height < 0.0f;
}

bool ASimJPTerrain::IsCloseToWater(float height)
{
	return height > -1.0f && height <= 1.0f;
}

bool ASimJPTerrain::IsBetweenDeepWaterAndHills(float height)
{
	return height > m_fSeaFloorEnd && height < m_fSandEnd;
}

bool ASimJPTerrain::IsHillsHeight(float height, float hills, float mountains)
{
	return height >= hills && height < 0.1f + mountains;
}

bool ASimJPTerrain::IsEdgeOfHills(float height, float hills, float range)
{
	return height > hills - range && height <= range + hills;
}

bool ASimJPTerrain::IsMountainHeight(float height, float mountains)
{
	return height >= mountains;
}

bool ASimJPTerrain::IsEdgeOfMountain(float height, float mountains, float range)
{
	return height > mountains - range && height <= range + mountains;
}

bool ASimJPTerrain::IsSteep(float slope, float limit)
{
	return slope > limit;
}
