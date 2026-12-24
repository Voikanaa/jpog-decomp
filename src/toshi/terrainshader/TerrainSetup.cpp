// What the terrain shader makes when it gets valid: buffers, textures, render targets and GPU programs.

#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/ImageFile.h"
#include "toshi/renderd3d/ShaderHelpers.h"
#include "toshi/terrainshader/TTerrainShaderHAL.h"
#include "toshi/terrainshader/TerrainGpuPrograms.h"
#include "toshi/terrainshader/TerrainIndices.h"
#include "toshi/terrainshader/TerrainShaderParts.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <optional>
#include <vector>

using namespace jpog;
using namespace jpog::terrain;
using namespace Toshi;

namespace jpog::terrain
{

void SetStageStates(IDirect3DDevice8* device, std::initializer_list<StageState> states)
{
	for (const StageState& state : states)
		device->SetTextureStageState(state.uiStage, state.uiState, state.uiValue);
}

void SetRenderStates(IDirect3DDevice8* device, std::initializer_list<RenderState> states)
{
	for (const RenderState& state : states)
		device->SetRenderState(state.uiState, state.uiValue);
}

void SetTextureRotations(IDirect3DDevice8* device)
{
	DWORD constant = CONSTANT_TEXTURE0;
	for (const auto& [x, y] : TEXTURE_ROTATIONS)
	{
		const TVector4 rows[] = {{x, y, 0.0f, 0.0f}, {y, -x, 0.0f, 0.0f}};
		device->SetVertexShaderConstant(constant, rows, 2);
		constant += 2;
	}
}

namespace
{

std::vector<unsigned char> ReadWholeFile(const char* fileName)
{
	TFile* file = TFile::Create(fileName, 1);
	if (file == nullptr)
		return {};
	std::vector<unsigned char> bytes(static_cast<std::size_t>(std::max(file->GetSize(), 0)));
	const int size = file->Read(bytes.data(), static_cast<int>(bytes.size()));
	bytes.resize(static_cast<std::size_t>(std::max(size, 0)));
	file->Destroy();
	return bytes;
}

std::optional<Image> LoadImageFile(const char* fileName)
{
	const std::vector<unsigned char> file = ReadWholeFile(fileName);
	return ReadImage(file.data(), file.size());
}

// Copies a level of an image into a locked texture.
void CopyLevel(const Image& image, unsigned int level, void* target, int pitch)
{
	const std::size_t rowSize = GetRowSize(image.eFormat, std::max(image.uiWidth >> level, 1u));
	const unsigned int numRows = GetNumRows(image.eFormat, std::max(image.uiHeight >> level, 1u));
	for (unsigned int row = 0; row < numRows; ++row)
		std::memcpy(static_cast<unsigned char*>(target) + static_cast<std::ptrdiff_t>(row) * pitch,
		            &image.aLevels[level][row * rowSize], rowSize);
}

} // namespace

bool LoadTexture(IDirect3DDevice8* device, const char* fileName, IDirect3DTexture8*& texture)
{
	std::optional<Image> image = LoadImageFile(fileName);
	if (!image)
		return false;
	AddMipmaps(*image);
	const HRESULT result =
	    device->CreateTexture(image->uiWidth, image->uiHeight, static_cast<UINT>(image->aLevels.size()), 0,
	                          static_cast<D3DFORMAT>(image->eFormat), D3DPOOL_MANAGED, &texture);
	if (FAILED(result))
		return false;
	for (unsigned int level = 0; level < image->aLevels.size(); ++level)
	{
		D3DLOCKED_RECT locked = {};
		if (FAILED(texture->LockRect(level, &locked, nullptr, D3DLOCK_NOSYSLOCK)))
			break;
		CopyLevel(*image, level, locked.pBits, locked.Pitch);
		texture->UnlockRect(level);
	}
	return true;
}

} // namespace jpog::terrain

namespace
{

struct WaterVertex // low end
{
	float x;
	float y;
	float z;
	DWORD uiColour;
	float u;
	float v;
};

bool Check(HRESULT result, const char* message)
{
	TRenderD3DInterface::TD3DAssert(result, message);
	return SUCCEEDED(result);
}

bool CreateIndexBuffer(IDirect3DDevice8* device, std::size_t count, IDirect3DIndexBuffer8*& buffer)
{
	SafeRelease(buffer);
	return Check(device->CreateIndexBuffer(static_cast<UINT>(count * sizeof(unsigned short)), D3DUSAGE_WRITEONLY,
	                                       D3DFMT_INDEX16, D3DPOOL_MANAGED, &buffer),
	             "Failure to create an index buffer");
}

bool CreateVertexBuffer(IDirect3DDevice8* device, std::size_t size, IDirect3DVertexBuffer8*& buffer)
{
	SafeRelease(buffer);
	return Check(device->CreateVertexBuffer(static_cast<UINT>(size), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &buffer),
	             "Failure to create a vertex buffer");
}

template <class Buffer> bool FillBuffer(Buffer* buffer, const void* data, std::size_t size)
{
	BYTE* target;
	if (!Check(buffer->Lock(0, 0, &target, 0), "Failure to lock a buffer"))
		return false;
	std::memcpy(target, data, size);
	return Check(buffer->Unlock(), "Failure to unlock a buffer");
}

bool CreateVertexShader(IDirect3DDevice8* device, const unsigned long* declaration, const char* source,
                        unsigned long& shader)
{
	return Check(device->CreateVertexShader(declaration, GetTokens(AssembleShader(source)), &shader, 0),
	             "Failure to create a vertex shader");
}

bool CreatePixelShader(IDirect3DDevice8* device, const char* source, unsigned long& shader)
{
	return Check(device->CreatePixelShader(GetTokens(AssembleShader(source)), &shader),
	             "Failure to create a pixel shader");
}

// Rings of `segments` vertices around the centre, which the water moves with the camera.
std::vector<TVector2> MakeWaterVertices(unsigned int segments, unsigned int rings, float radius, float growth)
{
	std::vector<TVector2> vertices(static_cast<std::size_t>(segments) * rings + 1, TVector2(0.0f, 0.0f));
	const float step = TMath::TWO_PI / static_cast<float>(segments);
	const float ringGrowth = growth * radius;
	auto vertex = vertices.begin() + 1;
	for (unsigned int ring = 1; ring <= rings; ++ring)
	{
		if (ring > 1)
			radius = static_cast<float>(ring - 1) * ringGrowth + radius;
		// Every other ring runs the other way round, as the strip goes to and fro between them.
		const float direction = ring % 2 == 0 ? -1.0f : 1.0f;
		for (unsigned int i = 0; i < segments; ++i, ++vertex)
		{
			// The first ring starts one step further on.
			const float angle = static_cast<float>(ring == 1 ? (i + 1) % segments : i) * step * direction;
			const double cosine = std::cos(static_cast<double>(angle));
			const double sine = std::sin(static_cast<double>(angle));
			*vertex = TVector2(static_cast<float>(cosine * radius), static_cast<float>(sine * radius));
		}
	}
	return vertices;
}

// A triangle strip.
std::vector<unsigned short> MakeWaterIndices(unsigned int segments, unsigned int rings)
{
	std::vector<unsigned short> indices;
	const auto add = [&indices](unsigned int index) { indices.push_back(static_cast<unsigned short>(index)); };
	add(segments);
	for (unsigned int i = 0; i <= segments; ++i)
	{
		add(i);
		if (i != 0 && i % 2 == 0 && i < segments)
		{
			add(i);
			add(0);
		}
	}
	unsigned int outer = segments + 1;
	for (unsigned int ring = 1; ring < rings; ++ring)
	{
		const unsigned int start = ring == 1 ? segments : (ring - 1) * segments + 1;
		add(start);
		for (unsigned int inner = outer; outer <= (ring + 1) * segments; ++outer)
		{
			add(outer);
			add(--inner);
		}
		add(ring * segments + 1);
		add(start);
	}
	return indices;
}

} // namespace

namespace Toshi
{

bool TTerrainShaderHAL::Validate()
{
	if (IsValid())
		return true;
	GetBlendMinMax();
	if (GetRenderer()->GetCurrentDevice() == nullptr)
		return false;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->GetRenderTarget(&m_pScreen);
	device->GetDepthStencilSurface(&m_pScreenDepth);

	for (unsigned int lod = 0; lod < NUM_LODS; ++lod)
	{
		if (!CreateIndexBuffer(device, GetTerrainStrip(lod).aIndices.size(), m_apIndexBuffers[lod]))
			return false;
		for (unsigned int neighbour = lod; neighbour < NUM_LODS; ++neighbour)
			for (unsigned int side = 0; side < NUM_SIDES; ++side)
				if (!CreateIndexBuffer(device, GetTerrainSideStrip(lod, neighbour, side).aIndices.size(),
				                       m_apSideIndexBuffers[lod][neighbour][side]))
					return false;
	}
	for (unsigned int lod = 0; lod < NUM_LODS; ++lod)
	{
		const auto indices = GetTerrainStrip(lod).aIndices;
		if (!FillBuffer(m_apIndexBuffers[lod], indices.data(), indices.size_bytes()))
			return false;
		for (unsigned int neighbour = lod; neighbour < NUM_LODS; ++neighbour)
		{
			for (unsigned int side = 0; side < NUM_SIDES; ++side)
			{
				const auto sideIndices = GetTerrainSideStrip(lod, neighbour, side).aIndices;
				if (!FillBuffer(m_apSideIndexBuffers[lod][neighbour][side], sideIndices.data(),
				                sideIndices.size_bytes()))
					return false;
			}
		}
	}

	if (IsHighEndTerrain())
	{
		if (!CreateVertexShader(device, SHADERDECL, VERTEX_SHADER, m_uiVertexShader) ||
		    !::CreatePixelShader(device, PIXEL_SHADER, m_uiPixelShader) ||
		    !::CreatePixelShader(device, ENV_MAP_PIXEL_SHADER, m_uiEnvMapPixelShader) ||
		    !CreateVertexShader(device, SHADERDECL, TEXTURE_VERTEX_SHADER, m_uiTextureVertexShader) ||
		    !::CreatePixelShader(device, TEXTURE_PIXEL_SHADER, m_uiTexturePixelShader))
			return false;
		LoadVolumeTextures();
		LoadMasks(device);
		if (!CreateVertexShader(device, SKYSHADERDECL, SKY_VERTEX_SHADER, m_uiSkyVertexShader) ||
		    !::CreatePixelShader(device, SKY_PIXEL_SHADER, m_uiSkyPixelShader))
			return false;
		SetSkySize(m_uiSkySegments, m_uiSkyRows, m_fSkyHeight, m_fSkyRadius);
		CreateTerrainTextureRenderTargets();
	}
	else
	{
		// Direct3D draws this without shaders. The numbers are the formats of the vertices.
		m_uiVertexShader = IsTerrainDetailPass() ? D3DFVF_XYZ | D3DFVF_TEX2 : D3DFVF_XYZ | D3DFVF_TEX1;
		m_uiPixelShader = 0;
		m_uiEnvMapPixelShader = 0;
		m_uiTextureVertexShader = m_uiVertexShader;
		m_uiTexturePixelShader = 0;
		m_uiSkyVertexShader = D3DFVF_XYZ | D3DFVF_TEX1;
		m_uiSkyPixelShader = 0;
		CreateLowEndTextures_TerrainSky();
		SetSkySize(m_uiSkySegments, m_uiSkyRows, m_fSkyHeight, m_fSkyRadius);
	}

	GetTexAddrCaps();
	if (IsHighEndWater())
	{
		if (!CreateVertexShader(device, WATERSHADERDECL, WATER_VERTEX_SHADER, m_uiWaterVertexShader) ||
		    !::CreatePixelShader(device, WATER_PIXEL_SHADER, m_uiWaterPixelShader) ||
		    !::CreatePixelShader(device, NOISE_PIXEL_SHADER, m_uiNoisePixelShader))
			return false;
		if (!GenerateNormalInit(256, 256))
			EnableHighEndWater(false);
	}
	if (!IsHighEndWater())
		CreateLowEndTextures_Water();
	CreateWaterMesh(IsHighEndWater());
	return TResource::Validate();
}

void TTerrainShaderHAL::Invalidate()
{
	if (!IsValid())
		return;
	DestroyShaders();
	SafeRelease(m_pGridVertexBuffer);
	SafeRelease(m_pWaterVertexBuffer);
	for (unsigned int lod = 0; lod < NUM_LODS; ++lod)
	{
		SafeRelease(m_apIndexBuffers[lod]);
		for (unsigned int neighbour = lod; neighbour < NUM_LODS; ++neighbour)
			for (IDirect3DIndexBuffer8*& buffer : m_apSideIndexBuffers[lod][neighbour])
				SafeRelease(buffer);
	}
	SafeRelease(m_pQuadVertexBuffer);
	SafeRelease(m_pScreen);
	SafeRelease(m_pScreenDepth);
	SafeRelease(m_pWaterTargetDepth);
	SafeRelease(m_pTerrainTexture);
	SafeRelease(m_pTerrainTextureSurface);
	SafeRelease(m_pDropletTexture);
	SafeRelease(m_pNoiseTexture);
	DestroyTextureRenderTargets();
	for (IDirect3DVolumeTexture8*& texture : m_apVolumeTextures)
		SafeRelease(texture);
	for (IDirect3DTexture8*& texture : m_apWaterTextures)
		SafeRelease(texture);
	SafeRelease(m_pLowEndTerrainTexture);
	SafeRelease(m_pDetailTexture);
	SafeRelease(m_pSkyColoursTexture);
	// The original forgets these.
	ReleaseMasks();
	SafeRelease(m_pSkyVertexBuffer);
	SafeRelease(m_pSkyIndexBuffer);
	TResource::Invalidate();
}

// ---------------------------------------------------------------------------------------------
// GPU programs
// ---------------------------------------------------------------------------------------------

void TTerrainShaderHAL::CreateShaders()
{
	if (!IsCreated() || !IsHighEndTerrain())
		return;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	CreateVertexShader(device, SHADERDECL, VERTEX_SHADER, m_uiVertexShader);
	::CreatePixelShader(device, PIXEL_SHADER, m_uiPixelShader);
	::CreatePixelShader(device, ENV_MAP_PIXEL_SHADER, m_uiEnvMapPixelShader);
	CreateVertexShader(device, SHADERDECL, TEXTURE_VERTEX_SHADER, m_uiTextureVertexShader);
	::CreatePixelShader(device, TEXTURE_PIXEL_SHADER, m_uiTexturePixelShader);
	CreateVertexShader(device, SKYSHADERDECL, SKY_VERTEX_SHADER, m_uiSkyVertexShader);
	::CreatePixelShader(device, SKY_PIXEL_SHADER, m_uiSkyPixelShader);
	if (!IsHighEndWater())
		return;
	CreateVertexShader(device, WATERSHADERDECL, WATER_VERTEX_SHADER, m_uiWaterVertexShader);
	::CreatePixelShader(device, WATER_PIXEL_SHADER, m_uiWaterPixelShader);
	::CreatePixelShader(device, NOISE_PIXEL_SHADER, m_uiNoisePixelShader);
	CreateVertexShader(device, BUMPVSHADERDECL, WATER_STEP_VERTEX_SHADER, m_uiWaterStepVertexShader);
	::CreatePixelShader(device, BLUR_PIXEL_SHADER, m_uiBlurPixelShader);
	::CreatePixelShader(device, STEP1_PIXEL_SHADER, m_uiStep1PixelShader);
	::CreatePixelShader(device, STEP2_PIXEL_SHADER, m_uiStep2PixelShader);
	::CreatePixelShader(device, NORMAL_MAP_PIXEL_SHADER, m_uiNormalMapPixelShader);
}

void TTerrainShaderHAL::DestroyShaders()
{
	if (IsHighEndTerrain())
	{
		DelVertexShader(&m_uiTextureVertexShader);
		DelVertexShader(&m_uiVertexShader);
		DelVertexShader(&m_uiSkyVertexShader);
		DelPixelShader(&m_uiTexturePixelShader);
		DelPixelShader(&m_uiPixelShader);
		DelPixelShader(&m_uiEnvMapPixelShader);
		DelPixelShader(&m_uiSkyPixelShader);
	}
	if (IsHighEndWater())
	{
		DelVertexShader(&m_uiWaterVertexShader);
		DelPixelShader(&m_uiWaterPixelShader);
		DelPixelShader(&m_uiNoisePixelShader);
		DelVertexShader(&m_uiWaterStepVertexShader);
		DelPixelShader(&m_uiBlurPixelShader);
		DelPixelShader(&m_uiStep1PixelShader);
		DelPixelShader(&m_uiStep2PixelShader);
		DelPixelShader(&m_uiNormalMapPixelShader);
	}
}

void TTerrainShaderHAL::DelVertexShader(unsigned long* shader)
{
	if (*shader != NO_SHADER)
		GetRenderer()->GetD3DDevice()->DeleteVertexShader(*shader);
	*shader = NO_SHADER;
}

void TTerrainShaderHAL::DelPixelShader(unsigned long* shader)
{
	DeletePixelShader(GetRenderer()->GetD3DDevice(), *shader);
}

// ---------------------------------------------------------------------------------------------
// Render targets
// ---------------------------------------------------------------------------------------------

bool TTerrainShaderHAL::CreateTextureRenderTargets(int width, int height)
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	IDirect3DSurface8* oldTarget = nullptr;
	IDirect3DSurface8* oldDepth = nullptr;
	device->GetRenderTarget(&oldTarget);
	device->GetDepthStencilSurface(&oldDepth);
	for (unsigned int i = 0; i < NUM_WATER_TARGETS; ++i)
	{
		SafeRelease(m_apWaterTargetSurfaces[i]);
		SafeRelease(m_apWaterTargets[i]);
	}

	const auto create = [&]
	{
		for (int i = 0; i < static_cast<int>(NUM_WATER_TARGETS); ++i)
		{
			const D3DFORMAT format = i == m_iWaterTargetEnvMap ? D3DFMT_R5G6B5 : D3DFMT_A8R8G8B8;
			if (FAILED(device->CreateTexture(static_cast<UINT>(width), static_cast<UINT>(height), 1,
			                                 D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &m_apWaterTargets[i])) ||
			    FAILED(m_apWaterTargets[i]->GetSurfaceLevel(0, &m_apWaterTargetSurfaces[i])) ||
			    FAILED(device->SetRenderTarget(m_apWaterTargetSurfaces[i], nullptr)))
				return false;
		}
		SafeRelease(m_pWaterTargetDepth);
		return SUCCEEDED(device->CreateDepthStencilSurface(static_cast<UINT>(width), static_cast<UINT>(height),
		                                                   D3DFMT_D16, 0, &m_pWaterTargetDepth)) &&
		       SUCCEEDED(device->SetRenderTarget(oldTarget, oldDepth));
	};
	const bool created = create();
	SafeRelease(oldTarget);
	SafeRelease(oldDepth);
	return created;
}

void TTerrainShaderHAL::DestroyTextureRenderTargets()
{
	for (unsigned int i = 0; i < NUM_WATER_TARGETS; ++i)
	{
		SafeRelease(m_apWaterTargetSurfaces[i]);
		SafeRelease(m_apWaterTargets[i]);
	}
	SafeRelease(m_pWaterTargetDepth);
}

bool TTerrainShaderHAL::CreateTerrainTextureRenderTargets()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (!IsHighEndTerrain())
	{
		CreateLowEndTextures_TerrainSky();
		D3DSURFACE_DESC8 description;
		if (m_pSkyColoursTexture != nullptr && m_pSkyColoursTexture->GetLevelDesc(0, &description) == S_OK)
		{
			D3DLOCKED_RECT locked;
			m_pSkyColoursTexture->LockRect(0, &locked, nullptr, 0);
			std::memcpy(locked.pBits, m_auiSkyColours, sizeof(m_auiSkyColours));
			m_pSkyColoursTexture->UnlockRect(0);
		}
		return true;
	}

	IDirect3DSurface8* oldTarget = nullptr;
	IDirect3DSurface8* oldDepth = nullptr;
	device->GetRenderTarget(&oldTarget);
	device->GetDepthStencilSurface(&oldDepth);
	SafeRelease(m_pTerrainTextureSurface);
	SafeRelease(m_pTerrainTexture);
	const bool created = SUCCEEDED(device->CreateTexture(512, 512, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
	                                                     D3DPOOL_DEFAULT, &m_pTerrainTexture)) &&
	                     SUCCEEDED(m_pTerrainTexture->GetSurfaceLevel(0, &m_pTerrainTextureSurface));
	if (created)
	{
		device->SetRenderTarget(m_pTerrainTextureSurface, nullptr);
		device->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);
		device->SetRenderTarget(oldTarget, oldDepth);
	}
	SafeRelease(oldTarget);
	SafeRelease(oldDepth);
	if (created)
		CreateTextureRenderTargets(256, 256);
	return created;
}

void TTerrainShaderHAL::DestroyTerrainTextureRenderTargets()
{
	if (IsHighEndTerrain())
		DestroyTextureRenderTargets();
	SafeRelease(m_pTerrainTextureSurface);
	SafeRelease(m_pTerrainTexture);
	SafeRelease(m_pLowEndTerrainTexture);
	SafeRelease(m_pDetailTexture);
	SafeRelease(m_pSkyColoursTexture);
}

// ---------------------------------------------------------------------------------------------
// Meshes
// ---------------------------------------------------------------------------------------------

void TTerrainShaderHAL::SetSkySize(unsigned int segments, unsigned int rows, float height, float radius)
{
	m_uiSkySegments = segments;
	m_uiSkyRows = rows;
	m_fSkyHeight = height;
	m_fSkyRadius = radius;
	InitSkyMesh(segments, rows, height, radius, IsHighEndTerrain(), m_uiNumSkyVertices, m_uiNumSkyIndices);
}

void TTerrainShaderHAL::SetWaterSize(unsigned int segments, unsigned int rings, float radius, float growth)
{
	m_uiWaterSegments = segments;
	m_uiWaterRings = rings;
	m_fWaterRadius = radius;
	m_fWaterGrowth = growth;
	CreateWaterMesh(IsHighEndWater());
}

bool TTerrainShaderHAL::CreateWaterMesh(bool highEnd)
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	const std::vector<TVector2> vertices =
	    MakeWaterVertices(m_uiWaterSegments, m_uiWaterRings, m_fWaterRadius, m_fWaterGrowth);
	const std::vector<unsigned short> indices = MakeWaterIndices(m_uiWaterSegments, m_uiWaterRings);
	const std::span<const TerrainGridVertex> grid = GetTerrainGrid();
	if (!CreateVertexBuffer(device, grid.size_bytes(), m_pGridVertexBuffer))
		return false;
	m_uiNumWaterVertices = static_cast<unsigned int>(vertices.size());
	if (!CreateVertexBuffer(device, vertices.size() * (highEnd ? sizeof(TVector2) : sizeof(WaterVertex)),
	                        m_pWaterVertexBuffer))
		return false;
	m_uiNumWaterIndices = static_cast<unsigned int>(indices.size());
	if (!CreateIndexBuffer(device, indices.size(), m_pWaterIndexBuffer))
		return false;

	if (!FillBuffer(m_pGridVertexBuffer, grid.data(), grid.size_bytes()))
		return false;
	if (highEnd)
	{
		if (!FillBuffer(m_pWaterVertexBuffer, vertices.data(), vertices.size() * sizeof(TVector2)))
			return false;
	}
	else
	{
		std::vector<WaterVertex> lowEnd;
		for (const TVector2& vertex : vertices)
			lowEnd.push_back(
			    {vertex.x, 0.0f, vertex.y, 0xB0FFFFFF, vertex.x * (1.0f / 35.0f), vertex.y * (1.0f / 35.0f)});
		if (!FillBuffer(m_pWaterVertexBuffer, lowEnd.data(), lowEnd.size() * sizeof(WaterVertex)))
			return false;
	}
	return FillBuffer(m_pWaterIndexBuffer, indices.data(), indices.size() * sizeof(unsigned short));
}

// ---------------------------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------------------------

bool TTerrainShaderHAL::LoadVolumeTextures()
{
	struct VolumeTexture
	{
		const char* pName;
		unsigned int uiSize;
	};
	static constexpr VolumeTexture TEXTURES[] = {{".\\Data\\Terrain\\rbase", 128},
	                                             {".\\Data\\Terrain\\gbase", 128},
	                                             {".\\Data\\Terrain\\rdetail", 128},
	                                             {".\\Data\\Terrain\\gdetail", 128}};
	constexpr unsigned int NUM_SLICES = 8; // kinds of ground
	constexpr unsigned int NUM_LEVELS = 4;

	if (GetRenderer() == nullptr)
		return false;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	for (unsigned int i = 0; i < 4; ++i)
	{
		const auto& [name, size] = TEXTURES[i];
		D3DCAPS8 caps;
		device->GetDeviceCaps(&caps);
		m_bVolumeTextureMipping = (caps.VolumeTextureFilterCaps & D3D8PTFILTERCAPS_MIPFLINEAR) != 0;
		if (!Check(device->CreateVolumeTexture(size, size, NUM_SLICES, m_bVolumeTextureMipping ? NUM_LEVELS : 0, 0,
		                                       D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &m_apVolumeTextures[i]),
		           "Failure to create a volume texture"))
			continue;
		for (unsigned int level = 0; level < (m_bVolumeTextureMipping ? NUM_LEVELS : 1); ++level)
		{
			D3DLOCKED_BOX locked;
			if (!Check(m_apVolumeTextures[i]->LockBox(level, &locked, nullptr, 0), "Failure to lock a volume texture"))
				continue;
			for (unsigned int slice = 0; slice < NUM_SLICES >> level; ++slice)
			{
				TCString fileName;
				if (level == 0)
					fileName.Format("%s_%u.tga", name, slice);
				else
					fileName.Format("%s_%u_%u.tga", name, slice, level);
				// The original crashes if a file is missing.
				const std::optional<Image> image = LoadImageFile(fileName.GetString(0));
				if (image && image->eFormat == PixelFormat::A8R8G8B8 && image->uiWidth == size >> level &&
				    image->uiHeight == size >> level)
					CopyLevel(*image, 0, static_cast<BYTE*>(locked.pBits) + slice * locked.SlicePitch, locked.RowPitch);
			}
			m_apVolumeTextures[i]->UnlockBox(level);
		}
	}
	return true;
}

bool TTerrainShaderHAL::GetLowEndTerrainCaps()
{
	if (IDirect3DDevice8* device = GetRenderer()->GetD3DDevice())
	{
		D3DCAPS8 caps;
		device->GetDeviceCaps(&caps);
		m_uiMaxTextureWidth = caps.MaxTextureWidth;
		m_uiMaxTextureHeight = caps.MaxTextureHeight;
		const unsigned int size = std::min({m_uiMaxTextureWidth, m_uiMaxTextureHeight, 1024u});
		m_iTerrainTextureSizeLog2 = std::bit_width(size) - 1;
		m_uiTerrainTextureSize = std::bit_floor(size);
		m_fTexelsPerUnit = static_cast<float>(m_uiTerrainTextureSize) * (1.0f / 1024.0f);
	}
	return false;
}

bool TTerrainShaderHAL::CreateLowEndTextures_TerrainSky()
{
	struct Format
	{
		D3DFORMAT eFormat;
		bool bAlpha;
		LOWENDFORMAT eLowEndFormat;
		const char* pName;
	};
	static constexpr Format FORMATS[] = {
	    {D3DFMT_A1R5G5B5, true, LOWENDFORMAT_1555, "1555"},  {D3DFMT_A4R4G4B4, true, LOWENDFORMAT_4444, "4444"},
	    {D3DFMT_R5G6B5, false, LOWENDFORMAT_565, "565"},     {D3DFMT_X1R5G5B5, false, LOWENDFORMAT_1555, "1555"},
	    {D3DFMT_X4R4G4B4, false, LOWENDFORMAT_4444, "4444"},
	};

	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	GetLowEndTerrainCaps();
	SafeRelease(m_pLowEndTerrainTexture);
	SafeRelease(m_pDetailTexture);
	SafeRelease(m_pSkyColoursTexture);
	for (const Format& format : FORMATS)
	{
		if (FAILED(device->CreateTexture(m_uiTerrainTextureSize, m_uiTerrainTextureSize, 1, 0, format.eFormat,
		                                 D3DPOOL_MANAGED, &m_pLowEndTerrainTexture)))
			continue;
		m_bLowEndAlpha = format.bAlpha;
		m_iLowEndFormat = format.eLowEndFormat;
		TCString fileName;
		fileName.Format(".\\Data\\Terrain\\skycols%s.dds", format.pName);
		const bool sky = LoadTexture(device, fileName.GetString(0), m_pSkyColoursTexture);
		if (!IsTerrainDetailPass())
			return sky;
		fileName.Format(".\\Data\\Terrain\\detail%s.dds", format.pName);
		if (!LoadTexture(device, fileName.GetString(0), m_pDetailTexture))
			EnableTerrainDetailPass(false);
		return true;
	}
	TRenderD3DInterface::TD3DAssert(E_FAIL, "Failure to create low end textures");
	return false;
}

bool TTerrainShaderHAL::CreateLowEndTextures_Water()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	GetLowEndTerrainCaps();
	for (IDirect3DTexture8*& texture : m_apWaterTextures)
		SafeRelease(texture);
	// All in the first format that the graphics card can.
	for (const char* format : {"1555", "4444", "565"})
	{
		bool loaded = true;
		for (unsigned int i = 0; i < NUM_WATER_TEXTURES && loaded; ++i)
		{
			TCString fileName;
			fileName.Format(".\\Data\\Terrain\\t_water%04u_%s.dds", i, format);
			SafeRelease(m_apWaterTextures[i]);
			loaded = LoadTexture(device, fileName.GetString(0), m_apWaterTextures[i]);
		}
		if (loaded)
			return true;
	}
	return false;
}

namespace
{

// Truncates each channel; `scale` is the highest value plus a half.
unsigned short PackColour(const TVector3& colour, float redScale, int redShift, float greenScale, int greenShift,
                          float blueScale)
{
	return static_cast<unsigned short>(static_cast<int>(colour.x * redScale) << redShift |
	                                   static_cast<int>(colour.y * greenScale) << greenShift |
	                                   static_cast<int>(colour.z * blueScale));
}

} // namespace

unsigned short TTerrainShaderHAL::ConvertToR5G6B5(const TVector3& colour)
{
	return PackColour(colour, 31.5f, 11, 63.5f, 5, 31.5f);
}

unsigned short TTerrainShaderHAL::ConvertToA1R5G5B5(const TVector3& colour)
{
	return PackColour(colour, 31.5f, 10, 31.5f, 5, 31.5f);
}

unsigned short TTerrainShaderHAL::ConvertToA4R4G4B4(const TVector3& colour)
{
	return PackColour(colour, 15.5f, 8, 15.5f, 4, 15.5f);
}

void TTerrainShaderHAL::SetLowEndSkyCols(const TVector3& colour0, const TVector3& colour1, const TVector3& colour2,
                                         const TVector3& colour3)
{
	D3DSURFACE_DESC8 description;
	if (m_pSkyColoursTexture == nullptr || m_pSkyColoursTexture->GetLevelDesc(0, &description) != S_OK)
		return;
	unsigned short (TTerrainShaderHAL::*convert)(const TVector3&);
	switch (static_cast<DWORD>(description.Format))
	{
	case D3DFMT_R5G6B5:
		convert = &TTerrainShaderHAL::ConvertToR5G6B5;
		break;
	case D3DFMT_A1R5G5B5:
		convert = &TTerrainShaderHAL::ConvertToA1R5G5B5;
		break;
	case D3DFMT_A4R4G4B4:
		convert = &TTerrainShaderHAL::ConvertToA4R4G4B4;
		break;
	default:
		return;
	}
	const TVector3* const colours[] = {&colour0, &colour1, &colour2, &colour3};
	std::transform(std::begin(colours), std::end(colours), m_auiSkyColours,
	               [&](const TVector3* colour) { return (this->*convert)(*colour); });
	D3DLOCKED_RECT locked;
	m_pSkyColoursTexture->LockRect(0, &locked, nullptr, 0);
	std::memcpy(locked.pBits, m_auiSkyColours, sizeof(m_auiSkyColours));
	m_pSkyColoursTexture->UnlockRect(0);
}

// ---------------------------------------------------------------------------------------------
// What the graphics card can do
// ---------------------------------------------------------------------------------------------

bool TTerrainShaderHAL::GetTexAddrCaps()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (device == nullptr)
		return false;
	D3DCAPS8 caps;
	device->GetDeviceCaps(&caps);
	// The original takes the bits of the abilities for modes. So this is a border, not a clamp.
	m_uiClampAddressMode =
	    (caps.TextureAddressCaps & D3D8PTADDRESSCAPS_CLAMP) != 0 ? D3DTADDRESS_BORDER : D3DTADDRESS_WRAP;
	m_uiEnvMapAddressMode =
	    (caps.TextureAddressCaps & D3D8PTADDRESSCAPS_MIRROR) != 0 ? D3DTADDRESS_MIRROR : m_uiClampAddressMode;
	return true;
}

void TTerrainShaderHAL::GetBlendMinMax()
{
	TRenderAdapter* adapter = GetRenderer()->GetCurrentDevice()->GetMode()->GetAdapter();
	if (adapter->GetDescription().CompareNoCase("RADEON 8500 / RADEON 8500LE", -1) == 0)
	{
		m_fMinBlend = 0.005f;
		m_fMaxBlend = 0.99995f;
	}
}

} // namespace Toshi
