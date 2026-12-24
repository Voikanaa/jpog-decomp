#include "simjpterrain/ASimJPPrevTerrain.h"

#include "simjpterrain/HeightGrid.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>

using jpog::simjpterrain::Truncate;
using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ASimJPPrevTerrain, ASimJPTerrain)

ASimJPPrevTerrain::ASimJPPrevTerrain()
{
	m_fSeaFloorEnd = 0.0f;
	m_fSeaFloorNoise = 0.000431f;
	m_fSandEnd = 0.3f;
	m_fSand = 0.06f;
	m_fHillsBegin = 0.68f;
	m_fHillsNoise = 0.000733f;
	m_fHills = 0.115f;
	m_fMountainsBegin = 27.5f;
	m_fMountainRange = 32.5f;
	m_fMountainsNoise = 0.0003921569f;
	m_fMountains = 0.26f;
}

ASimJPPrevTerrain::~ASimJPPrevTerrain()
{
}

void ASimJPPrevTerrain::Create(unsigned int sectionsX, unsigned int sectionsZ, Toshi::TRenderInterface* renderer,
                               const char* name)
{
	ASimJPTerrain::Create(sectionsX, sectionsZ, renderer, name);
	LoadTerrainTextures();
}

void ASimJPPrevTerrain::ComputeStrataBuffer(Toshi::TStrataFieldBuffer& buffer, unsigned int sectionX,
                                            unsigned int sectionZ, unsigned int, unsigned int)
{
	constexpr unsigned int SIZE = Toshi::TStrataFieldBuffer::SIZE;
	CacheSectionHeights(sectionX, sectionZ);
	const float mountainScale = 1.0f / m_fMountainRange;
	const unsigned char* texture = GetNoiseTexture().GetSectionTexture(sectionX, sectionZ);
	for (unsigned int z = 0; z < SIZE; ++z)
	{
		const float* row = GetHeightCache() + GetHeightCacheWidth() * (z + 1);
		for (unsigned int x = 0; x < SIZE; ++x)
		{
			const float height = row[x]; // the original is one column off here
			const float noise = static_cast<float>(texture[z * SIZE + x]);
			float type;
			if (height < m_fSeaFloorEnd)
			{
				type = noise * m_fSeaFloorNoise + m_fSeaFloor;
			}
			else if (height < m_fSandEnd)
			{
				type = m_fSand;
			}
			else if (height > m_fMountainsBegin)
			{
				TMath::Clip(m_fMountainsNoise, 0.0f, 1.0f);
				TMath::Clip(m_fMountains, 0.0f, 1.0f);
				const float share = (height - m_fMountainsBegin) * mountainScale;
				const float mountainNoise = static_cast<float>(GetNoiseTexture().GetCurSectionTextureValue(
				    static_cast<int>(sectionX * 2), static_cast<int>(sectionZ * 2), static_cast<int>(x * 2),
				    static_cast<int>(z * 2)));
				type = mountainNoise * m_fMountainsNoise + m_fMountains;
				if (share < 1.0f)
					type = (noise * m_fHillsNoise + m_fHills) * (1.0f - share) + type * share;
			}
			else
			{
				TMath::Clip(m_fHillsNoise, 0.0f, 1.0f);
				TMath::Clip(m_fHills, 0.0f, 1.0f);
				type = noise * m_fHillsNoise + m_fHills;
				m_fHillsBegin = 1.0f;
				if (height < m_fHillsBegin)
					type = std::max(height * type, m_fSand);
			}
			TMath::Clip(type, 0.0f, 1.0f);
			buffer.m_aui8Strata[z * SIZE + x] = static_cast<unsigned char>(std::min(Truncate(type * 255.0f), 253));
		}
	}
}

void ASimJPPrevTerrain::ComputeShadowBuffer(Toshi::TShadowFieldBuffer& buffer, unsigned int sectionX,
                                            unsigned int sectionZ, unsigned int, unsigned int unused)
{
	ASimJPTerrain::ComputeShadowBuffer(buffer, sectionX, sectionZ, 0, unused); // always all of it
}

unsigned int ASimJPPrevTerrain::ComputeGrassMask(Toshi::TTerrainSection*)
{
	return 0;
}
