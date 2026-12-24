#include "simjpterrain/APerlinNoise.h"

#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

using namespace Toshi;

namespace
{

constexpr int GRADIENTS = 256;
constexpr int TEXTURE_SIZE = 256;
constexpr int SECTION_SIZE = 16;
constexpr int SECTIONS = TEXTURE_SIZE / SECTION_SIZE;

// Where a coordinate lies between two grid points.
struct GridPosition
{
	explicit GridPosition(float coordinate)
	{
		const float shifted = 4096.0f + coordinate; // so that it is positive
		const int whole = static_cast<int>(shifted);
		index0 = whole & (GRADIENTS - 1);
		index1 = (index0 + 1) & (GRADIENTS - 1);
		distance0 = shifted - static_cast<float>(whole);
		distance1 = distance0 - 1.0f;
	}
	// Weight of the second grid point, with a smooth start and end.
	float GetWeight() const { return (distance0 * distance0) * (3.0f - (distance0 + distance0)); }

	int index0;
	int index1;
	float distance0;
	float distance1;
};

float Blend(float from, float to, float weight)
{
	return (to - from) * weight + from;
}

float RandomGradient(TRandom& random)
{
	return static_cast<float>(random.GetInt(2 * GRADIENTS) - GRADIENTS) * (1.0f / GRADIENTS);
}

} // namespace

bool APerlinNoise::start = true;
APerlinNoise::APerlinSection APerlinNoise::m_aPerlinTexture[16][16];
APerlinNoise::APerlinIncrement APerlinNoise::m_aInc[2][2];
int APerlinNoise::p[514];
float APerlinNoise::g3[514][3];
float APerlinNoise::g2[514][2];
float APerlinNoise::g1[514];

APerlinNoise::APerlinNoise(unsigned int seed)
    : m_pfWeights(nullptr), m_fScaleX(1.0f), m_fScaleY(1.0f), m_fOffsetX(0.0f), m_fOffsetY(0.0f), m_fLacunarity(2.0f),
      m_iOctaves(-1)
{
	init(seed == 0 ? static_cast<unsigned int>(m_oRandom.GetInt()) : seed);
}

// The original shares the weights between the copies, so that they are freed twice.
APerlinNoise::APerlinNoise(const APerlinNoise& other) : m_pfWeights(nullptr), m_iOctaves(-1)
{
	*this = other;
}

APerlinNoise::~APerlinNoise()
{
	delete[] m_pfWeights;
}

APerlinNoise& APerlinNoise::operator=(const APerlinNoise& other)
{
	if (this == &other)
		return *this;
	delete[] m_pfWeights;
	m_pfWeights = nullptr;
	if (other.m_pfWeights != nullptr)
	{
		m_pfWeights = new float[static_cast<std::size_t>(other.m_iOctaves) + 1];
		std::copy_n(other.m_pfWeights, other.m_iOctaves + 1, m_pfWeights);
	}
	m_oRandom = other.m_oRandom;
	m_fScaleX = other.m_fScaleX;
	m_fScaleY = other.m_fScaleY;
	m_fOffsetX = other.m_fOffsetX;
	m_fOffsetY = other.m_fOffsetY;
	m_fLacunarity = other.m_fLacunarity;
	m_iOctaves = other.m_iOctaves;
	return *this;
}

void APerlinNoise::init(unsigned int seed)
{
	m_oRandom.SetSeed(seed);
	for (int i = 0; i < GRADIENTS; ++i)
	{
		p[i] = i;
		g1[i] = RandomGradient(m_oRandom);
		for (float& component : g2[i])
			component = RandomGradient(m_oRandom);
		normalize2(g2[i]);
		for (float& component : g3[i])
			component = RandomGradient(m_oRandom);
		normalize3(g3[i]);
	}
	for (int i = GRADIENTS - 1; i > 0; --i)
		std::swap(p[i], p[m_oRandom.GetInt(GRADIENTS)]);
	// The tables repeat, which saves wrapping the sum of two indices.
	for (int i = 0; i < GRADIENTS + 2; ++i)
	{
		p[GRADIENTS + i] = p[i];
		g1[GRADIENTS + i] = g1[i];
		std::copy_n(g2[i], 2, g2[GRADIENTS + i]);
		std::copy_n(g3[i], 3, g3[GRADIENTS + i]);
	}
}

void APerlinNoise::InitializePerlinNoise(int octaves, float lacunarity, float roughness, float offsetX, float offsetY,
                                         float, float, float sizeX, float sizeY)
{
	octaves = std::max(octaves, 0);
	if (octaves != m_iOctaves)
	{
		delete[] m_pfWeights;
		m_pfWeights = new float[static_cast<std::size_t>(octaves) + 1];
	}
	m_fScaleX = 1.0f / sizeX;
	m_fScaleY = 1.0f / sizeY;
	m_fOffsetX = offsetX;
	m_fOffsetY = offsetY;
	m_fLacunarity = lacunarity;
	m_iOctaves = octaves;

	float frequency = 1.0f;
	for (int i = 0; i <= octaves; ++i)
	{
		m_pfWeights[i] = TMath::Pow(frequency, -roughness);
		frequency *= lacunarity;
	}
}

float APerlinNoise::GetPerlinNoise(float x, float y)
{
	x = (x * m_fScaleX + m_fOffsetX) * m_fLacunarity;
	y = m_fLacunarity * (y * m_fScaleY + m_fOffsetY);
	float sum = noise2(x, y);
	for (int i = 1; i < m_iOctaves; ++i)
	{
		x *= m_fLacunarity;
		y *= m_fLacunarity;
		sum += m_pfWeights[i] * noise2(x, y);
	}
	return sum;
}

void APerlinNoise::InitializeTexture(unsigned int seed, int octaves, float lacunarity, float roughness, float offsetX,
                                     float offsetY, float unused1, float unused2, float sizeX, float sizeY)
{
	init(seed);
	InitializePerlinNoise(octaves, lacunarity, roughness, offsetX, offsetY, unused1, unused2, sizeX, sizeY);

	// Blended with the noise one texture size away, so that the texture repeats without a seam.
	constexpr float SIZE = TEXTURE_SIZE;
	ASimJPHeightFieldGeneration field(TEXTURE_SIZE, TEXTURE_SIZE);
	for (int i = 0; i < TEXTURE_SIZE; ++i)
	{
		for (int j = 0; j < TEXTURE_SIZE; ++j)
		{
			const float x = static_cast<float>(i);
			const float y = static_cast<float>(j);
			const float here = GetPerlinNoise(x, y) * (SIZE - x) * (SIZE - y);
			const float left = GetPerlinNoise(x - SIZE, y) * x * (SIZE - y);
			const float aboveLeft = y * GetPerlinNoise(x - SIZE, y - SIZE) * x;
			const float above = GetPerlinNoise(x, y - SIZE) * (SIZE - x) * y;
			field.SetData(i, j, (above + (here + left + aboveLeft)) * (1.0f / (SIZE * SIZE)));
		}
	}
	field.Normalize();
	field.Scale(255.0f);

	for (int sectionX = 0; sectionX < SECTIONS; ++sectionX)
	{
		for (int sectionY = 0; sectionY < SECTIONS; ++sectionY)
		{
			for (int v = 0; v <= SECTION_SIZE; ++v)
			{
				for (int u = 0; u <= SECTION_SIZE; ++u)
				{
					const int x = (sectionX * SECTION_SIZE + u) % TEXTURE_SIZE;
					const int y = (sectionY * SECTION_SIZE + v) % TEXTURE_SIZE;
					m_aPerlinTexture[sectionX][sectionY].m_aucTexels[v][u] =
					    static_cast<unsigned char>(static_cast<int>(field.GetData(x, y)));
				}
			}
		}
	}

	m_aInc[0][0] = {1, 0, 0};
	m_aInc[0][1] = {1, -31, 240};
	m_aInc[1][0] = {-1, 31, 15};
	m_aInc[1][1] = {-1, 0, 255};
}

// The original reads outside the texture for negative texels.
unsigned char APerlinNoise::GetCurSectionTextureValue(int sectionX, int sectionY, int u, int v)
{
	const auto x = static_cast<unsigned int>(sectionX + (u >> 4));
	const auto y = static_cast<unsigned int>(sectionY + (v >> 4));
	return GetSectionTexture(x, y)[(v & (SECTION_SIZE - 1)) * (SECTION_SIZE + 1) + (u & (SECTION_SIZE - 1))];
}

float APerlinNoise::GetCurSectionTextureValue(float x, float y)
{
	x = std::fabs(x);
	y = std::fabs(y);
	const int wholeX = static_cast<int>(x);
	const int wholeY = static_cast<int>(y);
	const float weightX = x - static_cast<float>(wholeX);
	const float weightY = y - static_cast<float>(wholeY);
	const unsigned char* texel =
	    GetSectionTexture(static_cast<unsigned int>(wholeX) >> 4, static_cast<unsigned int>(wholeY) >> 4) +
	    (wholeY & (SECTION_SIZE - 1)) * (SECTION_SIZE + 1) + (wholeX & (SECTION_SIZE - 1));
	const unsigned char* below = texel + SECTION_SIZE + 1;

	const float left = static_cast<float>(texel[0]) * (1.0f - weightY) + static_cast<float>(below[0]) * weightY;
	const float right = static_cast<float>(texel[1]) * (1.0f - weightY) + static_cast<float>(below[1]) * weightY;
	return (left * (1.0f - weightX) + right * weightX) * (1.0f / 255.0f);
}

float APerlinNoise::noise1(float x)
{
	const GridPosition position(x);
	return Blend(position.distance0 * g1[p[position.index0]], position.distance1 * g1[p[position.index1]],
	             position.GetWeight());
}

float APerlinNoise::noise2(float vec[2])
{
	return noise2(vec[0], vec[1]);
}

float APerlinNoise::noise2(float x, float y)
{
	const GridPosition px(x);
	const GridPosition py(y);
	const auto along = [](const float gradient[2], float dx, float dy) { return gradient[0] * dx + gradient[1] * dy; };

	const int first = p[px.index0];
	const int second = p[px.index1];
	const float weightX = px.GetWeight();
	const float top = Blend(along(g2[p[first + py.index0]], px.distance0, py.distance0),
	                        along(g2[p[second + py.index0]], px.distance1, py.distance0), weightX);
	const float bottom = Blend(along(g2[p[first + py.index1]], px.distance0, py.distance1),
	                           along(g2[p[second + py.index1]], px.distance1, py.distance1), weightX);
	return Blend(top, bottom, py.GetWeight());
}

float APerlinNoise::noise3(float vec[3])
{
	const GridPosition px(vec[0]);
	const GridPosition py(vec[1]);
	const GridPosition pz(vec[2]);
	const auto along = [](const float gradient[3], float dx, float dy, float dz)
	{ return gradient[0] * dx + gradient[1] * dy + gradient[2] * dz; };

	const int corner00 = p[p[px.index0] + py.index0];
	const int corner10 = p[p[px.index1] + py.index0];
	const int corner01 = p[p[px.index0] + py.index1];
	const int corner11 = p[p[px.index1] + py.index1];
	const float weightX = px.GetWeight();
	const auto layer = [&](int z, float dz)
	{
		const float top = Blend(along(g3[corner00 + z], px.distance0, py.distance0, dz),
		                        along(g3[corner10 + z], px.distance1, py.distance0, dz), weightX);
		const float bottom = Blend(along(g3[corner01 + z], px.distance0, py.distance1, dz),
		                           along(g3[corner11 + z], px.distance1, py.distance1, dz), weightX);
		return Blend(top, bottom, py.GetWeight());
	};
	return Blend(layer(pz.index0, pz.distance0), layer(pz.index1, pz.distance1), pz.GetWeight());
}

// A vector without a length stays as it is; the original makes it NaN.
void APerlinNoise::normalize2(float vec[2])
{
	const float length = std::sqrt(vec[0] * vec[0] + vec[1] * vec[1]);
	if (length == 0.0f)
		return;
	const float scale = 1.0f / length;
	vec[0] *= scale;
	vec[1] *= scale;
}

void APerlinNoise::normalize3(float vec[3])
{
	const float length = std::sqrt(vec[1] * vec[1] + vec[0] * vec[0] + vec[2] * vec[2]);
	if (length == 0.0f)
		return;
	const float scale = 1.0f / length;
	for (int i = 0; i < 3; ++i)
		vec[i] *= scale;
}

unsigned char* APerlinNoise::GetSectionTexture(unsigned int sectionX, unsigned int sectionY)
{
	return &m_aPerlinTexture[sectionX % SECTIONS][sectionY % SECTIONS].m_aucTexels[0][0];
}
