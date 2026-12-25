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
	m_fDeepWaterEnd = 0.0f;
	m_fDeepWaterScale = 0.000431f;
	m_fHillStartingHeight = 0.3f;
	m_fBeach = 0.06f;
	m_fEndWaterBlend = 0.68f;
	m_fHillScale = 0.000733f;
	m_fHillTranslate = 0.115f;
	m_fMountainStartingHeight = 27.5f;
	m_fPureMountainHeight = 32.5f;
	m_fMountainScale = 0.0003921569f;
	m_fMountainTranslate = 0.26f;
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
	const float mountainScale = 1.0f / m_fPureMountainHeight;
	const unsigned char* texture = GetNoiseTexture().GetSectionTexture(sectionX, sectionZ);
	for (unsigned int z = 0; z < SIZE; ++z)
	{
		const float* row = GetHeightCache() + GetHeightCacheWidth() * (z + 1);
		for (unsigned int x = 0; x < SIZE; ++x)
		{
			const float height = row[x]; // the original is one column off here
			const float noise = static_cast<float>(texture[z * SIZE + x]);
			float type;
			if (height < m_fDeepWaterEnd)
			{
				type = noise * m_fDeepWaterScale + m_fDeepWaterTranslate;
			}
			else if (height < m_fHillStartingHeight)
			{
				type = m_fBeach;
			}
			else if (height > m_fMountainStartingHeight)
			{
				TMath::Clip(m_fMountainScale, 0.0f, 1.0f);
				TMath::Clip(m_fMountainTranslate, 0.0f, 1.0f);
				const float share = (height - m_fMountainStartingHeight) * mountainScale;
				const float mountainNoise = static_cast<float>(GetNoiseTexture().GetCurSectionTextureValue(
				    static_cast<int>(sectionX * 2), static_cast<int>(sectionZ * 2), static_cast<int>(x * 2),
				    static_cast<int>(z * 2)));
				type = mountainNoise * m_fMountainScale + m_fMountainTranslate;
				if (share < 1.0f)
					type = (noise * m_fHillScale + m_fHillTranslate) * (1.0f - share) + type * share;
			}
			else
			{
				TMath::Clip(m_fHillScale, 0.0f, 1.0f);
				TMath::Clip(m_fHillTranslate, 0.0f, 1.0f);
				type = noise * m_fHillScale + m_fHillTranslate;
				m_fEndWaterBlend = 1.0f;
				if (height < m_fEndWaterBlend)
					type = std::max(height * type, m_fBeach);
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
