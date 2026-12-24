// The water of the terrain shader. Low end shows a film of 32 pictures. High end simulates waves in a texture: each
// step blurs the heights, adds drops, and moves the heights by their differences to the neighbours; then the normals of
// the surface bend the reflection.

#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/renderd3d/ShaderHelpers.h"
#include "toshi/renderd3d/TRenderContextD3D.h"
#include "toshi/terrainshader/TTerrainShaderHAL.h"
#include "toshi/terrainshader/TerrainGpuPrograms.h"
#include "toshi/terrainshader/TerrainShaderParts.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

using namespace jpog;
using namespace jpog::terrain;
using namespace Toshi;

namespace
{

// Vertex shader constants of the simulation.
constexpr DWORD CONSTANT_QUAD = 2;
constexpr DWORD CONSTANT_STEP_NUMBERS = 29;
constexpr DWORD CONSTANT_STEP_UP = 31;
constexpr DWORD CONSTANT_OFFSETS = 60;
// Vertex shader constants of the drawing.
constexpr DWORD CONSTANT_REFLECTION = 4; // from world to texture coordinates of the reflection
constexpr DWORD CONSTANT_WATER_CAMERA = 9;
constexpr DWORD CONSTANT_WATER_VIEW = 13;
constexpr DWORD CONSTANT_WATER_AIR = 16;
constexpr DWORD CONSTANT_ONES = 8;

constexpr DWORD CLEAR_HEIGHTS = 0x80808080; // flat water

struct QuadVertex
{
	float x;
	float y;
	float z;
	float u;
	float v;
};

unsigned int g_uiWaterFrame = 0; // of the low-end film
float g_fBumpAngle = 0.0f;
float g_fLastTimeDelta = 1.0f / 30.0f;

// 0 to 1
float GetRandom()
{
	return static_cast<float>(std::rand()) * (1.0f / 32767.0f);
}

TMatrix44 MakeScaling(float x, float y, float z)
{
	return TMatrix44(x, 0.0f, 0.0f, 0.0f, 0.0f, y, 0.0f, 0.0f, 0.0f, 0.0f, z, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
}

// From D3DX, like the next one.
TMatrix44 MakeLookAt(const TVector3& eye, const TVector3& at, const TVector3& up)
{
	const auto subtract = [](const TVector3& a, const TVector3& b)
	{ return TVector3(a.x - b.x, a.y - b.y, a.z - b.z); };
	const auto cross = [](const TVector3& a, const TVector3& b)
	{ return TVector3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); };
	const auto normalise = [](const TVector3& a)
	{
		const float length2 = a.x * a.x + a.y * a.y + a.z * a.z;
		if (TMath::Abs(length2 - 1.0f) <= 1e-05f)
			return a;
		const float scale = 1.0f / TMath::Sqrt(length2);
		return TVector3(a.x * scale, a.y * scale, a.z * scale);
	};
	const auto dot = [](const TVector3& a, const TVector3& b) { return a.y * b.y + a.x * b.x + a.z * b.z; };
	const TVector3 z = normalise(subtract(at, eye));
	const TVector3 x = normalise(cross(up, z));
	const TVector3 y = cross(z, x);
	return TMatrix44(x.x, y.x, z.x, 0.0f, x.y, y.y, z.y, 0.0f, x.z, y.z, z.z, 0.0f, -dot(x, eye), -dot(y, eye),
	                 -dot(z, eye), 1.0f);
}

TMatrix44 MakeOrthographic(float width, float height, float nearPlane, float farPlane)
{
	const float depth = 1.0f / (farPlane - nearPlane);
	return TMatrix44(2.0f / width, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f / height, 0.0f, 0.0f, 0.0f, 0.0f, depth, 0.0f, 0.0f,
	                 0.0f, -(depth * nearPlane), 1.0f);
}

// A square seen from the front, `size` big, with (x, y) in the middle.
TMatrix44 MakeQuadMatrix(float x, float y, float viewSize, float size)
{
	const TMatrix44 view = MakeLookAt(TVector3(0.0f, 0.0f, -5.0f), TVector3(x, y, 0.0f), TVector3(0.0f, 1.0f, 0.0f));
	return MultiplyLikeD3DX(MakeScaling(size, size, 1.0f),
	                        MultiplyLikeD3DX(view, MakeOrthographic(viewSize, viewSize, 0.2f, 20.0f)));
}

void SetPixelConstant(IDirect3DDevice8* device, DWORD index, const TVector4& value)
{
	device->SetPixelShaderConstant(index, &value, 1);
}

void SetTextures(IDirect3DDevice8* device, IDirect3DTexture8* t0, IDirect3DTexture8* t1, IDirect3DTexture8* t2,
                 IDirect3DTexture8* t3)
{
	device->SetTexture(0, t0);
	device->SetTexture(1, t1);
	device->SetTexture(2, t2);
	device->SetTexture(3, t3);
}

void DrawQuad(IDirect3DDevice8* device)
{
	device->DrawPrimitive(D3DPT_TRIANGLEFAN, 0, 2);
}

template <class List> void AddDrop(List& drops, float x, float y, float size)
{
	if (drops.iCount == drops.iCapacity)
	{
		const int capacity = std::max(drops.iCount + 1, drops.iCapacity + drops.iGrow);
		auto* grown = static_cast<TVector3*>(tmalloc(capacity * static_cast<int>(sizeof(TVector3)), nullptr, -1));
		std::copy_n(drops.pDrops, drops.iCount, grown);
		tfree(drops.pDrops);
		drops.pDrops = grown;
		drops.iCapacity = capacity;
	}
	drops.pDrops[drops.iCount++] = TVector3(x, y, size);
}

template <class List> void DrawDrops(IDirect3DDevice8* device, List& drops, const TMatrix44& quadMatrix)
{
	for (int i = 0; i < drops.iCount; ++i)
	{
		const TVector3& drop = drops.pDrops[i];
		SetMatrix(device, CONSTANT_QUAD, MakeQuadMatrix((drop.x - 0.5f) * 2.0f, (drop.y - 0.5f) * 2.0f, 2.0f, drop.z));
		DrawQuad(device);
	}
	device->SetVertexShaderConstant(CONSTANT_QUAD, &quadMatrix, 4);
	tfree(drops.pDrops);
	drops.pDrops = nullptr;
	drops.iCapacity = 0;
	drops.iCount = 0;
}

// Calls `add` for a random drop, and for its copies at the opposite edges, as the texture repeats.
template <class Add> void AddRandomDrop(float minSize, float maxSize, Add add)
{
	const float size = GetRandom() * (maxSize - minSize) + minSize;
	const float x = GetRandom();
	const float y = GetRandom();
	add(x, y, size);
	const auto getCopy = [size](float place)
	{
		if (place < 0.5f * size)
			return 1.0f;
		return place > -0.5f * size + 1.0f ? -1.0f : 0.0f;
	};
	const float copyX = getCopy(x);
	const float copyY = getCopy(y);
	if (copyX != 0.0f)
		add(x + copyX, y, size);
	if (copyY != 0.0f)
		add(x, y + copyY, size);
	if (copyX != 0.0f && copyY != 0.0f)
		add(x + copyX, y + copyY, size);
}

} // namespace

namespace Toshi
{

// ---------------------------------------------------------------------------------------------
// The simulation
// ---------------------------------------------------------------------------------------------

bool TTerrainShaderHAL::GenerateNormalInit(int width, int height)
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (!CreateTextureRenderTargets(width, height))
		return false;
	SafeRelease(m_pDropletTexture);
	SafeRelease(m_pNoiseTexture);
	LoadTexture(device, ".\\Data\\Terrain\\Droplet.tga", m_pDropletTexture);
	LoadTexture(device, ".\\Data\\Terrain\\Noise.tga", m_pNoiseTexture);
	m_bUnknown3B1 = true;
	m_iWaterTargetNormals = 3;
	m_iWaterTargetEnvMap = 4;
	m_iWaterState = 0;
	m_fDamping = 0.98f;
	m_fBlurWeight = 0.17f;
	m_fVelocityScale = 0.5f;
	m_fForceScale = 0.5f;
	m_fBlurDistance = 0.11f;
	m_fNormalScale = 0.53f;
	m_oBlurBias = TVector2(0.0f, 0.0f);
	m_fDropletFrequency = 0.0f;
	m_fWindY = 0.0f;
	m_fWindX = 0.0f;
	m_fDropletMinSize = 0.07f;
	m_fDropletMaxSize = 0.15f;
	m_fNoiseFrequency = 0.175f;
	m_fNoiseMinSize = 0.3f;
	m_fNoiseMaxSize = 0.46f;

	const auto createPixelShader = [device](const char* source, unsigned long& shader)
	{ return SUCCEEDED(device->CreatePixelShader(GetTokens(AssembleShader(source)), &shader)); };
	if (FAILED(device->CreateVertexShader(BUMPVSHADERDECL, GetTokens(AssembleShader(WATER_STEP_VERTEX_SHADER)),
	                                      &m_uiWaterStepVertexShader, 0)) ||
	    !createPixelShader(BLUR_PIXEL_SHADER, m_uiBlurPixelShader) ||
	    !createPixelShader(STEP1_PIXEL_SHADER, m_uiStep1PixelShader) ||
	    !createPixelShader(STEP2_PIXEL_SHADER, m_uiStep2PixelShader) ||
	    !createPixelShader(NORMAL_MAP_PIXEL_SHADER, m_uiNormalMapPixelShader))
		return false;

	m_oWaterConstants = TVector4(0.0f, 0.5f, 1.0f, 2.0f);
	static constexpr QuadVertex QUAD[] = {{-1.0f, -1.0f, 0.0f, 0.0f, 1.0f},
	                                      {1.0f, -1.0f, 0.0f, 1.0f, 1.0f},
	                                      {1.0f, 1.0f, 0.0f, 1.0f, 0.0f},
	                                      {-1.0f, 1.0f, 0.0f, 0.0f, 0.0f}};
	SafeRelease(m_pQuadVertexBuffer);
	BYTE* target;
	if (FAILED(
	        device->CreateVertexBuffer(sizeof(QUAD), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &m_pQuadVertexBuffer)) ||
	    FAILED(m_pQuadVertexBuffer->Lock(0, sizeof(QUAD), &target, 0)))
		return false;
	std::memcpy(target, QUAD, sizeof(QUAD));
	m_pQuadVertexBuffer->Unlock();

	m_oQuadMatrix.Transpose(MakeQuadMatrix(0.0f, 0.0f, 4.0f, 2.0f));
	m_iWaterTargetWidth = width;
	m_iWaterTargetHeight = height;
	CreateUVOffsets(width, height);
	m_iWaterTargetOld = 0;
	m_pWaterSource = m_apWaterTargets[0];
	m_iWaterTargetForces = 1;
	m_iWaterTargetNew = 2;
	m_iWaterTargetNormals = 3;
	for (const int i : {m_iWaterTargetNew, m_iWaterTargetOld, m_iWaterTargetEnvMap})
		if (FAILED(device->SetRenderTarget(m_apWaterTargetSurfaces[i], nullptr)) ||
		    FAILED(device->Clear(0, nullptr, D3DCLEAR_TARGET, CLEAR_HEIGHTS, 1.0f, 0)))
			return false;
	device->SetRenderTarget(m_pScreen, m_pScreenDepth);
	return true;
}

void TTerrainShaderHAL::CreateUVOffsets(int width, int height)
{
	const float x = 1.0f / static_cast<float>(width);
	const float y = 1.0f / static_cast<float>(height);
	m_oTexelSize = TVector2(x, y);
	const float centreX = x * 0.5f;
	const float centreY = 0.5f * y;
	const auto set = [&](OFFSETS offsets, unsigned int sample, float offsetX, float offsetY, float scale, bool wind)
	{
		m_aOffsets[offsets][sample] = TVector4(offsetX * scale + (wind ? m_fWindX : 0.0f) + centreX,
		                                       offsetY * scale + (wind ? m_fWindY : 0.0f) + centreY, 0.0f, 0.0f);
	};
	for (unsigned int i = 0; i < 4; ++i)
		set(OFFSETS_NEAREST, i, 0.0f, 0.0f, 1.0f, false);
	set(OFFSETS_STEP1, 0, 0.0f, 0.0f, 1.5f, true);
	set(OFFSETS_STEP1, 1, -x, -y, 1.5f, true);
	set(OFFSETS_STEP1, 2, x, -y, 1.5f, true);
	set(OFFSETS_STEP1, 3, x, y, 1.5f, true);
	set(OFFSETS_STEP2, 0, 0.0f, 0.0f, 1.5f, false);
	set(OFFSETS_STEP2, 1, -x, y, 1.5f, true);
	set(OFFSETS_STEP2, 2, 0.0f, 0.0f, 1.5f, false);
	set(OFFSETS_STEP2, 3, 0.0f, 0.0f, 1.5f, false);
	set(OFFSETS_NEIGHBOURS, 0, -x, 0.0f, 1.0f, false);
	set(OFFSETS_NEIGHBOURS, 1, x, 0.0f, 1.0f, false);
	set(OFFSETS_NEIGHBOURS, 2, 0.0f, y, 1.0f, false);
	set(OFFSETS_NEIGHBOURS, 3, 0.0f, -y, 1.0f, false);
	CreateUVBlurOffsets();
}

void TTerrainShaderHAL::CreateUVBlurOffsets()
{
	const float centreX = 0.5f * m_oTexelSize.x + m_oBlurBias.x;
	const float centreY = 0.5f * m_oTexelSize.y + m_oBlurBias.y;
	const auto set = [&](unsigned int sample, float x, float y)
	{
		m_aOffsets[OFFSETS_BLUR][sample] =
		    TVector4(x * m_fBlurDistance + centreX, y * m_fBlurDistance + centreY, 0.0f, 0.0f);
	};
	set(0, 0.0f, -m_oTexelSize.y);
	set(1, m_oTexelSize.x, 0.0f);
	set(2, 0.0f, m_oTexelSize.y);
	set(3, -m_oTexelSize.x, 0.0f);
}

void TTerrainShaderHAL::SetOffsets(int offsets)
{
	GetRenderer()->GetD3DDevice()->SetVertexShaderConstant(CONSTANT_OFFSETS, m_aOffsets[offsets], 4);
}

void TTerrainShaderHAL::SetOffsets_NearestNeighbors()
{
	SetOffsets(OFFSETS_NEIGHBOURS);
}

void TTerrainShaderHAL::SetOffsets_Step1()
{
	SetOffsets(OFFSETS_STEP1);
}

void TTerrainShaderHAL::SetOffsets_Step2()
{
	SetOffsets(OFFSETS_STEP2);
}

void TTerrainShaderHAL::SetOffsets_Blur()
{
	SetOffsets(OFFSETS_BLUR);
}

void TTerrainShaderHAL::SetOffsets_ZeroOffsets()
{
	SetOffsets(OFFSETS_NEAREST);
}

void TTerrainShaderHAL::AddDroplet(float x, float y, float size)
{
	AddDrop(m_oDroplets, x, y, size);
}

void TTerrainShaderHAL::AddNoise(float x, float y, float size)
{
	AddDrop(m_oNoise, x, y, size);
}

void TTerrainShaderHAL::DoSingleTimeStep_Optimized()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->SetVertexShader(m_uiWaterStepVertexShader);
	SetOffsets_ZeroOffsets();
	device->SetStreamSource(0, m_pQuadVertexBuffer, sizeof(QuadVertex));
	SetConstant(device, CONSTANT_STEP_NUMBERS, m_oWaterConstants);
	const auto swapTargets = [this]
	{
		std::swap(m_iWaterTargetNew, m_iWaterTargetOld);
		m_pWaterSource = m_apWaterTargets[m_iWaterTargetOld];
	};
	if (m_iWaterState == 0)
	{
		m_iWaterTargetOld = 0;
		m_pWaterSource = m_apWaterTargets[0];
		m_iWaterTargetNew = 2;
		for (const int i : {m_iWaterTargetNew, m_iWaterTargetOld})
		{
			device->SetRenderTarget(m_apWaterTargetSurfaces[i], nullptr);
			device->Clear(0, nullptr, D3DCLEAR_TARGET, CLEAR_HEIGHTS, 1.0f, 0);
		}
	}
	else
	{
		swapTargets();
	}
	m_iWaterTargetForces = 1;
	m_iWaterTargetNormals = 3;

	// Blur the heights, so that the waves don't get sharp.
	const TVector4 up(0.0f, 1.0f, 0.0f, 0.0f);
	const TVector4 blurWeight(m_fBlurWeight, m_fBlurWeight, m_fBlurWeight, m_fBlurWeight);
	device->SetVertexShaderConstant(CONSTANT_QUAD, &m_oQuadMatrix, 4);
	SetConstant(device, CONSTANT_STEP_UP, up);
	device->SetPixelShader(m_uiBlurPixelShader);
	SetPixelConstant(device, 2, blurWeight);
	device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
	for (DWORD stage = 0; stage < 4; ++stage)
		SetStageStates(device, {{stage, D3D8TSS_ADDRESSU, D3DTADDRESS_WRAP},
		                        {stage, D3D8TSS_ADDRESSV, D3DTADDRESS_WRAP},
		                        {stage, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR},
		                        {stage, D3D8TSS_MINFILTER, D3DTEXF_LINEAR},
		                        {stage, D3D8TSS_MIPFILTER, D3DTEXF_NONE}});
	const float timeDelta = GetRenderer()->GetKernelInterface()->GetScheduler()->GetCurrentTimeDelta();
	const float time = (g_fLastTimeDelta + timeDelta) * 0.5f;
	g_fLastTimeDelta = timeDelta;
	const float force = std::min(time * (m_fForceScale * 30.0f), 0.65f);
	const float velocity = std::min(m_fVelocityScale * 30.0f * time, 0.65f);
	const TVector4 forces(0.0f, force, 0.0f, 0.0f);
	const TVector4 velocities(0.0f, 0.0f, velocity, velocity);
	SetPixelConstant(device, 0, forces);
	SetPixelConstant(device, 1, velocities);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	CreateUVBlurOffsets();
	SetTextures(device, nullptr, nullptr, nullptr, nullptr);
	m_pWaterSource = m_apWaterTargets[m_iWaterTargetOld];
	device->SetRenderTarget(m_apWaterTargetSurfaces[m_iWaterTargetNew], nullptr);
	SetTextures(device, m_pWaterSource, m_pWaterSource, m_pWaterSource, m_pWaterSource);
	SetOffsets_Blur();
	DrawQuad(device);
	swapTargets();

	const float random = GetRandom();
	if (random < m_fDropletFrequency)
		AddRandomDrop(m_fDropletMinSize, m_fDropletMaxSize,
		              [this](float x, float y, float size) { AddDroplet(x, y, size); });
	if (random < m_fNoiseFrequency)
		AddRandomDrop(m_fNoiseMinSize, m_fNoiseMaxSize, [this](float x, float y, float size) { AddNoise(x, y, size); });
	DrawDroplets();
	DrawNoise();

	// How much the neighbours pull each height, and then the new heights.
	SetConstant(device, CONSTANT_STEP_NUMBERS, m_oWaterConstants);
	device->SetVertexShaderConstant(CONSTANT_QUAD, &m_oQuadMatrix, 4);
	SetConstant(device, CONSTANT_STEP_UP, up);
	device->SetRenderTarget(m_apWaterTargetSurfaces[m_iWaterTargetForces], nullptr);
	device->SetPixelShader(m_uiStep1PixelShader);
	SetPixelConstant(device, 2, blurWeight);
	SetOffsets_Step1();
	SetRenderStates(
	    device, {{D3DRS_ALPHABLENDENABLE, FALSE}, {D3DRS_SRCBLEND, D3DBLEND_ONE}, {D3DRS_DESTBLEND, D3DBLEND_ZERO}});
	SetTextures(device, m_pWaterSource, m_pWaterSource, m_pWaterSource, m_pWaterSource);
	DrawQuad(device);
	device->SetRenderTarget(m_apWaterTargetSurfaces[m_iWaterTargetNew], nullptr);
	device->SetPixelShader(m_uiStep2PixelShader);
	SetOffsets_Step2();
	SetPixelConstant(device, 0, forces);
	SetPixelConstant(device, 1, velocities);
	SetPixelConstant(device, 4, TVector4(0.0f, 0.0f, m_fDamping, m_fDamping));
	SetTextures(device, m_apWaterTargets[m_iWaterTargetForces], m_pWaterSource, nullptr, nullptr);
	SetPixelConstant(device, 0, forces);
	SetPixelConstant(device, 1, velocities);
	DrawQuad(device);
	GenerateNormalMap();
	m_iWaterState = 1;
	device->SetRenderTarget(m_pScreen, m_pScreenDepth);
}

void TTerrainShaderHAL::GenerateNormalMap()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->SetVertexShaderConstant(CONSTANT_QUAD, &m_oQuadMatrix, 4);
	device->SetRenderTarget(m_apWaterTargetSurfaces[m_iWaterTargetNormals], nullptr);
	IDirect3DTexture8* heights = m_apWaterTargets[m_iWaterTargetNew];
	SetTextures(device, heights, heights, heights, heights);
	device->SetPixelShader(m_uiNormalMapPixelShader);
	SetPixelConstant(device, 1, TVector4(1.0f, 1.0f, 0.0f, 0.0f));
	SetPixelConstant(device, 2, TVector4(0.5f, 0.5f, 0.0f, 0.0f));
	SetPixelConstant(device, 3, TVector4(0.0f, 0.0f, 1.0f, 0.0f));
	SetPixelConstant(device, 5, TVector4(m_fNormalScale, 0.0f, 0.0f, 0.0f));
	SetPixelConstant(device, 6, TVector4(0.0f, m_fNormalScale, 0.0f, 0.0f));
	SetOffsets_NearestNeighbors();
	DrawQuad(device);
}

void TTerrainShaderHAL::DrawDroplets()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->SetPixelShader(0);
	device->SetTexture(0, m_pDropletTexture);
	SetRenderStates(device, {{D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_GREEN},
	                         {D3DRS_ALPHABLENDENABLE, TRUE},
	                         {D3DRS_SRCBLEND, D3DBLEND_ONE},
	                         {D3DRS_DESTBLEND, D3DBLEND_ONE}});
	SetStageStates(device, {{0, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
	                        {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
	                        {0, D3DTSS_COLORARG2, D3DTA_TFACTOR},
	                        {0, D3DTSS_ALPHAOP, D3DTOP_DISABLE},
	                        {1, D3DTSS_COLOROP, D3DTOP_DISABLE}});
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	DrawDrops(device, m_oDroplets, m_oQuadMatrix);
	SetRenderStates(device, {{D3DRS_COLORWRITEENABLE, 0xF}, {D3DRS_ALPHABLENDENABLE, FALSE}});
}

void TTerrainShaderHAL::DrawNoise()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->SetPixelShader(m_uiNoisePixelShader);
	device->SetTexture(0, m_pNoiseTexture);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_GREEN);
	DWORD blendOp;
	device->GetRenderState(D3DRS_BLENDOP, &blendOp);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	// Mostly up, sometimes down.
	device->SetRenderState(D3DRS_BLENDOP, GetRandom() <= 0.7f ? D3DBLENDOP_ADD : D3DBLENDOP_REVSUBTRACT);
	SetRenderStates(device, {{D3DRS_SRCBLEND, D3DBLEND_ONE}, {D3DRS_DESTBLEND, D3DBLEND_ONE}});
	SetStageStates(device, {{0, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
	                        {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
	                        {0, D3DTSS_COLORARG2, D3DTA_TFACTOR},
	                        {0, D3DTSS_ALPHAOP, D3DTOP_DISABLE},
	                        {1, D3DTSS_COLOROP, D3DTOP_DISABLE}});
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	DrawDrops(device, m_oNoise, m_oQuadMatrix);
	SetRenderStates(device, {{D3DRS_COLORWRITEENABLE, 0xF}, {D3DRS_ALPHABLENDENABLE, FALSE}, {D3DRS_BLENDOP, blendOp}});
}

// ---------------------------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------------------------

namespace
{

void RenderLowEndWater(TRenderD3DInterface& renderer, IDirect3DVertexBuffer8* vertices, IDirect3DIndexBuffer8* indices,
                       IDirect3DTexture8* texture, unsigned int fogColour, UINT numVertices, UINT numIndices)
{
	IDirect3DDevice8* device = renderer.GetD3DDevice();
	auto& context = static_cast<TRenderContextD3D&>(*renderer.GetCurrentRenderContext());
	device->SetTexture(0, texture);
	device->SetIndices(indices, 0);
	device->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
	device->SetStreamSource(0, vertices, 24);
	SetStageStates(device, {{0, D3DTSS_COLOROP, D3DTOP_MODULATE},
	                        {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
	                        {0, D3DTSS_COLORARG2, D3DTA_CURRENT},
	                        {0, D3DTSS_ALPHAOP, D3DTOP_MODULATE},
	                        {0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE},
	                        {0, D3DTSS_ALPHAARG2, D3DTA_CURRENT}});
	DisableTextureStage(device, 1);
	float fogStart;
	float fogEnd;
	context.GetFogDistance(fogStart, fogEnd);
	SetRenderStates(device, {{D3DRS_SRCBLEND, D3DBLEND_SRCALPHA},
	                         {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA},
	                         {D3DRS_ALPHABLENDENABLE, TRUE},
	                         {D3DRS_CULLMODE, D3DCULL_NONE},
	                         {D3DRS_LIGHTING, FALSE},
	                         {D3DRS_FOGENABLE, TRUE},
	                         {D3DRS_FOGCOLOR, fogColour},
	                         {D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR},
	                         {D3DRS_FOGSTART, GetBits(fogStart)},
	                         {D3DRS_FOGEND, GetBits(fogEnd)}});
	device->SetPixelShader(0);
	device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, numVertices, 0, numIndices - 2);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
}

} // namespace

void TTerrainShaderHAL::RenderWater()
{
	if (!g_bTerrainDrawn || g_bRenderingEnvMap)
		return;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	auto& context = static_cast<TRenderContextD3D&>(*GetRenderer()->GetCurrentRenderContext());
	const TMatrix44& projection = context.GetViewProjectionMatrix();

	if (!IsHighEndWater())
	{
		// The water moves with the camera in steps of the size of the texture, so that it seems to stay in place.
		TMatrix44 modelView = context.GetModelViewMatrix();
		modelView.InvertOrthogonal();
		modelView(3, 0) = static_cast<float>(std::fmod(static_cast<double>(modelView(3, 0)), 35.0));
		modelView(3, 2) = static_cast<float>(std::fmod(static_cast<double>(modelView(3, 2)), 35.0));
		modelView.InvertOrthogonal();
		device->SetTransform(D3DTS_VIEW, ToD3D(TMatrix44::IDENTITY));
		device->SetTransform(D3DTS_PROJECTION, ToD3D(projection));
		device->SetTransform(D3D8TS_WORLD, ToD3D(modelView));
		IDirect3DTexture8* texture = m_apWaterTextures[g_uiWaterFrame];
		m_fWaterTime += GetRenderer()->GetKernelInterface()->GetScheduler()->GetCurrentTimeDelta();
		if (const int numFrames = static_cast<int>(m_fWaterTime * m_fWaterFramesPerSecond); numFrames > 0)
		{
			g_uiWaterFrame = (g_uiWaterFrame + static_cast<unsigned int>(numFrames)) % NUM_WATER_TEXTURES;
			m_fWaterTime = -static_cast<float>(numFrames) * m_fWaterFrameTime + m_fWaterTime;
		}
		RenderLowEndWater(*GetRenderer(), m_pWaterVertexBuffer, m_pWaterIndexBuffer, texture, m_uiFogColour,
		                  m_uiNumWaterVertices, m_uiNumWaterIndices);
	}
	else
	{
		static constexpr DWORD SAVED_STATES[] = {
		    D3DRS_WRAP0,     D3DRS_WRAP1,        D3DRS_WRAP2,           D3DRS_WRAP3,          D3DRS_CULLMODE,
		    D3DRS_FOGENABLE, D3DRS_DITHERENABLE, D3DRS_ALPHATESTENABLE, D3DRS_SPECULARENABLE, D3DRS_STENCILENABLE,
		    D3DRS_LIGHTING,  D3DRS_COLORVERTEX,  D3DRS_ZENABLE,         D3DRS_ZWRITEENABLE};
		DWORD saved[std::size(SAVED_STATES)];
		for (std::size_t i = 0; i < std::size(SAVED_STATES); ++i)
			device->GetRenderState(SAVED_STATES[i], &saved[i]);
		SetRenderStates(device, {{D3DRS_WRAP0, 0},
		                         {D3DRS_WRAP1, 0},
		                         {D3DRS_WRAP2, 0},
		                         {D3DRS_WRAP3, 0},
		                         {D3DRS_CULLMODE, D3DCULL_NONE},
		                         {D3DRS_ALPHABLENDENABLE, FALSE},
		                         {D3DRS_ZENABLE, FALSE},
		                         {D3DRS_ZWRITEENABLE, FALSE},
		                         {D3DRS_FOGENABLE, FALSE},
		                         {D3DRS_DITHERENABLE, FALSE},
		                         {D3DRS_ALPHATESTENABLE, FALSE},
		                         {D3DRS_SRCBLEND, D3DBLEND_ONE},
		                         {D3DRS_DESTBLEND, D3DBLEND_ZERO},
		                         {D3DRS_SPECULARENABLE, FALSE},
		                         {D3DRS_STENCILENABLE, FALSE},
		                         {D3DRS_LIGHTING, FALSE},
		                         {D3DRS_COLORVERTEX, FALSE}});
		CreateUVOffsets(m_iWaterTargetWidth, m_iWaterTargetHeight);
		DoSingleTimeStep_Optimized();
		for (std::size_t i = 0; i < std::size(SAVED_STATES); ++i)
			device->SetRenderState(SAVED_STATES[i], saved[i]);
		TRenderD3DInterface::TD3DAssert(device->SetPixelShader(0), nullptr);

		device->SetVertexShader(m_uiWaterVertexShader);
		device->SetPixelShader(m_uiWaterPixelShader);
		const TMatrix44& modelView = context.GetModelViewMatrix();
		TMatrix44 toTexture(0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.5f, 0.5f, 0.0f,
		                    1.0f);
		toTexture.Multiply(projection);
		SetMatrix(device, CONSTANT_REFLECTION, MultiplyLikeD3DX(modelView, toTexture));
		const TVector4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		SetConstant(device, CONSTANT_WATER_CAMERA,
		            TVector4(g_oViewWorld(3, 0), g_oViewWorld(3, 1), g_oViewWorld(3, 2), 0.0f));
		SetConstant(device, CONSTANT_WATER_CAMERA + 1, TVector4(0.08f, 0.08f, 1.0f, 0.13f));
		SetConstant(device, CONSTANT_WATER_CAMERA + 2, TVector4(0.5f, 0.5f, 0.5f, 0.15f));
		SetConstant(device, CONSTANT_WATER_CAMERA + 3, zero);
		// The view without looking up or down.
		TMatrix44 view = g_oWorldView;
		view(0, 1) = 0.0f;
		view(2, 1) = 0.0f;
		view.AsBasisVector3(0).Normalise();
		view.AsBasisVector3(2).Normalise();
		view.AsBasisVector3(1) = TVector3(0.0f, 1.0f, 0.0f);
		view.Invert();
		TRenderD3DInterface::TD3DAssert(device->SetVertexShaderConstant(CONSTANT_WATER_VIEW, &view, 4),
		                                "Failure to set a matrix constant");
		SetMatrix(device, CONSTANT_PROJECTION, MultiplyLikeD3DX(modelView, projection));
		SetConstant(device, CONSTANT_ONES, TVector4(1.0f, 1.0f, 1.0f, 1.0f));
		SetRenderStates(device, {{D3DRS_SRCBLEND, D3DBLEND_ONE}, {D3DRS_DESTBLEND, D3DBLEND_ZERO}});
		TRenderD3DInterface::TD3DAssert(device->SetStreamSource(0, m_pWaterVertexBuffer, sizeof(TVector2)), nullptr);
		device->SetIndices(m_pWaterIndexBuffer, 0);

		// The normals bend the reflection in a direction that slowly turns.
		constexpr float BEND = 0.01f;
		g_fBumpAngle += 0.01f;
		const double angle = static_cast<double>(9.0f * g_fBumpAngle);
		const float cosine = static_cast<float>(std::cos(angle) * BEND);
		const float sine = static_cast<float>(std::sin(angle) * BEND);
		device->SetTexture(0, m_apWaterTargets[3]);
		device->SetTexture(2, m_apWaterTargets[m_iWaterTargetEnvMap]);
		DWORD addressU;
		DWORD addressV;
		device->GetTextureStageState(2, D3D8TSS_ADDRESSU, &addressU);
		device->GetTextureStageState(2, D3D8TSS_ADDRESSV, &addressV);
		SetStageStates(device, {{2, D3D8TSS_ADDRESSU, m_uiEnvMapAddressMode},
		                        {2, D3D8TSS_ADDRESSV, m_uiEnvMapAddressMode},
		                        {1, D3DTSS_BUMPENVMAT00, GetBits(cosine)},
		                        {1, D3DTSS_BUMPENVMAT01, GetBits(-sine)},
		                        {1, D3DTSS_BUMPENVMAT10, GetBits(sine)},
		                        {1, D3DTSS_BUMPENVMAT11, GetBits(cosine)}});
		DWORD colourOp;
		device->GetTextureStageState(0, D3DTSS_COLOROP, &colourOp);
		// These have no effect while there is a pixel shader.
		SetStageStates(device, {{0, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
		                        {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
		                        {0, D3DTSS_COLORARG2, D3DTA_CURRENT},
		                        {0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1},
		                        {0, D3DTSS_ALPHAARG1, D3DTA_CURRENT},
		                        {1, D3DTSS_COLORARG1, D3DTA_TEXTURE},
		                        {1, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
		                        {1, D3DTSS_ALPHAOP, D3DTOP_MODULATE},
		                        {1, D3DTSS_ALPHAARG1, D3DTA_CURRENT},
		                        {1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE},
		                        {2, D3DTSS_COLORARG1, D3DTA_TEXTURE},
		                        {2, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
		                        {2, D3DTSS_ALPHAOP, D3DTOP_MODULATE},
		                        {2, D3DTSS_ALPHAARG1, D3DTA_CURRENT},
		                        {2, D3DTSS_ALPHAARG1, D3DTA_TEXTURE}});
		DisableTextureStage(device, 3);

		DWORD cullMode;
		device->GetRenderState(D3DRS_CULLMODE, &cullMode);
		SetRenderStates(device, {{D3DRS_CULLMODE, D3DCULL_NONE},
		                         {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA},
		                         {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA},
		                         {D3DRS_ALPHABLENDENABLE, TRUE},
		                         {D3D8RS_ZBIAS, 0}});
		// The water fades out between these distances.
		const TPlane* planes = context.GetViewPlanes();
		const float start = 25.0f + planes[4].d;
		const float end = planes[5].d + -10.0f;
		const float scale = 1.0f / (end - start);
		SetConstant(device, CONSTANT_WATER_AIR, TVector4(start, end, scale, scale * -start));
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, m_uiNumWaterVertices, 0, m_uiNumWaterIndices - 2);
		SetRenderStates(device, {{D3DRS_ALPHATESTENABLE, TRUE}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3D8RS_ZBIAS, 0}});
		device->SetTextureStageState(0, D3DTSS_COLOROP, colourOp);
		SetRenderStates(device, {{D3DRS_CULLMODE, cullMode},
		                         {D3DRS_SRCBLEND, D3DBLEND_ONE},
		                         {D3DRS_DESTBLEND, D3DBLEND_ZERO},
		                         {D3DRS_ALPHABLENDENABLE, TRUE}});
		device->SetPixelShader(0);
		DisableTextureStage(device, 1);
		SetStageStates(device, {{2, D3D8TSS_ADDRESSU, addressU}, {2, D3D8TSS_ADDRESSV, addressV}});
	}
	device->SetPixelShader(0);
	DisableTextureStage(device, 1);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
}

} // namespace Toshi
