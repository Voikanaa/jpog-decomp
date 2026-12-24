// The sky of the terrain shader, and the light that the air adds and takes away.

#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/LightScattering.h"
#include "toshi/render/TAtmosphere.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TSun.h"
#include "toshi/renderd3d/ShaderHelpers.h"
#include "toshi/renderd3d/TRenderContextD3D.h"
#include "toshi/terrainshader/TTerrainShaderHAL.h"
#include "toshi/terrainshader/TerrainShaderParts.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <vector>

using namespace jpog;
using namespace jpog::terrain;

namespace
{

struct SkyVertex
{
	float x;
	float y;
	float z;
	float u;
	float v;
};

// A dome of rows of vertices, from the top down to the horizon. Each row of the low-end one is a closed ring; the
// high-end one repeats the first vertex, because its texture coordinates go round.
std::vector<SkyVertex> MakeSkyVertices(unsigned int segments, unsigned int rows, float height, float radius,
                                       bool highEnd)
{
	using Toshi::TMath;
	std::vector<SkyVertex> vertices;
	const float oneOverRows = 1.0f / static_cast<float>(rows - 1);
	const float oneOverSegments = 1.0f / static_cast<float>(segments);
	const float step = oneOverSegments * TMath::TWO_PI;
	for (unsigned int row = 0; row < rows; ++row)
	{
		const float part = static_cast<float>(row) * oneOverRows;
		const double cosine = std::cos(static_cast<double>(TMath::HALF_PI * part));
		const float rowRadius = static_cast<float>(cosine * radius);
		const float depth = height * part;
		const float v = highEnd ? depth * -(1.0f / height) + 1.0f : part * -0.5f + 0.75f;
		float angle = 0.0f;
		for (unsigned int i = 0; i < segments; ++i)
		{
			const double sine = std::sin(static_cast<double>(angle));
			const float u = highEnd ? static_cast<float>(i) * oneOverSegments
			                        : (static_cast<float>(static_cast<float>(sine * 0.5) * cosine) + 1.0f) * 0.5f;
			vertices.push_back({static_cast<float>(sine * rowRadius), -depth,
			                    static_cast<float>(std::cos(static_cast<double>(angle)) * rowRadius), u, v});
			angle += step;
		}
		if (highEnd)
			vertices.push_back({rowRadius * 0.0f, -depth, rowRadius, 1.0f, v});
	}
	return vertices;
}

// A triangle strip.
std::vector<unsigned short> MakeSkyIndices(unsigned int segments, unsigned int rows, bool highEnd)
{
	std::vector<unsigned short> indices;
	const auto add = [&indices](unsigned int index) { indices.push_back(static_cast<unsigned short>(index)); };
	const unsigned int rowSize = highEnd ? segments + 1 : segments;
	for (unsigned int row = 0; row + 1 < rows; ++row)
	{
		const unsigned int first = row * rowSize;
		add(first);
		for (unsigned int i = 0; i < rowSize; ++i)
		{
			add(first + i);
			add(first + rowSize + i);
		}
		if (!highEnd)
		{
			add(first);
			add(first + rowSize);
			add(first + rowSize);
		}
		else
		{
			add(first + rowSize + segments);
		}
	}
	return indices;
}

// The states of a texture stage that the sky changes.
constexpr DWORD SKY_STAGE_STATES[] = {D3D8TSS_MINFILTER, D3D8TSS_MAGFILTER, D3D8TSS_MIPFILTER, D3D8TSS_ADDRESSU,
                                      D3D8TSS_ADDRESSV};

} // namespace

namespace Toshi
{

bool TTerrainShaderHAL::InitSkyMesh(unsigned int segments, unsigned int rows, float height, float radius, bool highEnd,
                                    unsigned int& numVertices, unsigned int& numIndices)
{
	const std::vector<SkyVertex> vertices = MakeSkyVertices(segments, rows, height, radius, highEnd);
	const std::vector<unsigned short> indices = MakeSkyIndices(segments, rows, highEnd);
	const std::size_t verticesSize = vertices.size() * sizeof(SkyVertex);
	const std::size_t indicesSize = indices.size() * sizeof(unsigned short);
	numVertices = static_cast<unsigned int>(vertices.size());
	numIndices = static_cast<unsigned int>(indices.size()) - 2; // the number of triangles
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	SafeRelease(m_pSkyVertexBuffer);
	if (FAILED(device->CreateVertexBuffer(static_cast<UINT>(verticesSize), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED,
	                                      &m_pSkyVertexBuffer)))
		return false;
	SafeRelease(m_pSkyIndexBuffer);
	if (FAILED(device->CreateIndexBuffer(static_cast<UINT>(indicesSize), D3DUSAGE_WRITEONLY, D3DFMT_INDEX16,
	                                     D3DPOOL_MANAGED, &m_pSkyIndexBuffer)))
		return false;
	BYTE* target;
	if (FAILED(m_pSkyVertexBuffer->Lock(0, 0, &target, 0)))
		return false;
	std::memcpy(target, vertices.data(), verticesSize);
	if (FAILED(m_pSkyVertexBuffer->Unlock()) || FAILED(m_pSkyIndexBuffer->Lock(0, 0, &target, 0)))
		return false;
	std::memcpy(target, indices.data(), indicesSize);
	return SUCCEEDED(m_pSkyIndexBuffer->Unlock());
}

void TTerrainShaderHAL::SetTerrainScatteringConstants(IDirect3DDevice8* device, bool)
{
	TRenderContext& context = *GetRenderer()->GetCurrentRenderContext();
	const TSun& sun = context.GetSun();
	const TAtmosphere& atmosphere = context.GetAtmosphere();
	const TVector3& direction = sun.GetDirection();
	// The reflection is upside down.
	SetConstant(device, CONSTANT_SUN_DIRECTION,
	            TVector4(direction.x, g_bRenderingEnvMap ? -direction.y : direction.y, direction.z, 1.0f));
	SetConstant(device, CONSTANT_GROUND, TVector4(0.138f, 0.113f, 0.08f, 1.0f));
	const TVector4& colour = sun.GetColor();
	SetConstant(device, CONSTANT_SUN_COLOUR, TVector4(colour.x, colour.y, colour.z, sun.GetIntensity()));
	SetConstant(device, CONSTANT_BETA_DASH_1, atmosphere.GetVSC_BETA_DASH_1());
	SetConstant(device, CONSTANT_BETA_DASH_2, atmosphere.GetVSC_BETA_DASH_2());
	SetConstant(device, CONSTANT_BETA, atmosphere.GetVSC_BETA_1_PLUS_2());
	SetConstant(device, CONSTANT_ONE_OVER_BETA, atmosphere.GetVSC_ONE_OVER_BETA_1_PLUS_2());
	SetConstant(device, CONSTANT_HG, atmosphere.GetVSC_HG());
	SetConstant(device, CONSTANT_NUMBERS, TVector4(1.0f, 1.0f / TMath::Log(2.0f), 0.0f, 0.08f));
	SetConstant(device, CONSTANT_MULTS,
	            TVector4(atmosphere.GetAtmExtinctionMult(), atmosphere.GetAtmInscatteringMult(), 1.0f, 0.0f));

	const float farPlane = context.GetViewPlanes()[5].d;
	const float airStart = atmosphere.GetNear() * farPlane;
	SetConstant(device, CONSTANT_AIR,
	            TVector4(airStart, 1.0f / (atmosphere.GetFar() * farPlane - airStart), 1.0f, 0.0f));
	SetConstant(device, CONSTANT_EXP, TVector4(1.0f, 0.5f, 0.0f, 0.0f));
	const float fadeStart = 0.9f * farPlane;
	const float fade = 1.0f / (0.98f * farPlane - fadeStart);
	SetConstant(device, CONSTANT_FAR_FADE, TVector4(-fadeStart * fade, fade, 1.0f, 0.0f));
	SetConstant(device, CONSTANT_HEIGHT_FADE, TVector4(-1.4999999f, -0.8333333f, 1.0f, 0.0f));
}

void TTerrainShaderHAL::RenderSky()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	auto& context = static_cast<TRenderContextD3D&>(*GetRenderer()->GetCurrentRenderContext());
	const TMatrix44& projection = context.GetViewProjectionMatrix();
	g_oWorldView = context.GetWorldViewMatrix();
	g_oViewWorld = g_oWorldView;
	g_oViewWorld.Invert();

	if (!IsHighEndTerrain())
	{
		// The sky moves with the camera, but not up and down.
		TMatrix44 modelView = context.GetModelViewMatrix();
		modelView.InvertOrthogonal();
		modelView(3, 0) = 0.0f;
		modelView(3, 2) = 0.0f;
		modelView.InvertOrthogonal();
		device->SetVertexShader(D3DFVF_XYZ | D3DFVF_TEX1);
		device->SetTransform(D3DTS_VIEW, ToD3D(TMatrix44::IDENTITY));
		device->SetTransform(D3DTS_PROJECTION, ToD3D(projection));
		if (FAILED(device->SetTransform(D3D8TS_WORLD, ToD3D(modelView))))
			return;
		device->SetTexture(0, m_pSkyColoursTexture);
		device->SetStreamSource(0, m_pSkyVertexBuffer, sizeof(SkyVertex));
		device->SetIndices(m_pSkyIndexBuffer, 0);
		SetStageStates(device, {{0, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
		                        {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
		                        {0, D3DTSS_COLORARG2, D3DTA_CURRENT},
		                        {0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1},
		                        {0, D3DTSS_ALPHAARG1, D3DTA_CURRENT}});
		DisableTextureStage(device, 1);
		SetRenderStates(device, {{D3DRS_CULLMODE, D3DCULL_NONE},
		                         {D3DRS_LIGHTING, FALSE},
		                         {D3DRS_FOGENABLE, FALSE},
		                         {D3DRS_ZWRITEENABLE, FALSE}});
		device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, m_uiNumSkyVertices, 0, m_uiNumSkyIndices);
		device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
		return;
	}

	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetStreamSource(0, m_pSkyVertexBuffer, sizeof(SkyVertex));
	device->SetIndices(m_pSkyIndexBuffer, 0);
	device->SetVertexShader(m_uiSkyVertexShader);
	device->SetPixelShader(m_uiSkyPixelShader);
	SetMatrix(device, CONSTANT_MODEL_VIEW, g_oWorldView);
	SetConstant(device, CONSTANT_CAMERA, TVector4(g_oViewWorld(3, 0), 0.0f, g_oViewWorld(3, 2), 0.0f));
	SetConstant(device, CONSTANT_UP, TVector4(0.0f, g_bRenderingEnvMap ? 0.0f : -1.0f, 0.0f, 0.0f));
	SetTerrainScatteringConstants(device, true);
	SetRenderStates(device, {{D3DRS_SPECULARENABLE, FALSE},
	                         {D3DRS_ALPHABLENDENABLE, TRUE},
	                         {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA},
	                         {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}});
	DWORD cullMode;
	device->GetRenderState(D3DRS_CULLMODE, &cullMode);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	SetMatrix(device, CONSTANT_PROJECTION, MultiplyLikeD3DX(context.GetModelViewMatrix(), projection));
	TMath::Clip(m_fSkyBlend, m_fMinBlend, m_fMaxBlend);
	const TVector4 blend(1.0f, 1.0f, 1.0f, m_fSkyBlend);
	device->SetPixelShaderConstant(1, &blend, 1);

	DWORD wraps[2];
	DWORD alphaTest;
	DWORD stageStates[2][std::size(SKY_STAGE_STATES)];
	device->GetRenderState(D3DRS_WRAP0, &wraps[0]);
	device->GetRenderState(D3DRS_WRAP1, &wraps[1]);
	device->GetRenderState(D3DRS_ALPHATESTENABLE, &alphaTest);
	for (DWORD stage = 0; stage < 2; ++stage)
		for (std::size_t i = 0; i < std::size(SKY_STAGE_STATES); ++i)
			device->GetTextureStageState(stage, SKY_STAGE_STATES[i], &stageStates[stage][i]);

	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	IDirect3DTexture8* const textures[] = {m_apSkyTextures[m_iSkyTexture0], m_apSkyTextures[m_iSkyTexture1]};
	for (DWORD stage = 0; stage < 2; ++stage)
	{
		device->SetTexture(stage, textures[stage]);
		if (textures[stage] == nullptr)
			continue;
		device->SetTextureStageState(stage, D3D8TSS_ADDRESSU, D3DTADDRESS_WRAP);
		device->SetTextureStageState(stage, D3D8TSS_ADDRESSV, m_uiClampAddressMode);
		device->SetRenderState(stage == 0 ? D3DRS_WRAP0 : D3DRS_WRAP1, D3DWRAP_U);
		SetStageStates(device, {{stage, D3D8TSS_MINFILTER, D3DTEXF_LINEAR},
		                        {stage, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR},
		                        {stage, D3D8TSS_MIPFILTER, D3DTEXF_NONE}});
	}
	// Between these heights the sky turns into the colour of the horizon.
	constexpr float HORIZON_TOP = -45.0f;
	constexpr float HORIZON_BOTTOM = -5.0f;
	const float horizon = 1.0f / (HORIZON_TOP - HORIZON_BOTTOM);
	SetConstant(device, CONSTANT_HORIZON, TVector4(HORIZON_TOP * horizon, -horizon, 1.0f, 0.0f));
	device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, m_uiNumSkyVertices, 0, m_uiNumSkyIndices);

	SetRenderStates(device, {{D3DRS_CULLMODE, cullMode},
	                         {D3DRS_ALPHATESTENABLE, alphaTest},
	                         {D3DRS_WRAP0, wraps[0]},
	                         {D3DRS_WRAP1, wraps[1]}});
	for (DWORD stage = 0; stage < 2; ++stage)
		for (std::size_t i = 0; i < std::size(SKY_STAGE_STATES); ++i)
			device->SetTextureStageState(stage, SKY_STAGE_STATES[i], stageStates[stage][i]);
}

void TTerrainShaderHAL::RenderInscattering(char* fileName)
{
	constexpr unsigned int WIDTH = 1024;
	constexpr unsigned int HEIGHT = 128;
	TRenderContext& context = *GetRenderer()->GetCurrentRenderContext();
	std::ofstream file(fileName, std::ios::binary); // the original crashes if it can't be written
	file << "P6\n" << WIDTH << ' ' << HEIGHT << "\n255\n";
	std::vector<unsigned char> row;
	for (unsigned int y = 0; y < HEIGHT; ++y)
	{
		row.clear();
		const float v = (0.5f + static_cast<float>(y)) * (1.0f / HEIGHT);
		const double rowRadius = std::cos(static_cast<double>(TMath::HALF_PI * (1.0f - v)));
		for (unsigned int x = 0; x < WIDTH; ++x)
		{
			const double angle = static_cast<double>((static_cast<float>(x) + 0.5f) * (1.0f / WIDTH) * TMath::TWO_PI);
			const TVector3 point(static_cast<float>(std::sin(angle) * rowRadius * m_fSkyRadius),
			                     -m_fSkyHeight * (1.0f - v),
			                     static_cast<float>(rowRadius * m_fSkyRadius * std::cos(angle)));
			const TVector4 colour = GetLightScattering(context, point, TVector3(0.0f, 0.0f, 0.0f)).oInscattering;
			for (const float channel : {colour.x, colour.y, colour.z})
				row.push_back(static_cast<unsigned char>(std::clamp(channel, 0.0f, 1.0f) * 255.0f));
		}
		file.write(reinterpret_cast<const char*>(row.data()), static_cast<std::streamsize>(row.size()));
	}
}

} // namespace Toshi
