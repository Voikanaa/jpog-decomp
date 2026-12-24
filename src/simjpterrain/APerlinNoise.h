#pragma once

#include "common/layout.h"
#include "toshi/kernel/math/TRandom.h"

// Ken Perlin's gradient noise, for the island generator, and a repeating 256x256 noise texture
// made from it (SimJPTerrain.dll). All objects share one set of random gradients and one texture.
class APerlinNoise
{
public:
	// Seed 0 takes a random one.
	explicit APerlinNoise(unsigned int seed = 0);
	APerlinNoise(const APerlinNoise& other);
	~APerlinNoise();
	APerlinNoise& operator=(const APerlinNoise& other);

	// New gradients for all objects.
	void init(unsigned int seed);
	// Every octave has `lacunarity` times the frequency of the one before; `roughness` 0 gives all
	// octaves the same weight. The unnamed parameters have no effect.
	void InitializePerlinNoise(int octaves, float lacunarity, float roughness, float offsetX, float offsetY, float,
	                           float, float sizeX, float sizeY);
	float GetPerlinNoise(float x, float y);

	void InitializeTexture(unsigned int seed, int octaves, float lacunarity, float roughness, float offsetX,
	                       float offsetY, float unused1, float unused2, float sizeX, float sizeY);
	// The texel `u`, `v` texels from the start of a section. A section has 16x16 texels.
	unsigned char GetCurSectionTextureValue(int sectionX, int sectionY, int u, int v);
	// Between 0 and 1, blended from the four nearest texels.
	float GetCurSectionTextureValue(float x, float y);
	// 17x17 texels: the last row and column are the first ones of the next section.
	unsigned char* GetSectionTexture(unsigned int sectionX, unsigned int sectionY);

	float noise1(float x);
	float noise2(float vec[2]);
	float noise2(float x, float y);
	float noise3(float vec[3]);
	void normalize2(float vec[2]);
	void normalize3(float vec[3]);

private:
	struct APerlinSection
	{
		unsigned char m_aucTexels[17][17]; // [v][u]
	};
	struct APerlinIncrement
	{
		int m_iSectionX;
		int m_iSectionY;
		int m_iTexel;
	};

	static bool start;
	static APerlinSection m_aPerlinTexture[16][16]; // [x][y]
	static APerlinIncrement m_aInc[2][2];
	static int p[514];
	static float g3[514][3];
	static float g2[514][2];
	static float g1[514];

	Toshi::TRandom m_oRandom;
	float* m_pfWeights; // of the octaves
	float m_fScaleX;
	float m_fScaleY;
	float m_fOffsetX;
	float m_fOffsetY;
	float m_fLacunarity;
	int m_iOctaves;
};

JPOG_ASSERT_SIZE(APerlinNoise, 0xb0);
