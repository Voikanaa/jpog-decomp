#include "simjpterrain/ASimJPHeightField.h"

#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "simjpterrain/HeightGrid.h"
#include "simjpterrain/Slope.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

using jpog::simjpterrain::Slope;
using jpog::simjpterrain::Truncate;
using Toshi::TClass;
using Toshi::THeightField;
using Toshi::THeightFieldBuffer;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TTerrainSection;
using Toshi::TVector2;

namespace
{

constexpr unsigned int SECTION_SIZE = Toshi::THeightFieldBuffer::SIZE;

void InitializeNoise(APerlinNoise& noise, float lacunarity, float roughness, unsigned int sizeX, unsigned int sizeZ)
{
	noise.InitializePerlinNoise(1, lacunarity, roughness, 0.0f, 0.0f, static_cast<float>(sizeX) * 0.0005f,
	                            static_cast<float>(sizeZ) * 0.0005f, 2000.0f, 2000.0f);
}

// Changes heights in whole sections: calls `change(x, z, height)` for all from `left`, `top` to before `right`,
// `bottom`. The sections of `right` and `bottom` are drawn again too.
template <class Change>
void ChangeHeights(ASimJPTerrain& terrain, unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                   const Change& change)
{
	const THeightField& field = *terrain.GetHeightField();
	// The original doesn't check for the edge of the field.
	const unsigned int endX = std::min(right / SECTION_SIZE + 1, field.GetFieldSectionsX());
	const unsigned int endZ = std::min(bottom / SECTION_SIZE + 1, field.GetFieldSectionsZ());
	for (unsigned int sectionZ = top / SECTION_SIZE; sectionZ < endZ; ++sectionZ)
	{
		for (unsigned int sectionX = left / SECTION_SIZE; sectionX < endX; ++sectionX)
		{
			THeightFieldBuffer* buffer = terrain.LockBuffer(sectionX, sectionZ);
			terrain.GetSection(sectionX, sectionZ)->SetDirty(true);
			const unsigned int startX = sectionX * SECTION_SIZE;
			const unsigned int startZ = sectionZ * SECTION_SIZE;
			for (unsigned int z = std::max(top, startZ); z < std::min(bottom, startZ + SECTION_SIZE); ++z)
			{
				for (unsigned int x = std::max(left, startX); x < std::min(right, startX + SECTION_SIZE); ++x)
					change(x, z, buffer->m_afHeights[(z - startZ) * SECTION_SIZE + (x - startX)]);
			}
			terrain.UnlockBuffer(buffer);
		}
	}
}

// Calls `action(x, z)` for all positions from `left`, `top` to before `right`, `bottom`, section by section.
template <class Action> void ForEachPosition(int left, int top, int right, int bottom, const Action& action)
{
	constexpr int SIZE = static_cast<int>(SECTION_SIZE);
	for (int startX = left - left % SIZE; startX < right; startX += SIZE)
	{
		for (int startZ = top - top % SIZE; startZ < bottom; startZ += SIZE)
		{
			for (int z = std::max(top, startZ); z < std::min(bottom, startZ + SIZE); ++z)
			{
				for (int x = std::max(left, startX); x < std::min(right, startX + SIZE); ++x)
					action(static_cast<unsigned int>(x), static_cast<unsigned int>(z));
			}
		}
	}
}

// Blends a height at some distance from levelled ground. Returns how much it was changed (0 to 1), 0 beyond the slope.
float ApplySlope(const Slope& slope, float distance, float& height)
{
	const float share = slope.GetShare(distance, height);
	if (!(share > 0.0f))
		return 0.0f;
	const float gain = TMath::Gain(0.75f, share);
	height = slope.Change(height, gain);
	return gain;
}

// Unevenness from the terrain's noise texture.
struct Noise
{
	ASimJPTerrain& m_oTerrain;
	float m_fMagnitude;

	float GetTexel(unsigned int x, unsigned int z) const
	{
		return static_cast<float>(m_oTerrain.GetNoiseTexture().GetCurSectionTextureValue(
		    static_cast<int>(x / 4), static_cast<int>(z / 4), static_cast<int>(x % 4 * 4),
		    static_cast<int>(z % 4 * 4)));
	}
	// `height` plus or minus the magnitude.
	float AddTo(float height, unsigned int x, unsigned int z) const
	{
		return GetTexel(x, z) * (1.0f / 127.5f * m_fMagnitude) + (height - m_fMagnitude);
	}
	// On a slope, twice the magnitude at most.
	float AddToSlope(float height, float gain, unsigned int x, unsigned int z) const
	{
		const float scale = 1.0f / 127.5f * m_fMagnitude;
		return (GetTexel(x, z) * (scale + scale) - (m_fMagnitude + m_fMagnitude)) * std::min(gain, 0.5f) + height;
	}
};

// What a kind of terrain made by CreateTerrain looks like.
struct TerrainShape
{
	float m_fNoiseShare; // of the height
	float m_fBaseShare;
	float m_fLacunarity;
};

constexpr TerrainShape TERRAIN_SHAPES[] = {
    {0.2f, 0.8f, 60.4f},
    {0.2f, 0.8f, 50.4f},
    {0.1f, 0.9f, 70.4f},
    {0.75f, 1.0f - 0.75f, 200.4f},
};

constexpr float SHALLOW_WATER_HEIGHT = -1.0f;
constexpr float LAKE_EDGE_HEIGHT = -1.2f;
constexpr float LAKE_FLOOR_HEIGHT = -12.0f;

// Where a position is in new terrain, along one side: how much of the terrain's height it gets.
struct Blend
{
	float m_fShare = 1.0f;
	bool m_bSlope = false;
	bool m_bAtStart = false; // on the slope of the lower edge; keeps its value on flat ground

	void Update(unsigned int position, unsigned int first, unsigned int slopeEnd, unsigned int slopeStart,
	            unsigned int last, bool useReciprocals)
	{
		const float fromStart = static_cast<float>(position - first);
		const float startSize = static_cast<float>(slopeEnd - first);
		m_bSlope = true;
		if (slopeStart < position)
		{
			const float fromSlope = static_cast<float>(position - slopeStart);
			const float endSize = static_cast<float>(last - slopeStart);
			m_bAtStart = false;
			m_fShare = useReciprocals ? (-1.0f / endSize) * fromSlope + 1.0f : 1.0f - fromSlope / endSize;
			if (position < slopeEnd)
			{
				const float share = useReciprocals ? (1.0f / startSize) * fromStart : fromStart / startSize;
				if (share < m_fShare)
				{
					m_bAtStart = true;
					m_fShare = share;
				}
			}
		}
		else if (position < slopeEnd)
		{
			m_bAtStart = true;
			m_fShare = useReciprocals ? fromStart * (1.0f / startSize) : fromStart / startSize;
		}
		else
		{
			m_bSlope = false;
			m_fShare = 1.0f;
		}
	}

	// How far on the slopes a position is.
	static float GetDistance(unsigned int position, unsigned int slopeEnd, unsigned int slopeStart)
	{
		const float distance = slopeStart < position ? static_cast<float>(position - slopeStart) : 0.0f;
		return position < slopeEnd ? std::max(distance, static_cast<float>(slopeEnd - position)) : distance;
	}
};

} // namespace

JPOG_DEFINE_CLASS(ASimJPHeightField, THeightField)

float ASimJPHeightField::sm_fDeformNoiseMag = 3.5f;
const float ASimJPHeightField::sm_fMaxHeight = 30.0f;
const float ASimJPHeightField::sm_fMinHeight = -7.0f;
const float ASimJPHeightField::sm_fDefaultDeformRatio = 3.1f;
const TVector2 ASimJPHeightField::m_avDir[NUM_DIRECTIONS] = {
    TVector2(0.0f, 1.0f),  TVector2(-1.0f, 1.0f), TVector2(-1.0f, 0.0f), TVector2(-1.0f, -1.0f),
    TVector2(0.0f, -1.0f), TVector2(1.0f, -1.0f), TVector2(1.0f, 0.0f),  TVector2(1.0f, 1.0f),
};

// The original leaves the members about locked sections and the blended area undefined.
ASimJPHeightField::ASimJPHeightField()
    : m_pTerrain(nullptr), m_iFirstSectionX(-1), m_iFirstSectionZ(-1), m_iCurrentSectionX(-1), m_iCurrentSectionZ(-1),
      m_apBuffers{}, m_aucEdges{}, m_iNumUnlocked(0), m_pCurrentBuffer(nullptr), m_pCurrentEdges(nullptr),
      m_iDeformMinX(0), m_iDeformMinZ(0), m_iDeformMaxX(0), m_iDeformMaxZ(0), m_pKernel(nullptr), m_uiBlendLeft(0),
      m_uiBlendTop(0), m_uiBlendRight(0), m_uiBlendBottom(0), m_ausBlendXStart{}, m_ausBlendZStart{}, m_ausBlendXEnd{},
      m_ausBlendZEnd{}
{
	for (auto& column : m_aoSections)
	{
		for (TVector2& section : column)
			section.Set(-1.0f, -1.0f);
	}
	InitializeNoise(m_oNoise, 260.0f, 0.3f, GetFieldSectionsX() * SECTION_SIZE, GetFieldSectionsZ() * SECTION_SIZE);
}

ASimJPHeightField::~ASimJPHeightField()
{
}

void ASimJPHeightField::SetKernel(Toshi::TKernelInterface* kernel)
{
	m_pKernel = kernel;
}

Toshi::TKernelInterface* ASimJPHeightField::GetKernel()
{
	return m_pKernel;
}

int ASimJPHeightField::GetDeformMinX()
{
	return m_iDeformMinX;
}

int ASimJPHeightField::GetDeformMinZ()
{
	return m_iDeformMinZ;
}

int ASimJPHeightField::GetDeformMaxX()
{
	return m_iDeformMaxX;
}

int ASimJPHeightField::GetDeformMaxZ()
{
	return m_iDeformMaxZ;
}

unsigned short ASimJPHeightField::GetBlendXStart(unsigned int z)
{
	return m_ausBlendXStart[z - m_uiBlendTop];
}

unsigned short ASimJPHeightField::GetBlendXEnd(unsigned int z)
{
	return m_ausBlendXEnd[z - m_uiBlendTop];
}

unsigned short ASimJPHeightField::GetBlendZStart(unsigned int x)
{
	return m_ausBlendZStart[x - m_uiBlendLeft];
}

unsigned short ASimJPHeightField::GetBlendZEnd(unsigned int x)
{
	return m_ausBlendZEnd[x - m_uiBlendLeft];
}

void ASimJPHeightField::GenerateIslaNublar()
{
	ASimJPHeightFieldGeneration heights(static_cast<int>(GetFieldSizeX()), static_cast<int>(GetFieldSizeZ()));
	heights.SetKernel(m_pKernel);
	heights.LoadFullQuality("Data\\Terrain\\islanub.hm");
	CopyHeightField(heights);
}

void ASimJPHeightField::GenerateCustomHeightField(unsigned int seed, float beachHeight, float falloff, float roundness,
                                                  float hillHeight, int mountains, int maxMountainSize,
                                                  int mountainHeight, int rivers, int maxBranches, float minFreeLand,
                                                  float maxFreeLand, float waterHeight)
{
	ASimJPHeightFieldGeneration heights(static_cast<int>(GetFieldSizeX()), static_cast<int>(GetFieldSizeZ()));
	heights.SetKernel(m_pKernel);
	heights.EnableScratchPad();
	heights.CreateEntireIsland(seed, beachHeight, falloff, roundness, hillHeight, mountains, maxMountainSize,
	                           mountainHeight, rivers, maxBranches, minFreeLand, maxFreeLand, waterHeight);
	CopyHeightField(heights);
}

void ASimJPHeightField::Copy(ASimJPHeightFieldGeneration* heights)
{
	CopyHeightField(*heights);
}

void ASimJPHeightField::CopyHeightField(ASimJPHeightFieldGeneration& heights)
{
	ChangeHeights(*m_pTerrain, 0, 0, GetFieldSizeX(), GetFieldSizeZ(),
	              [&](unsigned int x, unsigned int z, float& height)
	              {
		              height = heights.GetData(std::min(static_cast<int>(x), heights.GetWidth() - 1),
		                                       std::min(static_cast<int>(z), heights.GetHeight() - 1));
	              });
}

void ASimJPHeightField::LevelCircleRegion(const TVector2& center, float radiusZ, float radiusX, float height,
                                          float slope, float noiseMagnitude)
{
	const float target = std::max(std::min(height, sm_fMaxHeight), sm_fMinHeight);
	const float radiusXSquared = radiusX * radiusX;
	const float innerSquared = std::min(radiusXSquared, radiusZ * radiusZ);
	const float ratioSquared = (radiusX / radiusZ) * (radiusX / radiusZ);
	const float maxDistance = 37.0f * slope;
	const float outerRadius = maxDistance + std::max(radiusX, radiusZ);
	const float outerSquared = outerRadius * outerRadius;
	const float range = std::max(sm_fMaxHeight - target, target - sm_fMinHeight) * slope;
	const int left = std::max(Truncate((center.x - radiusX) - range), 0);
	const int top = std::max(Truncate((center.y - radiusZ) - range), 0);
	const int right = std::min(Truncate((center.x + radiusX) + range), static_cast<int>(GetFieldSizeX()));
	const int bottom = std::min(Truncate((center.y + radiusZ) + range), static_cast<int>(GetFieldSizeZ()));
	const Slope surroundings = {target, slope};
	const Noise noise = {*m_pTerrain, noiseMagnitude};
	const bool uneven = noiseMagnitude > 0.0f;

	LockMultipleBuffers();
	ForEachPosition(
	    left, top, right, bottom,
	    [&](unsigned int x, unsigned int z)
	    {
		    TVector2 offset(static_cast<float>(x), static_cast<float>(z));
		    offset.Subtract(center);
		    const float distanceSquared = offset.MagnitudeSq();
		    offset.Multiply(offset);
		    // Where the ellipse ends in this direction.
		    const float edgeSquared = distanceSquared < innerSquared ? innerSquared
		                                                             : ((offset.x + offset.y) * radiusXSquared) /
		                                                                   (offset.y * ratioSquared + offset.x);
		    if (distanceSquared < innerSquared || !(distanceSquared > edgeSquared))
		    {
			    MultipleBuffersSetData(x, z, uneven ? noise.AddTo(target, x, z) : target);
			    return;
		    }
		    const float distance = std::sqrt(distanceSquared) - std::sqrt(edgeSquared);
		    if (distanceSquared > outerSquared || distance > maxDistance)
			    return;
		    const float oldHeight = MultipleBuffersGetData(x, z);
		    float newHeight = oldHeight;
		    const float gain = ApplySlope(surroundings, distance, newHeight);
		    if (!((oldHeight < newHeight && newHeight <= target) || (newHeight < oldHeight && target <= newHeight)))
			    return;
		    MultipleBuffersSetData(x, z, uneven ? noise.AddToSlope(newHeight, gain, x, z) : newHeight);
	    });
	UnLockMultipleBuffers();
}

void ASimJPHeightField::LevelSquareRegion(const TVector2& center, unsigned int width, unsigned int depth, float height,
                                          float slope, float noiseMagnitude)
{
	const float target = std::max(std::min(height, sm_fMaxHeight), sm_fMinHeight);
	const int halfWidth = static_cast<int>(width / 2);
	const int halfDepth = static_cast<int>(depth / 2);
	const int centerX = Truncate(center.x);
	const int centerZ = Truncate(center.y);
	const int innerLeft = std::max(centerX - halfWidth, 0);
	const int innerTop = std::max(centerZ - halfDepth, 0);
	const int innerRight = std::min(centerX + halfWidth, static_cast<int>(GetFieldSizeX()) - 1);
	const int innerBottom = std::min(centerZ + halfDepth, static_cast<int>(GetFieldSizeZ()) - 1);

	const auto isLower = [&](int x, int z)
	{ return GetHeight(static_cast<unsigned int>(x), static_cast<unsigned int>(z)) < target; };
	const bool lower = isLower(innerLeft, innerTop);
	bool same = true; // all around
	for (int x = innerLeft; same && x < innerRight; ++x)
		same = isLower(x, innerTop) == lower && isLower(x, innerBottom) == lower;
	for (int z = innerTop + 1; same && z < innerBottom - 1; ++z)
		same = isLower(innerLeft, z) == lower && isLower(innerRight, z) == lower;

	const float below = target - sm_fMinHeight;
	const float above = sm_fMaxHeight - target;
	float maxDifference = std::max(above, below);
	if (same)
		maxDifference = lower ? std::fabs(target) - sm_fMinHeight : above;
	const float range = maxDifference * slope;
	const int left = std::max(Truncate(center.x - range) - halfWidth, 0);
	const int top = std::max(Truncate(center.y - range) - halfDepth, 0);
	const int right = std::min(Truncate(center.x + range) + halfWidth, static_cast<int>(GetFieldSizeX()));
	const int bottom = std::min(Truncate(center.y + range) + halfDepth, static_cast<int>(GetFieldSizeZ()));
	const float rangeSquared = range * range;
	const Slope surroundings = {target, slope};
	const Noise noise = {*m_pTerrain, noiseMagnitude};
	const bool uneven = noiseMagnitude > 0.0f;

	LockMultipleBuffers();
	ForEachPosition(left, top, right, bottom,
	                [&](unsigned int x, unsigned int z)
	                {
		                const int column = static_cast<int>(x);
		                const int row = static_cast<int>(z);
		                if (column >= innerLeft && column <= innerRight && row >= innerTop && row <= innerBottom)
		                {
			                MultipleBuffersSetData(x, z, uneven ? noise.AddTo(target, x, z) : target);
			                return;
		                }
		                TVector2 offset(static_cast<float>(x), static_cast<float>(z));
		                offset.Subtract(center);
		                offset.Abs();
		                offset.x = std::max(offset.x - static_cast<float>(halfWidth), 0.0f);
		                offset.y = std::max(offset.y - static_cast<float>(halfDepth), 0.0f);
		                const float distanceSquared = offset.MagnitudeSq();
		                if (distanceSquared > rangeSquared)
			                return;
		                const float oldHeight = MultipleBuffersGetData(x, z);
		                const float reach = slope * std::fabs(target - oldHeight);
		                if (distanceSquared > reach * reach)
			                return;
		                float newHeight = oldHeight;
		                const float gain = ApplySlope(surroundings, std::sqrt(distanceSquared), newHeight);
		                if (gain > 0.0f && ((oldHeight <= newHeight && newHeight <= target) ||
		                                    (newHeight <= oldHeight && target <= newHeight)))
			                MultipleBuffersSetData(x, z, noise.AddToSlope(newHeight, gain, x, z));
	                });
	UnLockMultipleBuffers();
}

void ASimJPHeightField::CreateMountain(const TVector2& position, float height, float slope)
{
	const int centerX = Truncate(position.x);
	const int centerZ = Truncate(position.y);
	const float ground = GetHeight(static_cast<unsigned int>(centerX), static_cast<unsigned int>(centerZ));
	const float peak = height + ground;
	const bool hole = !(height > 0.0f);
	if (hole ? peak < sm_fMinHeight : peak > sm_fMaxHeight)
	{
		height = -(ground - (hole ? sm_fMinHeight : sm_fMaxHeight));
		if (hole ? height > 0.0f : height < 0.0f)
			return;
	}
	const float size = height > 0.0f ? std::fabs(peak) - sm_fMinHeight : sm_fMaxHeight - peak;
	const int radius = Truncate(std::fabs(size * slope));
	if (radius == 0)
		return;

	ASimJPHeightFieldGeneration mountain(radius * 2, radius * 2);
	mountain.EnableScratchPad();
	mountain.SetAllZero();
	mountain.SwapBuffers();
	mountain.SetAllZero();
	mountain.m_fWaterLimit = -100.0f;
	mountain.CreateMountain(4, 0, 0, radius * 2 - 1, 0.5f / slope, 1.0f, false, true);
	const bool up = height >= 0.0f;
	if (up)
	{
		mountain.TranslateHeight(sm_fMinHeight);
	}
	else
	{
		mountain.Scale(-1.0f);
		mountain.TranslateHeight(sm_fMaxHeight);
	}

	// The original writes outside of the field near its edges.
	const int left = centerX - radius;
	const int top = centerZ - radius;
	const int right = centerX + radius;
	const int bottom = centerZ + radius;
	if (right < 0 || bottom < 0)
		return;
	ChangeHeights(*m_pTerrain, static_cast<unsigned int>(std::max(left, 0)),
	              static_cast<unsigned int>(std::max(top, 0)), static_cast<unsigned int>(right),
	              static_cast<unsigned int>(bottom),
	              [&](unsigned int x, unsigned int z, float& result)
	              {
		              const float oldHeight = GetHeight(x, z);
		              const float newHeight = mountain.GetData(static_cast<int>(x) - left, static_cast<int>(z) - top);
		              if (up ? oldHeight < newHeight : newHeight < oldHeight)
			              result = newHeight;
	              });
}

void ASimJPHeightField::CreateTerrain(TERRAIN_TYPE type, unsigned int left, unsigned int top, unsigned int right,
                                      unsigned int bottom, float height, float slope)
{
	CalcBlendArea(type, left, top, right, bottom, height, slope);
	// The original goes on with undefined values for other types, and writes over other memory in larger areas.
	if (type < TERRAIN_TYPE_MOUNTAINS || type > TERRAIN_TYPE_SHALLOW_WATER || right - left >= MAX_BLEND_SIZE ||
	    bottom - top >= MAX_BLEND_SIZE)
		return;

	const TerrainShape& shape = TERRAIN_SHAPES[type];
	const float noiseHeight = shape.m_fNoiseShare * height;
	const float baseHeight = shape.m_fBaseShare * height;
	APerlinNoise noise(0x9F44D);
	APerlinNoise fineNoise(0x9F44D);
	InitializeNoise(noise, shape.m_fLacunarity, 0.01f, GetFieldSizeX(), GetFieldSizeZ());
	if (type == TERRAIN_TYPE_MOUNTAINS)
		InitializeNoise(fineNoise, 400.4f, 0.1f, GetFieldSizeX(), GetFieldSizeZ());

	Blend blendX;
	Blend blendZ;
	const auto change = [&](unsigned int x, unsigned int z)
	{
		const unsigned int startX = GetBlendXStart(z);
		const unsigned int endX = GetBlendXEnd(z);
		const unsigned int startZ = GetBlendZStart(x);
		const unsigned int endZ = GetBlendZEnd(x);
		blendZ.Update(z, top, startZ, endZ, bottom, false);
		blendX.Update(x, left, startX, endX, right, true);
		const bool onSlope = blendX.m_bSlope || blendZ.m_bSlope;
		const float share = blendZ.m_fShare * blendX.m_fShare;
		if ((type == TERRAIN_TYPE_LAKE || type == TERRAIN_TYPE_SHALLOW_WATER) && m_pTerrain->IsRoad(x, z))
			return;

		const float worldX = static_cast<float>(x);
		const float worldZ = static_cast<float>(z);
		const float level = noise.GetPerlinNoise(worldX, worldZ) * noiseHeight + baseHeight;
		float newHeight;
		float oldHeight;
		if (type == TERRAIN_TYPE_MOUNTAINS)
		{
			const float fine = fineNoise.GetPerlinNoise(worldX, worldZ);
			oldHeight = MultipleBuffersGetData(x, z);
			newHeight = std::max((level + fine + fine) * share, oldHeight);
		}
		else
		{
			oldHeight = MultipleBuffersGetData(x, z);
			if (type == TERRAIN_TYPE_SHALLOW_WATER && !(oldHeight > SHALLOW_WATER_HEIGHT))
				return;
			if (level <= oldHeight)
			{
				const float distance =
				    std::max(Blend::GetDistance(x, startX, endX), Blend::GetDistance(z, startZ, endZ));
				newHeight = distance / slope + level;
				if (!(newHeight <= oldHeight))
					return;
			}
			else
			{
				newHeight = share * level;
				if (!(oldHeight <= newHeight))
					return;
			}
		}

		switch (type)
		{
		case TERRAIN_TYPE_MOUNTAINS:
		case TERRAIN_TYPE_HILLS:
			if (onSlope)
				newHeight = TMath::LERP(oldHeight, newHeight, TMath::Gain075(share));
			break;
		case TERRAIN_TYPE_SHALLOW_WATER:
			if (onSlope)
				newHeight = std::max(std::min(TMath::LERP(oldHeight, newHeight, TMath::Gain075(share)), oldHeight),
				                     SHALLOW_WATER_HEIGHT);
			else
				newHeight = SHALLOW_WATER_HEIGHT;
			break;
		case TERRAIN_TYPE_LAKE:
		{
			float gain = 1.0f;
			if (onSlope)
			{
				float edge = GetHeight(blendX.m_bAtStart ? left : right, z);
				if (blendZ.m_bSlope)
					edge = std::min(edge, GetHeight(x, blendZ.m_bAtStart ? top : bottom));
				gain = TMath::Gain075(share);
				if (edge <= 0.0f)
				{
					newHeight = TMath::LERP(edge, newHeight, gain);
					if (newHeight < height && newHeight < oldHeight)
						newHeight = std::min(oldHeight, height);
				}
			}
			if (newHeight < 0.0f)
			{
				if (oldHeight > newHeight)
					newHeight = oldHeight;
				else
					newHeight = gain <= 0.08f ? TMath::LERP(newHeight, SHALLOW_WATER_HEIGHT, gain / 0.08f)
					                          : SHALLOW_WATER_HEIGHT;
			}
			break;
		}
		}
		MultipleBuffersSetData(x, z, newHeight);
	};

	LockMultipleBuffers();
	// Row by row in each row of sections: the slope's side is kept from the position before.
	const unsigned int endX = std::min(right, GetFieldSizeX());
	const unsigned int endZ = std::min(bottom, GetFieldSizeZ());
	for (unsigned int sectionZ = (top + 1) / SECTION_SIZE; sectionZ * SECTION_SIZE < endZ; ++sectionZ)
	{
		for (unsigned int sectionX = (left + 1) / SECTION_SIZE; sectionX * SECTION_SIZE < endX; ++sectionX)
		{
			for (unsigned int z = std::max(top + 1, sectionZ * SECTION_SIZE);
			     z < std::min(endZ, (sectionZ + 1) * SECTION_SIZE); ++z)
			{
				for (unsigned int x = std::max(left + 1, sectionX * SECTION_SIZE);
				     x < std::min(endX, (sectionX + 1) * SECTION_SIZE); ++x)
					change(x, z);
			}
		}
	}
	UnLockMultipleBuffers();
}

void ASimJPHeightField::CalcBlendArea(TERRAIN_TYPE type, unsigned int left, unsigned int top, unsigned int right,
                                      unsigned int bottom, float& height, float slope)
{
	m_uiBlendLeft = left;
	m_uiBlendTop = top;
	m_uiBlendRight = right;
	m_uiBlendBottom = bottom;

	// Where the slopes from both edges end. The ground around lakes counts as their floor. Ends below 0 become very
	// large, as in the original.
	const auto setSlopes = [&](unsigned short& start, unsigned short& end, unsigned int first, unsigned int last,
	                           float firstHeight, float lastHeight)
	{
		const auto getEnd = [&](unsigned int edge, float difference, bool forwards)
		{
			const auto size = static_cast<unsigned int>(Truncate(difference * slope));
			return static_cast<unsigned short>(forwards ? edge + size : edge - size);
		};
		const auto getLowerGround = [&](float edge)
		{ return type == TERRAIN_TYPE_LAKE && edge < LAKE_EDGE_HEIGHT ? std::min(edge, LAKE_FLOOR_HEIGHT) : edge; };
		start = height < firstHeight ? getEnd(first, firstHeight - height, true) : static_cast<unsigned short>(first);
		end = height < lastHeight ? getEnd(last, lastHeight - height, false) : static_cast<unsigned short>(last);
		firstHeight = getLowerGround(firstHeight);
		lastHeight = getLowerGround(lastHeight);
		if (firstHeight < height)
			start = std::max(start, getEnd(first, height - firstHeight, true));
		if (lastHeight < height)
			end = std::min(end, getEnd(last, height - lastHeight, false));
	};
	// The original writes over other memory in larger areas.
	for (unsigned int i = 0; i < MAX_BLEND_SIZE && top + i <= bottom; ++i)
		setSlopes(m_ausBlendXStart[i], m_ausBlendXEnd[i], left, right, GetHeight(left, top + i),
		          GetHeight(right, top + i));
	for (unsigned int i = 0; i < MAX_BLEND_SIZE && left + i <= right; ++i)
		setSlopes(m_ausBlendZStart[i], m_ausBlendZEnd[i], top, bottom, GetHeight(left + i, top),
		          GetHeight(left + i, bottom));
}

void ASimJPHeightField::GetMaxAndMinLevelHeight(unsigned int left, unsigned int top, unsigned int right,
                                                unsigned int bottom, float& max, float& min)
{
	constexpr unsigned int STEP = 4;
	constexpr float STEEPNESS = 1.0f / 3.1f; // of sm_fDefaultDeformRatio
	struct Range
	{
		float m_fMax = -1000.0f;
		float m_fMin = 1000.0f;

		void Add(float height)
		{
			m_fMax = std::max(m_fMax, height);
			m_fMin = std::min(m_fMin, height);
		}
	};
	Range topAndBottom;
	Range leftAndRight;
	for (unsigned int x = left; x <= right; x += STEP)
	{
		topAndBottom.Add(GetHeight(x, top));
		topAndBottom.Add(GetHeight(x, bottom));
	}
	for (unsigned int z = top; z <= bottom; z += STEP)
	{
		leftAndRight.Add(GetHeight(left, z));
		leftAndRight.Add(GetHeight(right, z));
	}
	const float slopeZ = static_cast<float>((bottom - top) / 2) * STEEPNESS;
	const float slopeX = static_cast<float>((right - left) / 2) * STEEPNESS;
	max = std::min(topAndBottom.m_fMin + slopeZ, leftAndRight.m_fMin + slopeX);
	min = std::max(topAndBottom.m_fMax - slopeZ, leftAndRight.m_fMax - slopeX);
}

void ASimJPHeightField::GetMaxAndMinHeight(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                           float& max, float& min)
{
	max = min = GetHeight(left, top);
	for (unsigned int x = left; x <= right; ++x)
	{
		for (unsigned int z = top; z <= bottom; ++z)
		{
			const float height = GetHeight(x, z);
			min = std::min(min, height);
			max = std::max(max, height);
		}
	}
}

void ASimJPHeightField::FlattenRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	left = std::min(left, right);
	top = std::min(top, bottom);
	float sum = 0.0f;
	unsigned int count = 0;
	for (unsigned int z = top; z < bottom; ++z)
	{
		for (unsigned int x = left; x < right; ++x)
		{
			sum = sum + GetHeight(x, z);
			++count;
		}
	}
	const float average = sum / static_cast<float>(count);
	ChangeHeights(*m_pTerrain, left, top, right, bottom,
	              [&](unsigned int, unsigned int, float& height) { height = average; });
}

void ASimJPHeightField::FlattenPath(const TVector2& from, const TVector2& to, unsigned int width, unsigned int border)
{
	TVector2 difference;
	float distance;
	eTerrainDirEnum direction;
	GetDirection(from, to, difference, distance, direction);
	const float step = direction % 2 == 0 ? 1.0f : 1.414f;

	LockMultipleBuffers();
	TVector2 position = from;
	for (float travelled = 0.0f; travelled <= distance; travelled = travelled + step)
	{
		FlattenPathPoint(position, direction, width, border);
		position.Add(m_avDir[direction]);
	}
	UnLockMultipleBuffers();
}

void ASimJPHeightField::FlattenPathPoint(TVector2 position, eTerrainDirEnum direction, unsigned int width,
                                         unsigned int border)
{
	const int side = (direction + 2) % NUM_DIRECTIONS;
	const float height = MultipleBuffersGetData(static_cast<unsigned int>(Truncate(position.x)),
	                                            static_cast<unsigned int>(Truncate(position.y)));
	const bool diagonal = side % 2 != 0;
	int cells = static_cast<int>(width);
	int borderCells = static_cast<int>(border);
	if (diagonal)
	{
		cells = Truncate(static_cast<float>(width) * 0.71428573f);
		borderCells = Truncate(static_cast<float>(border) * 0.71428573f);
	}

	// From the middle outwards, one cell to each side in turn.
	TVector2 step = m_avDir[side];
	for (int i = 0; i < cells; ++i)
	{
		const unsigned int x = static_cast<unsigned int>(Truncate(position.x));
		const unsigned int z = static_cast<unsigned int>(Truncate(position.y));
		float newHeight = height;
		if (i >= cells - borderCells * 2)
		{
			const float share =
			    static_cast<float>(borderCells - (cells - i) / 2 + 1) / static_cast<float>(borderCells + 1);
			newHeight = (1.0f - share) * height + share * MultipleBuffersGetData(x, z);
		}
		MultipleBuffersSetData(x, z, newHeight);
		if (diagonal) // or there would be gaps
			MultipleBuffersSetData(x + 1, z, newHeight);
		position.Add(step);
		step = m_avDir[side] * static_cast<float>(i + 2);
		step.Multiply(i % 2 == 0 ? -1.0f : 1.0f);
	}
}

void ASimJPHeightField::GetDirection(const TVector2& from, const TVector2& to, TVector2& direction, float& distance,
                                     eTerrainDirEnum& nearest)
{
	constexpr float COS_22_5 = 0.9238795f; // degrees
	constexpr float COS_67_5 = 0.38268343f;
	direction = to - from;
	distance = direction.Magnitude();
	direction.Normalise();
	const float cosine = direction.DotProduct(TVector2(1.0f, 0.0f));
	const bool positiveZ = direction.y >= 0.0f;
	if (cosine >= COS_22_5)
		nearest = DIRECTION_POSITIVE_X;
	else if (cosine <= -COS_22_5)
		nearest = DIRECTION_NEGATIVE_X;
	else if (cosine >= COS_67_5)
		nearest = positiveZ ? DIRECTION_POSITIVE_X_POSITIVE_Z : DIRECTION_POSITIVE_X_NEGATIVE_Z;
	else if (cosine >= -COS_67_5)
		nearest = positiveZ ? DIRECTION_POSITIVE_Z : DIRECTION_NEGATIVE_Z;
	else
		nearest = positiveZ ? DIRECTION_NEGATIVE_X_POSITIVE_Z : DIRECTION_NEGATIVE_X_NEGATIVE_Z;
	direction = m_avDir[nearest];
}

void ASimJPHeightField::LockMultipleBuffers()
{
	m_iFirstSectionX = -1;
	m_iFirstSectionZ = -1;
	m_iCurrentSectionX = -1;
	m_iCurrentSectionZ = -1;
	m_iNumUnlocked = 0;
	m_iDeformMinX = std::numeric_limits<int>::max();
	m_iDeformMinZ = std::numeric_limits<int>::max();
	m_iDeformMaxX = std::numeric_limits<int>::min();
	m_iDeformMaxZ = std::numeric_limits<int>::min();
}

void ASimJPHeightField::UnLockMultipleBuffers()
{
	for (int x = 0; x < LOCKED_SECTIONS; ++x)
	{
		for (int z = 0; z < LOCKED_SECTIONS; ++z)
		{
			if (m_apBuffers[x][z] != nullptr)
			{
				m_pTerrain->UnlockBuffer(m_apBuffers[x][z]);
				InvalidateSections(m_aoSections[x][z], m_aucEdges[x][z]);
				++m_iNumUnlocked;
				m_apBuffers[x][z] = nullptr;
			}
			m_aoSections[x][z].Set(-1.0f, -1.0f);
		}
	}
}

void ASimJPHeightField::MultipleBuffersSetData(unsigned int x, unsigned int z, float height)
{
	if (x >= GetFieldSizeX() || z >= GetFieldSizeZ())
		return; // the original writes over other memory
	const int sectionX = static_cast<int>(x / SECTION_SIZE);
	const int sectionZ = static_cast<int>(z / SECTION_SIZE);
	if (sectionX != m_iCurrentSectionX || sectionZ != m_iCurrentSectionZ)
	{
		// The first section goes into the slot [2][2], the others into those next to it.
		const bool first = m_iFirstSectionX < 0 || m_iFirstSectionZ < 0;
		const int slotX = first ? 2 : (sectionX - m_iFirstSectionX + 2) & (LOCKED_SECTIONS - 1);
		const int slotZ = first ? 2 : (sectionZ - m_iFirstSectionZ + 2) & (LOCKED_SECTIONS - 1);
		THeightFieldBuffer*& buffer = m_apBuffers[slotX][slotZ];
		TVector2& section = m_aoSections[slotX][slotZ];
		unsigned char& edges = m_aucEdges[slotX][slotZ];
		if (section.x != static_cast<float>(sectionX) || section.y != static_cast<float>(sectionZ))
		{
			if (buffer != nullptr)
			{
				m_pTerrain->UnlockBuffer(buffer);
				InvalidateSections(section, edges);
				++m_iNumUnlocked;
			}
			m_iDeformMinX = std::min(m_iDeformMinX, sectionX);
			m_iDeformMaxX = std::max(m_iDeformMaxX, sectionX);
			m_iDeformMinZ = std::min(m_iDeformMinZ, sectionZ);
			m_iDeformMaxZ = std::max(m_iDeformMaxZ, sectionZ);
			buffer = m_pTerrain->LockBuffer(x / SECTION_SIZE, z / SECTION_SIZE);
			m_pTerrain->GetSection(x / SECTION_SIZE, z / SECTION_SIZE)->SetDirty(true);
			if (slotX == 2 && slotZ == 2)
			{
				m_iFirstSectionX = sectionX;
				m_iFirstSectionZ = sectionZ;
			}
			section.Set(static_cast<float>(sectionX), static_cast<float>(sectionZ));
			edges = 0;
		}
		m_pCurrentBuffer = buffer;
		m_pCurrentEdges = &edges;
		m_iCurrentSectionX = sectionX;
		m_iCurrentSectionZ = sectionZ;
	}

	const unsigned int cellX = x % SECTION_SIZE;
	const unsigned int cellZ = z % SECTION_SIZE;
	m_pCurrentBuffer->m_afHeights[cellZ * SECTION_SIZE + cellX] = height;
	// The edges are those of InvalidateSections, with the corners.
	unsigned int edges = 0;
	if (cellX < 2)
		edges = cellZ < 2 ? 0x49 : cellZ == SECTION_SIZE - 1 ? 0x15 : 0x01;
	else if (cellX < SECTION_SIZE - 1)
		edges = cellZ < 2 ? 0x08 : cellZ == SECTION_SIZE - 1 ? 0x04 : 0x00;
	else
		edges = cellZ < 2 ? 0x8A : cellZ == SECTION_SIZE - 1 ? 0x26 : 0x02;
	*m_pCurrentEdges = static_cast<unsigned char>(*m_pCurrentEdges | edges);
}

float ASimJPHeightField::MultipleBuffersGetData(unsigned int x, unsigned int z)
{
	const int sectionX = static_cast<int>(x / SECTION_SIZE);
	const int sectionZ = static_cast<int>(z / SECTION_SIZE);
	const unsigned int cellX = x % SECTION_SIZE;
	const unsigned int cellZ = z % SECTION_SIZE;
	if (sectionX == m_iCurrentSectionX && sectionZ == m_iCurrentSectionZ)
		return m_pCurrentBuffer->m_afHeights[cellZ * SECTION_SIZE + cellX];
	if (m_iFirstSectionX >= 0 && m_iFirstSectionZ >= 0)
	{
		const int slotX = (sectionX - m_iFirstSectionX + 2) & (LOCKED_SECTIONS - 1);
		const int slotZ = (sectionZ - m_iFirstSectionZ + 2) & (LOCKED_SECTIONS - 1);
		const TVector2& section = m_aoSections[slotX][slotZ];
		if (section.x == static_cast<float>(sectionX) && section.y == static_cast<float>(sectionZ))
			return m_apBuffers[slotX][slotZ]->m_afHeights[cellZ * SECTION_SIZE + cellX];
	}
	return GetHeight(x, z);
}

void ASimJPHeightField::InvalidateSections(TVector2& section, unsigned char edges)
{
	struct Neighbour
	{
		unsigned int m_uiEdge;
		int m_iX;
		int m_iZ;
	};
	static constexpr Neighbour NEIGHBOURS[] = {
	    {0x00, 0, 0},  {0x01, -1, 0}, {0x02, 1, 0},   {0x04, 0, 1},  {0x08, 0, -1},
	    {0x10, -1, 1}, {0x20, 1, 1},  {0x40, -1, -1}, {0x80, 1, -1},
	};
	for (const Neighbour& neighbour : NEIGHBOURS)
	{
		if ((edges & neighbour.m_uiEdge) != neighbour.m_uiEdge)
			continue;
		const int x = Truncate(section.x) + neighbour.m_iX;
		const int z = Truncate(section.y) + neighbour.m_iZ;
		if (x < 0 || x >= static_cast<int>(GetFieldSectionsX()) || z < 0 || z >= static_cast<int>(GetFieldSectionsZ()))
			continue;
		TTerrainSection* changed = m_pTerrain->GetSection(static_cast<unsigned int>(x), static_cast<unsigned int>(z));
		m_pTerrain->DeactivateTerrainSection(changed);
		changed->InvalidateDecals();
		changed->SetBounds(-1, -1);
	}
}
