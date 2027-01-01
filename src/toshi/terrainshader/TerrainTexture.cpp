// The texture with the colours of the whole terrain. High end draws it with the graphics card, low end mixes it here.

#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/renderd3d/ShaderHelpers.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TVertexBlockResource.h"
#include "toshi/terrainshader/TTerrainShaderHAL.h"
#include "toshi/terrainshader/TerrainIndices.h"
#include "toshi/terrainshader/TerrainShaderParts.h"

#include <algorithm>
#include <cstdint>
#include <vector>

using namespace jpog;
using namespace jpog::terrain;
using namespace Toshi;

namespace
{

constexpr unsigned int NUM_MASKS = 16;
// Which quarters of a mesh to leave out; one for each combination.
IDirect3DTexture8* g_apMasks[NUM_MASKS];

constexpr int GROUND_SIZE = 128; // texels on each side of a picture
constexpr unsigned int NUM_GROUNDS = 8;

struct GroundPictures
{
	std::vector<std::uint32_t> aBase[NUM_GROUNDS];
	std::vector<std::uint32_t> aDetail[NUM_GROUNDS]; // over the base, as much as the strength says
};

const GroundPictures& GetGroundPictures()
{
	static const GroundPictures s_oPictures = []
	{
		GroundPictures pictures;
		const auto read = [](char layer, unsigned int ground)
		{
			std::vector<std::uint32_t> texels(GROUND_SIZE * GROUND_SIZE);
			TCString fileName;
			fileName.Format(".\\Data\\Terrain\\%cbase_%u_128.raw", layer, ground);
			if (TFile* file = TFile::Create(fileName.GetString(0), 1))
			{
				file->Read(texels.data(), static_cast<int>(texels.size() * sizeof(std::uint32_t)));
				file->Destroy();
			}
			return texels;
		};
		for (unsigned int i = 0; i < NUM_GROUNDS; ++i)
		{
			pictures.aBase[i] = read('r', i);
			pictures.aDetail[i] = read('g', i);
		}
		return pictures;
	}();
	return s_oPictures;
}

unsigned int GetChannel(std::uint32_t colour, unsigned int channel)
{
	return colour >> (channel * 8) & 0xFF;
}

unsigned int GetWeight(float part)
{
	return static_cast<unsigned int>(static_cast<int>(part * 256.0f));
}

// The four texels around a place, and how far it is from the first.
struct Texels
{
	unsigned int auiIndices[4]; // (0, 0), (1, 0), (0, 1), (1, 1)
	unsigned int uiWeightX;
	unsigned int uiWeightY;
};

Texels GetTexels(float u, float v)
{
	const auto split = [](float coordinate, int& texel)
	{
		const float place = (coordinate - static_cast<float>(TMath::FloorToInt(coordinate))) * 128.0f;
		texel = TMath::FloorToInt(place);
		return GetWeight(place - static_cast<float>(texel));
	};
	int x;
	int y;
	const unsigned int weightX = split(u, x);
	const unsigned int weightY = split(v, y);
	const auto getIndex = [](int x, int y)
	{ return static_cast<unsigned int>(x % GROUND_SIZE + y % GROUND_SIZE * GROUND_SIZE); };
	return {{getIndex(x, y), getIndex(x + 1, y), getIndex(x, y + 1), getIndex(x + 1, y + 1)}, weightX, weightY};
}

unsigned int Mix(unsigned int a, unsigned int b, unsigned int weight)
{
	return a * (256 - weight) + b * weight;
}

// Mixes the texels of two kinds of ground.
std::uint32_t MixBase(const std::vector<std::uint32_t>& ground0, const std::vector<std::uint32_t>& ground1,
                      const Texels& texels, unsigned int weight)
{
	std::uint32_t result = 0;
	for (unsigned int channel = 0; channel < 3; ++channel)
	{
		const auto sample = [&](const std::vector<std::uint32_t>& ground)
		{
			const auto get = [&](unsigned int i) { return GetChannel(ground[texels.auiIndices[i]], channel); };
			return Mix(Mix(get(0), get(1), texels.uiWeightX) >> 8, Mix(get(2), get(3), texels.uiWeightX) >> 8,
			           texels.uiWeightY) >>
			       8;
		};
		result |= Mix(sample(ground0), sample(ground1), weight) >> 8 << (channel * 8);
	}
	return result;
}

// The same with alpha, which `strength` scales. Quirk `detail-weights`: the weights of x and y are swapped: a mistake
// of the original, but it decides how the terrain looks.
std::uint32_t MixDetail(const std::vector<std::uint32_t>& ground0, const std::vector<std::uint32_t>& ground1,
                        const Texels& texels, unsigned int weight, float strength, float& alpha)
{
	std::uint32_t result = 0;
	const auto mix = [&](unsigned int channel)
	{
		const auto sample = [&](const std::vector<std::uint32_t>& ground)
		{
			const auto get = [&](unsigned int i) { return GetChannel(ground[texels.auiIndices[i]], channel); };
			return Mix(Mix(get(0), get(2), texels.uiWeightX), Mix(get(1), get(3), texels.uiWeightX),
			           texels.uiWeightY) >>
			       16;
		};
		return Mix(sample(ground0), sample(ground1), weight) >> 8;
	};
	for (unsigned int channel = 0; channel < 3; ++channel)
		result |= mix(channel) << (channel * 8);
	const float strongAlpha = static_cast<float>(mix(3)) * strength;
	alpha = strongAlpha * (1.0f / 255.0f);
	return result | static_cast<std::uint32_t>(static_cast<int>(strongAlpha)) << 24;
}

struct PixelLayout
{
	unsigned int auiBits[3]; // red, green, blue
	unsigned int uiAlphaBits;
};
constexpr PixelLayout PIXEL_LAYOUTS[] = {{{5, 6, 5}, 0}, {{5, 5, 5}, 1}, {{4, 4, 4}, 4}}; // LOWENDFORMAT

// Mixes both colours, lights them and stores them with as many bits as `layout` has.
unsigned short Pack(const PixelLayout& layout, std::uint32_t base, std::uint32_t detail, float alpha,
                    unsigned int light, unsigned int scale, bool transparent)
{
	constexpr unsigned int AMBIENT = 0x80;
	constexpr unsigned int SUN = 0xB3;
	const unsigned int brightness = (AMBIENT + (SUN * light >> 8)) * scale;
	const unsigned int weight = GetWeight(alpha);
	const auto store = [](unsigned int value, unsigned int bits)
	{ return std::min(value >> (16 - bits), (1u << bits) - 1); };
	unsigned int pixel = 0;
	if (!transparent)
		pixel = std::min((detail >> 24) * 256 >> (16 - layout.uiAlphaBits), (1u << layout.uiAlphaBits) - 1);
	for (unsigned int channel = 0; channel < 3; ++channel)
	{
		const unsigned int colour = Mix(GetChannel(base, channel), GetChannel(detail, channel), weight) >> 8;
		pixel = pixel << layout.auiBits[channel] | store(colour * brightness, layout.auiBits[channel]);
	}
	return static_cast<unsigned short>(pixel);
}

// What drawing the texture changes, in this order.
constexpr StageState SAVED_STAGE_STATES[] = {
    {0, D3D8TSS_MINFILTER, D3DTEXF_POINT},    {0, D3D8TSS_MAGFILTER, D3DTEXF_POINT},
    {0, D3D8TSS_MIPFILTER, D3DTEXF_NONE},     {1, D3D8TSS_MINFILTER, D3DTEXF_POINT},
    {1, D3D8TSS_MAGFILTER, D3DTEXF_POINT},    {1, D3D8TSS_MIPFILTER, D3DTEXF_NONE},
    {2, D3D8TSS_MINFILTER, D3DTEXF_POINT},    {2, D3D8TSS_MAGFILTER, D3DTEXF_POINT},
    {2, D3D8TSS_MIPFILTER, D3DTEXF_NONE},     {3, D3D8TSS_MINFILTER, D3DTEXF_LINEAR},
    {3, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR},   {3, D3D8TSS_MIPFILTER, D3DTEXF_NONE},
    {0, D3D8TSS_ADDRESSU, D3DTADDRESS_WRAP},  {0, D3D8TSS_ADDRESSV, D3DTADDRESS_WRAP},
    {0, D3D8TSS_ADDRESSW, D3DTADDRESS_CLAMP}, {1, D3D8TSS_ADDRESSU, D3DTADDRESS_WRAP},
    {1, D3D8TSS_ADDRESSV, D3DTADDRESS_WRAP},  {1, D3D8TSS_ADDRESSW, D3DTADDRESS_CLAMP},
    {2, D3D8TSS_ADDRESSU, D3DTADDRESS_WRAP},  {2, D3D8TSS_ADDRESSV, D3DTADDRESS_WRAP},
    {2, D3D8TSS_ADDRESSW, D3DTADDRESS_CLAMP}, {3, D3D8TSS_ADDRESSU, D3DTADDRESS_CLAMP},
    {3, D3D8TSS_ADDRESSV, D3DTADDRESS_CLAMP}, {3, D3D8TSS_ADDRESSW, D3DTADDRESS_CLAMP},
};
constexpr RenderState SAVED_RENDER_STATES[] = {
    {D3DRS_SRCBLEND, D3DBLEND_ONE}, {D3DRS_DESTBLEND, D3DBLEND_ZERO}, {D3DRS_ALPHAFUNC, D3DCMP_ALWAYS},
    {D3DRS_LIGHTING, TRUE},         {D3DRS_COLORVERTEX, TRUE},        {D3DRS_CULLMODE, D3DCULL_NONE},
    {D3DRS_SPECULARENABLE, TRUE},   {D3DRS_ALPHABLENDENABLE, FALSE},  {D3DRS_ZWRITEENABLE, FALSE},
};

} // namespace

namespace jpog::terrain
{

void LoadMasks(IDirect3DDevice8* device)
{
	for (unsigned int i = 0; i < NUM_MASKS; ++i)
	{
		TCString fileName;
		fileName.Format(".\\Data\\Terrain\\mask16_%u.dds", i);
		SafeRelease(g_apMasks[i]);
		LoadTexture(device, fileName.GetString(0), g_apMasks[i]);
	}
}

void ReleaseMasks()
{
	for (IDirect3DTexture8*& mask : g_apMasks)
		SafeRelease(mask);
}

} // namespace jpog::terrain

namespace Toshi
{

void TTerrainShaderHAL::RenderToTexture(TTerrainMesh* mesh, unsigned int mask, unsigned char* types,
                                        unsigned char* strengths, unsigned char* lights)
{
	auto* terrainMesh = static_cast<TTerrainMeshHAL*>(mesh);
	const TVector3& position = terrainMesh->m_oPosition;
	if (!IsHighEndTerrain())
	{
		const GroundPictures& pictures = GetGroundPictures();
		D3DLOCKED_RECT locked;
		if (FAILED(m_pLowEndTerrainTexture->LockRect(0, &locked, nullptr, 0)))
			return;
		auto* texture = static_cast<unsigned short*>(locked.pBits);
		const auto getTexel = [this](float place)
		{ return static_cast<int>(static_cast<float>(TMath::FloorToInt(place)) * m_fTexelsPerUnit); };
		for (unsigned int row = 0; row < 16; ++row)
		{
			for (unsigned int column = 0; column < 16; ++column)
			{
				const unsigned int vertex = row * 17 + column;
				const float ground = static_cast<float>(types[vertex]) * (7.0f / 256.0f);
				const auto ground0 = static_cast<unsigned int>(TMath::FloorToInt(ground));
				const unsigned int weight = GetWeight(ground - static_cast<float>(ground0));
				const float strength = static_cast<float>(strengths[vertex]) * (1.0f / 255.0f);
				const float x = static_cast<float>(column) + position.x;
				const float z = static_cast<float>(row) + position.z;

				const auto rotate = [&](const TextureRotation& rotation)
				{ return GetTexels(rotation.fX * x - rotation.fY * z, rotation.fX * z + rotation.fY * x); };
				const std::uint32_t base =
				    MixBase(pictures.aBase[ground0], pictures.aBase[ground0 + 1], rotate(TEXTURE_ROTATIONS[0]), weight);
				float alpha;
				const std::uint32_t detail = MixDetail(pictures.aDetail[ground0], pictures.aDetail[ground0 + 1],
				                                       rotate(TEXTURE_ROTATIONS[1]), weight, strength, alpha);
				const unsigned int quarter = (column < 8 ? 1u : 2u) << (row < 8 ? 0 : 2);
				texture[getTexel(x) + (getTexel(z) << m_iTerrainTextureSizeLog2)] =
				    Pack(PIXEL_LAYOUTS[m_iLowEndFormat], base, detail, alpha, lights[vertex],
				         IsTerrainDetailPass() ? 2 : 1, (mask & quarter) != 0);
			}
		}
		m_pLowEndTerrainTexture->UnlockRect(0);
		return;
	}

	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	DWORD stageStates[std::size(SAVED_STAGE_STATES)];
	DWORD renderStates[std::size(SAVED_RENDER_STATES)];
	for (std::size_t i = 0; i < std::size(SAVED_STAGE_STATES); ++i)
		device->GetTextureStageState(SAVED_STAGE_STATES[i].uiStage, SAVED_STAGE_STATES[i].uiState, &stageStates[i]);
	for (std::size_t i = 0; i < std::size(SAVED_RENDER_STATES); ++i)
		device->GetRenderState(SAVED_RENDER_STATES[i].uiState, &renderStates[i]);
	for (const StageState& state : SAVED_STAGE_STATES)
		device->SetTextureStageState(state.uiStage, state.uiState, state.uiValue);
	for (const RenderState& state : SAVED_RENDER_STATES)
		device->SetRenderState(state.uiState, state.uiValue);

	device->SetVertexShader(m_uiTextureVertexShader);
	device->SetPixelShader(m_uiTexturePixelShader);
	// From the 1024 x 1024 elements of the terrain to the texture.
	const TMatrix44 projection(1.0f / 512.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, -1.0f / 512.0f, 1.0f, 0.0f, 0.0f, 0.0f,
	                           0.5f, 0.0f, 0.0f, 0.0f, 1.0f);
	device->SetVertexShaderConstant(CONSTANT_PROJECTION, &projection, 4);

	TVertexBlockResource::HALBuffer vertices = {};
	TIndexBlockResource::HALBuffer indices = {};
	auto* vertexPool = static_cast<TVertexPoolResource*>(terrainMesh->GetVertexPool());
	auto* indexPool = static_cast<TIndexPoolResource*>(terrainMesh->GetIndexPool());
	vertexPool->GetHAL(&vertices);
	indexPool->GetHAL(&indices);
	device->SetStreamSource(0, vertices.apStreams[0], 4);
	device->SetStreamSource(1, m_pGridVertexBuffer, sizeof(TVector2));
	device->SetIndices(m_apIndexBuffers[0], 0);
	SetConstant(device, CONSTANT_POSITION, TVector4(position.x, SEA_LEVEL - position.y, position.z, 0.0f));
	SetConstant(device, CONSTANT_SCALE, TVector4(position.x, HEIGHT_SCALE, position.z, 0.0f));
	const TVector4 colours[] = {{1.0f, 1.0f, 1.0f, 0.0f}, {0.7f, 0.7f, 0.7f, 1.0f}};
	device->SetVertexShaderConstant(CONSTANT_COLOURS, colours, 2);
	SetTextureRotations(device);
	const TVector4 maskRows[] = {{1.0f / 16.0f, 0.0f, 1.0f / 32.0f, 0.0f}, {0.0f, -1.0f / 16.0f, 1.03125f, 0.0f}};
	device->SetVertexShaderConstant(CONSTANT_MASK, maskRows, 2);
	for (DWORD stage = 0; stage < 3; ++stage)
		device->SetTexture(stage, m_apVolumeTextures[stage]);
	device->SetTexture(3, g_apMasks[mask]);

	IDirect3DSurface8* target = nullptr;
	IDirect3DSurface8* depth = nullptr;
	device->GetRenderTarget(&target);
	device->GetDepthStencilSurface(&depth);
	device->SetRenderTarget(m_pTerrainTextureSurface, nullptr);
	const TerrainStrip strip = GetTerrainStrip(0);
	device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, strip.uiNumVertices + 1, 0,
	                             static_cast<UINT>(strip.aIndices.size()) - 2);
	device->SetRenderTarget(target, depth);
	SafeRelease(target);
	SafeRelease(depth);
	for (std::size_t i = 0; i < std::size(SAVED_STAGE_STATES); ++i)
		device->SetTextureStageState(SAVED_STAGE_STATES[i].uiStage, SAVED_STAGE_STATES[i].uiState, stageStates[i]);
	for (std::size_t i = 0; i < std::size(SAVED_RENDER_STATES); ++i)
		device->SetRenderState(SAVED_RENDER_STATES[i].uiState, renderStates[i]);
}

} // namespace Toshi
