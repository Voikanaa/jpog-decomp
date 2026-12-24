#include "toshi/terrainshader/TTerrainShaderHAL.h"

#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/renderd3d/ShaderHelpers.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TRenderContextD3D.h"
#include "toshi/renderd3d/TVertexBlockResource.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrainshader/TerrainIndices.h"
#include "toshi/terrainshader/TerrainShaderParts.h"

#include <algorithm>
#include <bit>
#include <cstdint>

// The classes and how the terrain is drawn. What Validate makes is in TerrainSetup.cpp, the sky in TerrainSky.cpp, the
// water in TerrainWater.cpp and the texture of the whole terrain in TerrainTexture.cpp.
namespace Toshi
{

using namespace jpog;
using namespace jpog::terrain;

namespace
{

struct ShaderBase
{
	static inline AbstractClass m_sClass{"TTerrainShader", TShader::m_sClass};
};
struct MaterialBase
{
	static inline AbstractClass m_sClass{"TTerrainMaterial", TMaterial::m_sClass};
};
struct MeshBase
{
	static inline AbstractClass m_sClass{"TTerrainMesh", TMesh::m_sClass};
};

// See SetSunTheta.
UnusedSky& GetUnusedSky()
{
	static UnusedSky s_oSky{{1.28f, 1.0f}, {2.0f, 1.7f, 2.25f, 0.5f, -0.2f}, 160.0f};
	return s_oSky;
}

TVertexFactoryResourceInterface* CreateVertexFactory(TRenderInterface& renderer, const char* name,
                                                     unsigned short vertexSize)
{
	if (TResource* factory = renderer.FindOrphanedResource(name, nullptr))
		return static_cast<TVertexFactoryResourceInterface*>(factory);
	auto* factory = static_cast<TVertexFactoryResourceInterface*>(
	    renderer.CreateResource(TClass::Find("TVertexFactoryResource", nullptr), name,
	                            renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_VFACTORIES)));
	TVertexFactoryFormat format = {};
	format.m_uiNumStreams = 1;
	format.m_aStreams[0].uiVertexSize = vertexSize;
	factory->Create(&format, 17 * 17, 0);
	return factory;
}

} // namespace

JPOG_DEFINE_CLASS(TTerrainMaterialHAL, MaterialBase)
JPOG_DEFINE_CLASS(TTerrainMeshHAL, MeshBase)
JPOG_DEFINE_CLASS(TTerrainShaderHAL, ShaderBase)

// ---------------------------------------------------------------------------------------------
// TTerrainMaterialHAL
// ---------------------------------------------------------------------------------------------

TTerrainMaterialHAL::TTerrainMaterialHAL() = default;
TTerrainMaterialHAL::TTerrainMaterialHAL(const TTerrainMaterialHAL& other) = default;

TTerrainMaterialHAL::~TTerrainMaterialHAL()
{
	if (TRegMaterial* regMaterial = GetRegMaterial())
		regMaterial->GetOrderTable()->DeregisterMaterial(regMaterial);
}

void TTerrainMaterialHAL::PreRender()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	auto& context = static_cast<TRenderContextD3D&>(*GetRenderer()->GetCurrentRenderContext());
	TTerrainShaderHAL* shader = GetShader();
	const TMatrix44& modelView = context.GetModelViewMatrix();
	const TMatrix44& projection = context.GetViewProjectionMatrix();
	float fogStart;
	float fogEnd;
	context.GetFogDistance(fogStart, fogEnd);

	SetRenderStates(device, {{D3DRS_ALPHAFUNC, D3DCMP_ALWAYS},
	                         {D3DRS_LIGHTING, TRUE},
	                         {D3DRS_COLORVERTEX, TRUE},
	                         {D3DRS_SPECULARENABLE, TRUE}});
	const unsigned int fogColour = shader->CalcFogColour();
	if (!shader->IsHighEndTerrain())
	{
		device->SetTransform(D3DTS_VIEW, ToD3D(TMatrix44::IDENTITY));
		device->SetTransform(D3DTS_PROJECTION, ToD3D(projection));
		device->SetTransform(D3D8TS_WORLD, ToD3D(modelView));
		SetStageStates(device, {{0, D3D8TSS_ADDRESSU, D3DTADDRESS_WRAP},
		                        {0, D3D8TSS_ADDRESSV, D3DTADDRESS_WRAP},
		                        {0, D3D8TSS_MINFILTER, D3DTEXF_LINEAR},
		                        {0, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR}});
		if (shader->IsTerrainDetailPass())
		{
			SetStageStates(device, {{1, D3D8TSS_MINFILTER, D3DTEXF_LINEAR},
			                        {1, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR},
			                        {1, D3D8TSS_MIPFILTER, D3DTEXF_LINEAR},
			                        {1, D3D8TSS_ADDRESSU, D3DTADDRESS_WRAP},
			                        {1, D3D8TSS_ADDRESSV, D3DTADDRESS_WRAP}});
			device->SetRenderState(D3DRS_LIGHTING, FALSE);
		}
		SetRenderStates(device, {{D3DRS_LIGHTING, FALSE},
		                         {D3DRS_FOGENABLE, TRUE},
		                         {D3DRS_FOGCOLOR, fogColour},
		                         {D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR},
		                         {D3DRS_FOGSTART, GetBits(fogStart)},
		                         {D3DRS_FOGEND, GetBits(fogEnd)}});
		g_bTerrainDrawn = true;
		return;
	}

	const DWORD mipFilter = shader->IsVolumeTextureMipping() ? D3DTEXF_LINEAR : D3DTEXF_NONE;
	for (DWORD stage = 0; stage < 4; ++stage)
		SetStageStates(device, {{stage, D3D8TSS_MINFILTER, D3DTEXF_LINEAR},
		                        {stage, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR},
		                        {stage, D3D8TSS_MIPFILTER, mipFilter}});
	for (const DWORD state : {D3D8TSS_ADDRESSW, D3D8TSS_ADDRESSU, D3D8TSS_ADDRESSV})
		for (DWORD stage = 0; stage < 4; ++stage)
			device->SetTextureStageState(stage, state,
			                             state == D3D8TSS_ADDRESSW ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
	SetRenderStates(device, {{D3DRS_LIGHTING, TRUE},
	                         {D3DRS_COLORVERTEX, TRUE},
	                         {D3DRS_SPECULARENABLE, TRUE},
	                         {D3DRS_ALPHABLENDENABLE, TRUE},
	                         {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA},
	                         {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA},
	                         {D3DRS_FOGENABLE, FALSE},
	                         {D3DRS_FOGCOLOR, fogColour},
	                         {D3DRS_FOGTABLEMODE, D3DFOG_LINEAR},
	                         {D3DRS_FOGSTART, GetBits(fogStart)},
	                         {D3DRS_FOGEND, GetBits(fogEnd)}});
	SetMatrix(device, CONSTANT_PROJECTION, MultiplyLikeD3DX(modelView, projection));
	SetMatrix(device, CONSTANT_MODEL_VIEW, modelView);
	TMatrix44 viewModel = modelView;
	viewModel.Invert();
	SetConstant(device, CONSTANT_CAMERA, viewModel.AsBasisVector4(3));

	// The air as an earlier version of the game had it. SetTerrainScatteringConstants overwrites all but the last.
	const TVector3 rayleigh(0.003f, 0.003f, 0.003f);
	const TVector3 mie(0.015f, 0.01f, 0.01f);
	const float g = -0.3f;
	const TVector4 beta(rayleigh.x + mie.x, rayleigh.y + mie.y, rayleigh.z + mie.z, 1.0f);
	SetConstant(device, CONSTANT_NUMBERS, TVector4(1.0f, 1.0f / TMath::Log(2.0f), 0.0f, 0.2f));
	SetConstant(device, CONSTANT_BETA, beta);
	SetConstant(device, CONSTANT_ONE_OVER_BETA, TVector4(1.0f / beta.x, 1.0f / beta.y, 1.0f / beta.z, 1.0f));
	SetConstant(device, CONSTANT_GROUND, TVector4(0.0138f, 0.0113f, 0.08f, 1.0f));
	SetConstant(device, CONSTANT_HG, TVector4(1.0f - g * g, 1.0f + g, g + g, 1.0f));
	SetConstant(device, CONSTANT_MULTS, TVector4(1.0f, 0.6f, 1.0f, 1.0f));
	const float rayleighDash = 3.0f / (16.0f * TMath::PI);
	SetConstant(device, CONSTANT_BETA_DASH_1,
	            TVector4(rayleigh.x * rayleighDash, rayleigh.y * rayleighDash, rayleigh.z * rayleighDash, 1.0f));
	const float mieDash = 1.0f / (4.0f * TMath::PI);
	SetConstant(device, CONSTANT_BETA_DASH_2, TVector4(mie.x * mieDash, mie.y * mieDash, mie.z * mieDash, 1.0f));
	SetConstant(device, CONSTANT_WATER_FADE, TVector4(1.0f, -0.4f, 1.0f, 0.0f));
	shader->SetTerrainScatteringConstants(device, false);
	g_bTerrainDrawn = true;
}

void TTerrainMaterialHAL::PostRender()
{
	GetRenderer()->GetD3DDevice()->SetTexture(0, nullptr);
}

void TTerrainMaterialHAL::SetUVMatrix(TMatrix44*, int)
{
}

TRenderD3DInterface* TTerrainMaterialHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TMaterial::GetRenderer());
}

TTerrainShaderHAL* TTerrainMaterialHAL::GetShader()
{
	return static_cast<TTerrainShaderHAL*>(TMaterial::GetShader());
}

// ---------------------------------------------------------------------------------------------
// TTerrainMeshHAL
// ---------------------------------------------------------------------------------------------

TTerrainMeshHAL::TTerrainMeshHAL() = default;
TTerrainMeshHAL::TTerrainMeshHAL(const TTerrainMeshHAL& other) = default;
TTerrainMeshHAL::~TTerrainMeshHAL() = default;

bool TTerrainMeshHAL::Render()
{
	if (!TMesh::Render())
		return false;
	const TRenderContext& context = *GetRenderer()->GetCurrentRenderContext();
	TRenderPacket* packet = GetMaterial()->GetRegMaterial()->AddRenderPacket(this);
	packet->SetModelViewMatrix(context.GetModelViewMatrix());
	return true;
}

bool TTerrainMeshHAL::RenderDecal(TTerrainDecal*)
{
	return true;
}

bool TTerrainMeshHAL::Allocate()
{
	m_pVertexPool = m_pVertexFactory->CreatePool(static_cast<unsigned short>(m_uiMaxVertices), m_uiFlags);
	auto* indexFactory = static_cast<TIndexFactoryResourceInterface*>(
	    GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_IFSYS));
	m_pIndexPool = indexFactory->CreatePool(m_uiMaxIndices, m_uiFlags);
	return true;
}

void TTerrainMeshHAL::Deallocate()
{
	if (m_pVertexPool != nullptr)
		GetRenderer()->DestroyResource(m_pVertexPool);
	m_pVertexPool = nullptr;
	if (m_pIndexPool != nullptr)
		GetRenderer()->DestroyResource(m_pIndexPool);
	m_pIndexPool = nullptr;
	m_uiFlags = 0;
	m_uiMaxVertices = 0;
	m_uiMaxIndices = 0;
}

TTerrainMaterialHAL* TTerrainMeshHAL::GetMaterial()
{
	return static_cast<TTerrainMaterialHAL*>(TMesh::GetMaterial());
}

// ---------------------------------------------------------------------------------------------
// TTerrainShaderHAL
// ---------------------------------------------------------------------------------------------

namespace
{

constexpr unsigned long TERRAIN_DECLARATION[] = {0x20000000, 0x40040000, 0x20000001, 0x40010001, 0xFFFFFFFF};
constexpr unsigned long WATER_DECLARATION[] = {0x20000000, 0x40010000, 0xFFFFFFFF};
constexpr unsigned long WATER_STEP_DECLARATION[] = {0x20000000, 0x40020000, 0x40010001, 0xFFFFFFFF};
constexpr unsigned long SKY_DECLARATION[] = {0x20000000, 0x40020000, 0x40010001, 0xFFFFFFFF};

} // namespace

const unsigned long* const TTerrainShaderHAL::SHADERDECL = TERRAIN_DECLARATION;    // 4 bytes for v0; 2 floats for v1
const unsigned long* const TTerrainShaderHAL::WATERSHADERDECL = WATER_DECLARATION; // 2 floats for v0
const unsigned long* const TTerrainShaderHAL::BUMPVSHADERDECL = WATER_STEP_DECLARATION; // 3 floats for v0, 2 for v1
const unsigned long* const TTerrainShaderHAL::SKYSHADERDECL = SKY_DECLARATION;          // the same

TTerrainShaderHAL::TTerrainShaderHAL()
    : m_uiTextureVertexShader(NO_SHADER), m_uiNoisePixelShader(NO_SHADER), m_uiTexturePixelShader(NO_SHADER),
      m_uiVertexShader(NO_SHADER), m_uiWaterVertexShader(NO_SHADER), m_uiSkyVertexShader(NO_SHADER),
      m_uiPixelShader(NO_SHADER), m_uiEnvMapPixelShader(NO_SHADER), m_uiWaterPixelShader(NO_SHADER),
      m_uiSkyPixelShader(NO_SHADER), m_oOrderTable(this, 1000, 5000), m_oAmbientColour(0.490196f, 0.529412f, 0.490196f),
      m_oSunColour(0.470588f, 0.509804f, 0.509804f), m_uiWaterStepVertexShader(NO_SHADER),
      m_uiBlurPixelShader(NO_SHADER), m_uiNormalMapPixelShader(NO_SHADER), m_uiStep1PixelShader(NO_SHADER),
      m_uiStep2PixelShader(NO_SHADER), m_fWaterFramesPerSecond(1.0f / m_fWaterFrameTime)
{
}

TTerrainShaderHAL::~TTerrainShaderHAL()
{
	tfree(m_oNoise.pDrops);
	tfree(m_oDroplets.pDrops);
}

bool TTerrainShaderHAL::Create()
{
	// The first of its siblings, so that it is drawn before the other shaders.
	TNodeTree<TResource>* tree = GetRenderer()->GetResourceTree();
	TResource* parent = Parent();
	tree->InsertHead(parent != nullptr ? parent : tree->Root(), this);

	EnableHighEndTerrain(true);
	if (!IsHighEndTerrain())
		EnableTerrainDetailPass(true);
	EnableHighEndWater(true);

	m_pHighEndVertexFactory = CreateVertexFactory(*TResource::GetRenderer(), "VFTERRAIN", 4);
	m_pLowEndVertexFactory = CreateVertexFactory(*TResource::GetRenderer(), "VFTERRAINLOW", 20);
	m_pDetailVertexFactory = CreateVertexFactory(*TResource::GetRenderer(), "VFTERRAINMID", 28);
	return TResource::Create();
}

void TTerrainShaderHAL::OnDestroy()
{
	TTerrainShader::OnDestroy();
}

bool TTerrainShaderHAL::OnLostDevice()
{
	if (m_pTerrain != nullptr)
		m_pTerrain->OnLostDevice();
	DestroyShaders();
	DestroyTerrainTextureRenderTargets();
	SafeRelease(m_pScreen);
	SafeRelease(m_pScreenDepth);
	return true;
}

bool TTerrainShaderHAL::OnResetDevice()
{
	if (m_pTerrain != nullptr)
		m_pTerrain->OnResetDevice();
	if (!IsValid())
		return true;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (m_pScreen == nullptr)
		device->GetRenderTarget(&m_pScreen);
	if (m_pScreenDepth == nullptr)
		device->GetDepthStencilSurface(&m_pScreenDepth);
	CreateShaders();
	CreateTerrainTextureRenderTargets();
	ClearEnvMap(m_uiEnvMapColour);
	device->SetRenderTarget(m_pScreen, m_pScreenDepth);
	return true;
}

TTerrainMaterial* TTerrainShaderHAL::CreateMaterial(const char* name)
{
	Validate();
	auto* material =
	    static_cast<TTerrainMaterialHAL*>(GetRenderer()->CreateResource(&TTerrainMaterialHAL::m_sClass, name, this));
	material->SetShader(this);
	GetOrderTable()->RegisterMaterial(material);
	return material;
}

TTerrainMaterial* TTerrainShaderHAL::CreateDecalMaterial(const char*)
{
	return nullptr;
}

TTerrainMesh* TTerrainShaderHAL::CreateMesh(const char* name)
{
	Validate();
	auto* mesh = static_cast<TTerrainMeshHAL*>(GetRenderer()->CreateResource(&TTerrainMeshHAL::m_sClass, name, this));
	mesh->SetShader(this);
	return mesh;
}

// ---------------------------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------------------------

void TTerrainShaderHAL::Flush()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (!TRenderInterface_GetFlushShaderSorted() && GetNumRendPackets() != 0)
	{
		RenderSky();
		if (IsHighEndTerrain())
		{
			for (DWORD stage = 0; stage < 3; ++stage)
				device->SetTexture(stage, m_apVolumeTextures[stage]);
			const TVector4 colours[] = {{m_oSunColour.x, m_oSunColour.y, m_oSunColour.z, 0.0f},
			                            {m_oAmbientColour.x, m_oAmbientColour.y, m_oAmbientColour.z, 1.0f}};
			device->SetVertexShaderConstant(CONSTANT_COLOURS, colours, 2);
			SetTextureRotations(device);
			const TVector4 ones(1.0f, 1.0f, 1.0f, 1.0f);
			device->SetPixelShaderConstant(0, &ones, 1);
		}
	}

	TRenderD3DInterface::TD3DAssert(device->SetVertexShader(GetVertexShaderHandle()), nullptr);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, g_bRenderingEnvMap ? FALSE : TRUE);
	if (g_bRenderingEnvMap)
	{
		SetRenderStates(device, {{D3DRS_SRCBLEND, D3DBLEND_ONE}, {D3DRS_DESTBLEND, D3DBLEND_ZERO}});
		device->SetPixelShader(m_uiEnvMapPixelShader);
	}
	else
	{
		SetRenderStates(device, {{D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}});
		device->SetPixelShader(GetPixelShaderHandle());
	}
	g_bTerrainDrawn = false;
	GetOrderTable()->Render();
	device->SetPixelShader(0);
	DisableTextureStage(device, 1);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
}

void TTerrainShaderHAL::Render(TRenderPacket* packet)
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	auto* mesh = static_cast<TTerrainMeshHAL*>(packet->GetMesh());
	if (mesh->IsDying())
		return;
	TVertexBlockResource::HALBuffer vertices = {};
	TIndexBlockResource::HALBuffer indices = {};
	auto* vertexPool = static_cast<TVertexPoolResource*>(mesh->GetVertexPool());
	auto* indexPool = static_cast<TIndexPoolResource*>(mesh->GetIndexPool());
	vertexPool->GetHAL(&vertices);
	indexPool->GetHAL(&indices); // only creates the buffer, as the shader has the indices

	if (IsHighEndTerrain())
	{
		TRenderD3DInterface::TD3DAssert(device->SetStreamSource(0, vertices.apStreams[0], 4), nullptr);
		TRenderD3DInterface::TD3DAssert(device->SetStreamSource(1, m_pGridVertexBuffer, sizeof(TVector2)), nullptr);
		const TVector3& position = mesh->m_oPosition;
		SetConstant(device, CONSTANT_POSITION, TVector4(position.x, SEA_LEVEL - position.y, position.z, 0.0f));
		SetConstant(device, CONSTANT_SCALE, TVector4(position.x, HEIGHT_SCALE, position.z, 0.0f));
	}
	else if (IsTerrainDetailPass())
	{
		TRenderD3DInterface::TD3DAssert(device->SetStreamSource(0, vertices.apStreams[0], 28), nullptr);
		device->SetTexture(0, m_pLowEndTerrainTexture);
		device->SetTexture(1, m_pDetailTexture);
		SetStageStates(device, {{0, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
		                        {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
		                        {0, D3DTSS_COLORARG2, D3DTA_CURRENT},
		                        {0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1},
		                        {0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE},
		                        {1, D3DTSS_COLOROP, D3DTOP_MODULATE},
		                        {1, D3DTSS_COLORARG1, D3DTA_CURRENT},
		                        {1, D3DTSS_COLORARG2, D3DTA_TEXTURE},
		                        {1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1},
		                        {1, D3DTSS_ALPHAARG1, D3DTA_CURRENT},
		                        {2, D3DTSS_COLOROP, D3DTOP_DISABLE},
		                        {2, D3DTSS_ALPHAOP, D3DTOP_DISABLE}});
		SetRenderStates(device, {{D3DRS_SPECULARENABLE, FALSE}, {D3DRS_ALPHABLENDENABLE, FALSE}});
	}
	else
	{
		TRenderD3DInterface::TD3DAssert(device->SetStreamSource(0, vertices.apStreams[0], 20), nullptr);
		device->SetTexture(0, m_pLowEndTerrainTexture);
		SetStageStates(device, {{0, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
		                        {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
		                        {0, D3DTSS_COLORARG2, D3DTA_TFACTOR},
		                        {0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1},
		                        {0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE},
		                        {1, D3DTSS_COLOROP, D3DTOP_DISABLE},
		                        {1, D3DTSS_ALPHAOP, D3DTOP_DISABLE}});
		SetRenderStates(device, {{D3DRS_SPECULARENABLE, FALSE}, {D3DRS_ALPHABLENDENABLE, FALSE}});
	}

	const auto draw = [device](const TerrainStrip& strip)
	{
		TRenderD3DInterface::TD3DAssert(device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, strip.uiNumVertices + 1, 0,
		                                                             static_cast<UINT>(strip.aIndices.size()) - 2),
		                                nullptr);
	};
	unsigned char lod;
	unsigned char neighbours[NUM_SIDES];
	bool same;
	mesh->GetLODs(lod, neighbours[0], neighbours[1], neighbours[2], neighbours[3], same);
	if (same)
	{
		device->SetIndices(m_apIndexBuffers[lod], 0);
		device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
		draw(GetTerrainStrip(lod));
		return;
	}
	for (unsigned int side = 0; side < NUM_SIDES; ++side)
	{
		const unsigned char neighbour = std::max(neighbours[side], lod);
		device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
		device->SetIndices(m_apSideIndexBuffers[lod][neighbour][side], 0);
		draw(GetTerrainSideStrip(lod, neighbour, side));
	}
}

unsigned int TTerrainShaderHAL::CalcFogColour()
{
	m_uiFogColour = GetFogColour(*GetRenderer()->GetCurrentRenderContext());
	return m_uiFogColour;
}

// ---------------------------------------------------------------------------------------------
// The environment map
// ---------------------------------------------------------------------------------------------

void TTerrainShaderHAL::EnableRenderEnvMap(bool enable)
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	g_bRenderingEnvMap = enable;
	if (!IsHighEndWater())
		return;
	if (enable)
	{
		// The reflection is a mirror image.
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
		device->SetRenderTarget(m_apWaterTargetSurfaces[m_iWaterTargetEnvMap], m_pWaterTargetDepth);
		device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, SKY_COLOUR, 1.0f, 0);
	}
	else
	{
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
		device->SetRenderTarget(m_pScreen, m_pScreenDepth);
	}
	device->SetPixelShader(0);
	SetRenderStates(device,
	                {{D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_SRCBLEND, D3DBLEND_ONE}, {D3DRS_DESTBLEND, D3DBLEND_ZERO}});
	SetStageStates(device, {{0, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
	                        {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
	                        {0, D3DTSS_COLORARG2, D3DTA_TFACTOR},
	                        {0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1}});
	DisableTextureStage(device, 1);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
}

void TTerrainShaderHAL::ClearEnvMap(unsigned int colour)
{
	IDirect3DSurface8* target = m_apWaterTargetSurfaces[m_iWaterTargetEnvMap];
	if (!IsHighEndWater() || target == nullptr)
		return;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->SetRenderTarget(target, nullptr);
	device->Clear(0, nullptr, D3DCLEAR_TARGET, colour, 1.0f, 0);
	m_uiEnvMapColour = colour;
}

// Only clears it: the original also draws a list of meshes that nothing adds to.
void TTerrainShaderHAL::RenderEnvMap()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	DWORD cullMode;
	device->GetRenderState(D3DRS_CULLMODE, &cullMode);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
	device->SetRenderTarget(m_apWaterTargetSurfaces[m_iWaterTargetEnvMap], m_pWaterTargetDepth);
	device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, SKY_COLOUR, 1.0f, 0);
	g_bRenderingEnvMap = false;
	device->SetRenderState(D3DRS_CULLMODE, cullMode);
	device->SetRenderTarget(m_pScreen, m_pScreenDepth);
}

// ---------------------------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------------------------

void TTerrainShaderHAL::SetLightColours(TVector3& ambient, TVector3& sun)
{
	m_oAmbientColour = ambient;
	m_oSunColour = sun;
}

void TTerrainShaderHAL::SetGrassModulateScale(float scale)
{
	m_fGrassModulateScale = scale;
}

void TTerrainShaderHAL::SetWaterHeight(float)
{
}

void TTerrainShaderHAL::SetDropletFreq(float frequency)
{
	m_fDropletFrequency = frequency;
}

void TTerrainShaderHAL::SetDropletMinMaxSize(float min, float max)
{
	m_fDropletMinSize = min;
	m_fDropletMaxSize = max;
}

void TTerrainShaderHAL::SetWindX(float x)
{
	m_fWindX = x;
}

void TTerrainShaderHAL::SetWindY(float y)
{
	m_fWindY = y;
}

float TTerrainShaderHAL::GetDropletFreq()
{
	return m_fDropletFrequency;
}

float TTerrainShaderHAL::GetWindX()
{
	return m_fWindX;
}

float TTerrainShaderHAL::GetWindY()
{
	return m_fWindY;
}

float TTerrainShaderHAL::GetDropletMinSize()
{
	return m_fDropletMinSize;
}

float TTerrainShaderHAL::GetDropletMaxSize()
{
	return m_fDropletMaxSize;
}

void TTerrainShaderHAL::SetSunTheta(float theta)
{
	GetUnusedSky().oSun.SetTheta(theta);
}

void TTerrainShaderHAL::SetSunIntensity(float intensity)
{
	GetUnusedSky().oSun.SetIntensity(intensity);
}

void TTerrainShaderHAL::SetBetaRayMult(float mult)
{
	GetUnusedSky().oAtmosphere.SetAtmBetaRayMult(mult);
}

void TTerrainShaderHAL::SetBetaMieMult(float mult)
{
	GetUnusedSky().oAtmosphere.SetAtmBetaMieMult(mult);
}

void TTerrainShaderHAL::SetInscatteringMult(float mult)
{
	GetUnusedSky().oAtmosphere.SetAtmInscatteringMult(mult);
}

void TTerrainShaderHAL::SetHG(float hg)
{
	GetUnusedSky().oAtmosphere.SetAtmHGg(hg);
}

void TTerrainShaderHAL::SetReflectance(float reflectance)
{
	GetUnusedSky().fReflectance = reflectance;
}

void TTerrainShaderHAL::SetScatteringNear(float distance)
{
	GetUnusedSky().oAtmosphere.SetNear(distance);
}

void TTerrainShaderHAL::SetScatteringFar(float distance)
{
	GetUnusedSky().oAtmosphere.SetFar(distance);
}

float TTerrainShaderHAL::GetSunTheta()
{
	return GetUnusedSky().oSun.GetTheta();
}

float TTerrainShaderHAL::GetSunIntensity()
{
	return GetUnusedSky().oSun.GetIntensity();
}

float TTerrainShaderHAL::GetBetaRayMult()
{
	return GetUnusedSky().oAtmosphere.GetAtmBetaRayMult();
}

float TTerrainShaderHAL::GetBetaMieMult()
{
	return GetUnusedSky().oAtmosphere.GetAtmBetaMieMult();
}

float TTerrainShaderHAL::GetInscatteringMult()
{
	return GetUnusedSky().oAtmosphere.GetAtmInscatteringMult();
}

float TTerrainShaderHAL::GetHG()
{
	return GetUnusedSky().oAtmosphere.GetAtmHGg();
}

float TTerrainShaderHAL::GetReflectance()
{
	return GetUnusedSky().fReflectance;
}

float TTerrainShaderHAL::GetScatteringNear()
{
	return GetUnusedSky().oAtmosphere.GetNear();
}

float TTerrainShaderHAL::GetScatteringFar()
{
	return GetUnusedSky().oAtmosphere.GetFar();
}

TSun* TTerrainShaderHAL::GetSun()
{
	return &GetUnusedSky().oSun;
}

TAtmosphere* TTerrainShaderHAL::GetAtmosphere()
{
	return &GetUnusedSky().oAtmosphere;
}

void TTerrainShaderHAL::SetSkyTex(int index, IDirect3DTexture8* texture)
{
	m_apSkyTextures[index] = texture;
}

void TTerrainShaderHAL::SetSkyBlend(int first, int second, float blend)
{
	m_iSkyTexture0 = first;
	m_iSkyTexture1 = second;
	m_fSkyBlend = blend;
}

// ---------------------------------------------------------------------------------------------
// What the graphics card can do
// ---------------------------------------------------------------------------------------------

namespace
{

bool CanRunShaders(const D3DCAPS8& caps)
{
	return caps.MaxSimultaneousTextures > 3 && (caps.VertexShaderVersion & 0xFFFF) >= 0x101 &&
	       (caps.PixelShaderVersion & 0xFFFF) >= 0x101;
}

} // namespace

bool TTerrainShaderHAL::IsCapableHighEndTerrain()
{
	const D3DCAPS8 caps = GetCaps(*GetRenderer());
	return CanRunShaders(caps) && (caps.TextureCaps & D3D8PTEXTURECAPS_VOLUMEMAP) != 0 && caps.MaxVolumeExtent > 7;
}

bool TTerrainShaderHAL::IsCapableTerrainDetailPass()
{
	const D3DCAPS8 caps = GetCaps(*GetRenderer());
	return caps.MaxSimultaneousTextures > 1 && (caps.TextureOpCaps & D3D8TEXOPCAPS_MODULATE) != 0;
}

bool TTerrainShaderHAL::IsCapableHighEndWater()
{
	return CanRunShaders(GetCaps(*GetRenderer()));
}

bool TTerrainShaderHAL::IsCapableGrass()
{
	return IsHighEndTerrain() || m_bLowEndAlpha;
}

void TTerrainShaderHAL::EnableHighEndTerrain(bool enable)
{
	m_bHighEndTerrain = IsCapableHighEndTerrain() && enable;
}

void TTerrainShaderHAL::EnableTerrainDetailPass(bool enable)
{
	m_bTerrainDetailPass = IsCapableTerrainDetailPass() && enable;
}

void TTerrainShaderHAL::EnableHighEndWater(bool enable)
{
	m_bHighEndWater = IsCapableHighEndWater() && enable;
}

bool TTerrainShaderHAL::IsHighEndTerrain()
{
	return m_bHighEndTerrain;
}

bool TTerrainShaderHAL::IsTerrainDetailPass()
{
	return m_bTerrainDetailPass;
}

bool TTerrainShaderHAL::IsHighEndWater()
{
	return m_bHighEndWater;
}

// ---------------------------------------------------------------------------------------------
// Getters
// ---------------------------------------------------------------------------------------------

TRenderD3DInterface* TTerrainShaderHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TShader::GetRenderer());
}

TOrderTable* TTerrainShaderHAL::GetOrderTable()
{
	return &m_oOrderTable;
}

unsigned int TTerrainShaderHAL::GetNumRendPackets()
{
	return GetOrderTable()->GetNumRendPackets();
}

IDirect3DTexture8* TTerrainShaderHAL::GetTerrainTexture()
{
	return IsHighEndTerrain() ? m_pTerrainTexture : m_pLowEndTerrainTexture;
}

unsigned long TTerrainShaderHAL::GetVertexShaderHandle()
{
	Validate();
	return m_uiVertexShader;
}

unsigned long TTerrainShaderHAL::GetPixelShaderHandle()
{
	Validate();
	return m_uiPixelShader;
}

bool TTerrainShaderHAL::IsVolumeTextureMipping() const
{
	return m_bVolumeTextureMipping;
}

} // namespace Toshi
