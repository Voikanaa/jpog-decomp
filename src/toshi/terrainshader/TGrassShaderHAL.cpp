#include "toshi/terrainshader/TGrassShaderHAL.h"

#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/LightScattering.h"
#include "toshi/renderd3d/ShaderHelpers.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TRenderContextD3D.h"
#include "toshi/renderd3d/TVertexBlockResource.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrainshader/TTerrainShaderHAL.h"

#include <algorithm>
#include <cmath>

namespace Toshi
{

using namespace jpog;

namespace
{

constexpr unsigned int NUM_TUFTS = 128; // of a mesh
constexpr unsigned int VERTICES_PER_TUFT = 8;
constexpr unsigned int INDICES_PER_TUFT = 12;
constexpr unsigned short NUM_VERTICES = NUM_TUFTS * VERTICES_PER_TUFT;
constexpr unsigned short NUM_INDICES = NUM_TUFTS * INDICES_PER_TUFT;

struct SharedVertex
{
	TVector3 oPosition;
	float u, v;
};

struct LowEndVertex
{
	TVector3 oPosition;
	float u, v;
	float fTerrainU, fTerrainV; // where the grass gets its colour
};

// Two pictures that cross each other, 1.6 wide and 2 high.
constexpr float TUFT[VERTICES_PER_TUFT][5] = {
    {-0.8f, -2.0f, 0.0f, 0.0f, 0.0f}, {0.8f, -2.0f, 0.0f, 1.0f, 0.0f},  {0.8f, 0.0f, 0.0f, 1.0f, 1.0f},
    {-0.8f, 0.0f, 0.0f, 0.0f, 1.0f},  {0.0f, -2.0f, -0.8f, 0.0f, 0.0f}, {0.0f, -2.0f, 0.8f, 1.0f, 0.0f},
    {0.0f, 0.0f, 0.8f, 1.0f, 1.0f},   {0.0f, 0.0f, -0.8f, 0.0f, 1.0f},
};
constexpr unsigned short TUFT_INDICES[INDICES_PER_TUFT] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};

// Where the tufts are, as parts of the size of a mesh.
constexpr float TUFT_CENTRES[NUM_TUFTS][2] = {
    {0.160626f, 0.531784f}, {0.096649f, 0.699358f}, {0.432496f, 0.364929f}, {0.41014f, 0.682968f},
    {0.766407f, 0.433291f}, {0.257051f, 0.804459f}, {0.60524f, 0.42676f},   {0.276993f, 0.18f},
    {0.0457f, 0.18722f},    {0.2f, 0.082947f},      {0.869247f, 0.167839f}, {0.0f, 0.09f},
    {0.004456f, 0.243934f}, {0.345824f, 0.535583f}, {0.490873f, 0.393574f}, {0.22f, 0.581512f},
    {0.170388f, 0.351056f}, {0.35f, 0.433833f},     {0.946647f, 0.776291f}, {0.669933f, 0.18597f},
    {0.942973f, 0.473327f}, {0.682936f, 0.947845f}, {0.439669f, 0.2f},      {0.506033f, 0.187661f},
    {0.286107f, 0.63f},     {0.944816f, 1.0f},      {0.86f, 0.91f},         {0.55574f, 0.171213f},
    {0.458102f, 0.273636f}, {0.915059f, 0.11f},     {0.162927f, 0.23f},     {0.768592f, 0.14f},
    {0.164395f, 0.904381f}, {0.182939f, 0.0f},      {0.673945f, 0.715581f}, {0.853793f, 0.413236f},
    {0.437462f, 0.14f},     {0.681857f, 0.439222f}, {0.453973f, 0.939564f}, {0.692208f, 0.54f},
    {0.879514f, 0.71f},     {0.937493f, 0.35f},     {0.436194f, 0.52f},     {0.065775f, 0.42f},
    {0.37757f, 0.776428f},  {0.768545f, 0.67998f},  {0.650763f, 0.05f},     {0.234488f, 0.41f},
    {0.240941f, 0.47f},     {0.269869f, 0.682395f}, {0.303746f, 0.989777f}, {0.51f, 0.727545f},
    {0.706435f, 0.31f},     {0.96f, 0.65f},         {0.89f, 0.591583f},     {0.576614f, 0.97f},
    {0.845828f, 0.49f},     {0.27f, 0.34f},         {1.0f, 0.94f},          {0.037774f, 0.491953f},
    {0.755997f, 0.87f},     {0.524786f, 0.454363f}, {0.35111f, 0.722914f},  {0.710947f, 0.38264f},
    {0.061508f, 0.0f},      {0.742328f, 0.0f},      {0.778499f, 0.221482f}, {0.178104f, 0.17f},
    {0.919655f, 0.855678f}, {0.584765f, 0.707989f}, {0.420855f, 0.602484f}, {0.938477f, 0.433432f},
    {0.353043f, 0.240941f}, {0.91647f, 0.243895f},  {0.689583f, 0.63363f},  {0.207992f, 0.745646f},
    {0.794708f, 0.343822f}, {0.030443f, 0.720068f}, {0.013733f, 0.842299f}, {0.666285f, 0.13f},
    {0.445656f, 0.81f},     {0.796509f, 0.51337f},  {0.448797f, 0.03f},     {0.616066f, 0.35f},
    {0.134962f, 0.471552f}, {0.152028f, 0.98552f},  {0.248036f, 0.263152f}, {0.0f, 0.576531f},
    {0.832297f, 0.643989f}, {0.55011f, 0.223596f},  {0.251358f, 0.93f},     {0.42f, 0.87f},
    {0.688107f, 0.8213f},   {0.26f, 0.0478f},       {0.776596f, 0.07f},     {0.056885f, 0.112249f},
    {0.791099f, 0.583063f}, {0.471713f, 0.08f},     {0.193353f, 0.64f},     {0.658099f, 0.27f},
    {0.383338f, 0.62f},     {0.608925f, 0.496281f}, {0.564331f, 0.060093f}, {0.55206f, 0.896506f},
    {0.59787f, 0.827387f},  {0.104971f, 0.292969f}, {0.089172f, 0.862574f}, {0.313714f, 0.873993f},
    {0.098752f, 0.552576f}, {0.11f, 0.363857f},     {0.840744f, 0.02f},     {1.0f, 0.300004f},
    {0.133647f, 0.799521f}, {0.350353f, 0.120983f}, {0.664026f, 0.892063f}, {0.4008f, 0.32817f},
    {0.288905f, 0.507352f}, {0.802383f, 0.809383f}, {0.432378f, 0.440443f}, {0.572867f, 0.382561f},
    {0.092133f, 0.758942f}, {0.727557f, 0.77753f},  {0.111429f, 0.154467f}, {0.512353f, 0.599243f},
    {0.96f, 0.040644f},     {0.992223f, 0.150192f}, {0.860361f, 0.286015f}, {0.590181f, 0.625551f}};

// The constants of the vertex shader.
enum : DWORD
{
	CONSTANT_PROJECTION = 0,    // from world to clip coordinates, 4 registers
	CONSTANT_POSITION = 4,      // of the mesh
	CONSTANT_COLOUR = 5,        //
	CONSTANT_TERRAIN_SCALE = 6, // from the position to the texture of the terrain
	CONSTANT_WIND = 7,          // how far the top of the grass moves
	CONSTANT_INSCATTERING = 8,  // the light that the air adds
	CONSTANT_FOG = 9,           // x + distance * y
	CONSTANT_AIR = 10,          // distance * y - x
};

// v2 is the height of the terrain under the tuft.
constexpr const char* VERTEX_SHADER = R"(
	vs.1.0
	mov r1, v2
	add r0.xz, v0.xzzz, c4.xzzz
	mad r0.xz, v0.y, c7.xzzz, r0.xzzz
	add r0.y, v0.y, r1.x
	sge r0.w, r0.z, r0.z
	m4x4 r7, r0, c0
	mul oT1.xy, r0.xzzz, c6.xyyy
	mov oT1.w, c6.z
	mov oD0, c5
	mov oD1.xyz, c8
	mov oPos, r7
	mad oD1.w, r7.z, c10.y, -c10.x
	mov oT0.xy, v1
	mov oT0.w, c6.z
	mad oFog.x, r7.z, c9.y, c9.x
)";

// The colour comes from the texture of the terrain.
constexpr const char* PIXEL_SHADER = R"(
	ps.1.1
	tex t0
	tex t1
	mul r0, t0, t1
	lrp r0.xyz, v1.w, v1, r0
	mul r0.w, r0.w, v0.w
)";

struct ShaderBase
{
	static inline AbstractClass m_sClass{"TGrassShader", TShader::m_sClass};
};
struct MaterialBase
{
	static inline AbstractClass m_sClass{"TGrassMaterial", TMaterial::m_sClass};
};
struct MeshBase
{
	static inline AbstractClass m_sClass{"TGrassMesh", TMesh::m_sClass};
};

// See SetSunTheta.
UnusedSky& GetUnusedSky()
{
	static UnusedSky s_oSky;
	return s_oSky;
}

// The colour stays when the light scattering is switched off, as in the original.
TVector4 s_oColour(1.0f, 1.0f, 1.0f, 1.0f);

// Loads the grass texture instead of the old one.
TTextureResource* ReplaceTexture(TRenderInterface& renderer, TTextureResource* old, bool highEnd)
{
	if (old != nullptr)
	{
		old->DestroyResource();
		renderer.FlushDyingResources();
	}
	auto* textures =
	    static_cast<TTextureFactory*>(renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY));
	TTextureResource* texture = textures->CreateTextureFromFile(
	    highEnd ? "Data/Terrain/GrassType1_128.dds" : "Data/Terrain/GrassType1low_128.dds", 0);
	// The original crashes if the file is missing.
	if (texture != nullptr)
		texture->Validate();
	return texture;
}

TVector2 Rotate(float x, float z, float sin, float cos)
{
	return TVector2(x * cos - z * sin, x * sin + z * cos);
}

float GetFraction(float value)
{
	return value - static_cast<float>(TMath::FloorToInt(value));
}

} // namespace

JPOG_DEFINE_CLASS(TGrassMaterialHAL, MaterialBase)
JPOG_DEFINE_CLASS(TGrassMeshHAL, MeshBase)
JPOG_DEFINE_CLASS(TGrassShaderHAL, ShaderBase)

// ---------------------------------------------------------------------------------------------
// TGrassMaterialHAL
// ---------------------------------------------------------------------------------------------

TGrassMaterialHAL::TGrassMaterialHAL() = default;
TGrassMaterialHAL::TGrassMaterialHAL(const TGrassMaterialHAL& other) = default;

TGrassMaterialHAL::~TGrassMaterialHAL()
{
	if (TRegMaterial* regMaterial = GetRegMaterial())
		regMaterial->GetOrderTable()->DeregisterMaterial(regMaterial);
}

void TGrassMaterialHAL::PreRender()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (auto* texture = static_cast<TTextureResourceHAL*>(m_pTexture))
	{
		texture->Validate();
		if (texture->GetD3DTexture() != nullptr)
			device->SetTexture(0, texture->GetD3DTexture());
	}
	auto* terrain = static_cast<TTerrainShaderHAL*>(GetShader()->GetTerrain()->GetTerrainShader());
	if (IDirect3DTexture8* colours = terrain->GetTerrainTexture())
		device->SetTexture(1, colours);
	if ((GetFlags() & FLAG_TWO_SIDED) != 0)
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetTextureStageState(0, D3D8TSS_MIPFILTER, D3DTEXF_LINEAR);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
	device->SetTextureStageState(0, D3D8TSS_MIPMAPLODBIAS, 0);
	device->SetTextureStageState(1, D3D8TSS_MIPMAPLODBIAS, 0);
}

void TGrassMaterialHAL::PostRender()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->SetTexture(0, nullptr);
	device->SetTexture(1, nullptr);
	if ((GetFlags() & FLAG_TWO_SIDED) != 0)
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	device->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
}

TGrassShaderHAL* TGrassMaterialHAL::GetShader()
{
	return static_cast<TGrassShaderHAL*>(TMaterial::GetShader());
}

TRenderD3DInterface* TGrassMaterialHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TMaterial::GetRenderer());
}

// ---------------------------------------------------------------------------------------------
// TGrassMeshHAL
// ---------------------------------------------------------------------------------------------

TGrassMeshHAL::TGrassMeshHAL() = default;
TGrassMeshHAL::TGrassMeshHAL(const TGrassMeshHAL& other) = default;
TGrassMeshHAL::~TGrassMeshHAL() = default;

bool TGrassMeshHAL::Render()
{
	if (!Validate() || !TMesh::Render())
		return false;
	GetMaterial()->GetRegMaterial()->AddRenderPacket(this);
	return true;
}

bool TGrassMeshHAL::Allocate()
{
	IDirect3DDevice8* device = static_cast<TRenderD3DInterface*>(GetRenderer())->GetD3DDevice();
	if (m_pVertexBuffer != nullptr || device == nullptr)
		return true;
	const UINT vertexSize = GetShader()->HighEndGrassStatus() ? sizeof(float) : sizeof(LowEndVertex);
	const HRESULT result = device->CreateVertexBuffer(NUM_VERTICES * vertexSize, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY,
	                                                  0, D3DPOOL_DEFAULT, &m_pVertexBuffer);
	TRenderD3DInterface::TD3DAssert(result, "Unable to create a grass vertex buffer!");
	return SUCCEEDED(result);
}

void TGrassMeshHAL::Deallocate()
{
	if (m_pVertexBuffer != nullptr)
		m_pVertexBuffer->Release();
	m_pVertexBuffer = nullptr;
	m_iSectionFlags = 0;
}

bool TGrassMeshHAL::ComputeHeightStream()
{
	const TTerrainInterface* terrain = GetShader()->GetTerrain();
	if (terrain == nullptr)
		return true;
	// The original crashes without a device.
	if (!Allocate() || m_pVertexBuffer == nullptr)
		return false;
	BYTE* data;
	const HRESULT result = m_pVertexBuffer->Lock(0, 0, &data, 0);
	TRenderD3DInterface::TD3DAssert(result, "Couldn't lock grass vertex buffer!");
	if (FAILED(result))
		return false;

	const bool highEnd = GetShader()->HighEndGrassStatus();
	const TVector2* centres = GetShader()->GetType1CentreArray();
	auto* heights = reinterpret_cast<float*>(data);
	auto* vertices = reinterpret_cast<LowEndVertex*>(data);
	float sum = 0.0f;
	for (unsigned int i = 0; i < NUM_TUFTS; ++i)
	{
		TVector3 place(centres[i].x + m_oPosition.x, 0.0f, centres[i].y + m_oPosition.z);
		place.y = -terrain->GetLODHeight(place.x, place.z);
		sum -= place.y;
		if (highEnd)
		{
			heights = std::fill_n(heights, VERTICES_PER_TUFT, place.y);
			continue;
		}
		// The same every time the grass gets here, but it looks random.
		const float random1 = GetFraction((17.0f * place.x + 13.0f * place.z) * (1.0f / 19.0f));
		const float random2 = GetFraction((19.0f * place.x + 11.0f * place.z) * (1.0f / 17.0f));
		const float height = random1 * 0.6f + 0.4f;
		const float width = random2 * 1.1f + 1.1f;
		float sin;
		float cos;
		TMath::SinCos(GetFraction(width) * TMath::HALF_PI, sin, cos);
		for (const auto& vertex : TUFT)
		{
			const TVector2 offset = Rotate(vertex[0], vertex[2], sin, cos);
			vertices->oPosition =
			    TVector3(offset.x * width + place.x, vertex[1] * height + place.y, offset.y * width + place.z);
			vertices->u = vertex[3];
			vertices->v = vertex[4];
			vertices->fTerrainU = place.x * (1.0f / 1024.0f);
			vertices->fTerrainV = place.z * (1.0f / 1024.0f);
			++vertices;
		}
	}
	m_pVertexBuffer->Unlock();
	m_oAverageCentre = TVector3(m_oPosition.x + 8.0f, sum * (1.0f / NUM_TUFTS), m_oPosition.z + 8.0f);
	return true;
}

TVector3& TGrassMeshHAL::GetAverageWorldspaceCentre()
{
	return m_oAverageCentre;
}

IDirect3DVertexBuffer8* TGrassMeshHAL::GetDynamicVertexBuffer()
{
	return m_pVertexBuffer;
}

TGrassMaterialHAL* TGrassMeshHAL::GetMaterial()
{
	return static_cast<TGrassMaterialHAL*>(TMesh::GetMaterial());
}

TGrassShaderHAL* TGrassMeshHAL::GetShader()
{
	return static_cast<TGrassShaderHAL*>(TMesh::GetShader());
}

// ---------------------------------------------------------------------------------------------
// TGrassShaderHAL
// ---------------------------------------------------------------------------------------------

// Stream 0: three floats for v0 and two for v1; stream 1: a float for v2.
const unsigned long TGrassShaderHAL::SHADERDECL[] = {0x20000000, 0x40020000, 0x40010001,
                                                     0x20000001, 0x40000002, 0xFFFFFFFF};
const float TGrassShaderHAL::TYPE1PATCHSIZEX = 16.0f;
const float TGrassShaderHAL::TYPE1PATCHSIZEZ = 16.0f;
const float TGrassShaderHAL::TYPE1GHEIGHT = 2.0f;
const float TGrassShaderHAL::TYPE1GWIDTH = 1.6f;
const float TGrassShaderHAL::TYPE1GWIDTHON2 = 0.8f;

TGrassShaderHAL::TGrassShaderHAL()
    : m_uiVertexShader(NO_SHADER), m_uiPixelShader(NO_SHADER), m_oOrderTable(this, 1000, 5000), m_fAlphaFar(90.0f)
{
	TGrassShaderHAL::SetAlphaNear(60.0f);
	TGrassShaderHAL::SetAlphaFar(m_fAlphaFar);
}

TGrassShaderHAL::~TGrassShaderHAL() = default;

bool TGrassShaderHAL::Create(TTerrainInterface* terrain)
{
	m_pTerrain = terrain;
	m_bHighEndGrass = HighEndGrassCapable();
	if (!m_bHighEndGrass)
		m_bLightScattering = false;

	TRenderInterface* renderer = GetRenderer();
	TVertexFactoryFormat format = {};
	format.m_uiNumStreams = 1;
	format.m_aStreams[0].uiVertexSize = sizeof(SharedVertex);
	m_pVertexFactory = static_cast<TVertexFactoryResource*>(
	    renderer->CreateResource(TClass::Find("TVertexFactoryResource", nullptr), "VFGRASSS",
	                             renderer->GetSystemResource(TRenderInterface::SYSRESOURCE_VFACTORIES)));
	static_cast<TVertexFactoryResourceInterface*>(m_pVertexFactory)->Create(&format, NUM_VERTICES, 0);
	m_pIndexFactory =
	    static_cast<TIndexFactoryResource*>(renderer->GetSystemResource(TRenderInterface::SYSRESOURCE_IFSYS));

	m_pMaterial = CreateMaterial(nullptr);
	m_pMaterial->Create();
	if (GetRenderer()->GetD3DDevice() != nullptr)
		m_pTexture = ReplaceTexture(*renderer, m_pTexture, m_bHighEndGrass);
	m_pMaterial->m_pTexture = m_pTexture;
	m_pMaterial->SetFlag(FLAG_TWO_SIDED, true);
	CreateMeshType1();
	EnableGrass(true);
	return TResource::Create();
}

void TGrassShaderHAL::ResetGrass(TTerrainInterface* terrain)
{
	m_pTerrain = terrain;
	SetAlphaNear(60.0f);
	SetAlphaFar(90.0f);
	if (m_pMaterial == nullptr)
	{
		m_pMaterial = CreateMaterial(nullptr);
		m_pMaterial->Create();
	}
	if (GetRenderer()->GetD3DDevice() != nullptr)
	{
		m_pTexture = ReplaceTexture(*GetRenderer(), m_pTexture, m_bHighEndGrass);
		m_pMaterial->m_pTexture = m_pTexture;
	}
}

void TGrassShaderHAL::OnDestroy()
{
	DestroyMeshType1();
	if (m_pTexture != nullptr)
		m_pTexture->DestroyResource();
	m_pTexture = nullptr;
	if (m_pVertexFactory != nullptr)
		m_pVertexFactory->DestroyResource();
	m_pVertexFactory = nullptr;
	m_pTerrain = nullptr;
	TGrassShader::OnDestroy();
}

bool TGrassShaderHAL::Validate()
{
	if (IsValid())
		return true;
	if (m_bHighEndGrass)
	{
		IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
		if (device == nullptr)
			return false;
		HRESULT result = device->CreateVertexShader(SHADERDECL, GetTokens(AssembleShader(VERTEX_SHADER)),
		                                            &m_uiVertexShader, GetVertexShaderUsage(GetRenderer()));
		TRenderD3DInterface::TD3DAssert(result, "Failure to create the vertex shader");
		if (FAILED(result))
			return false;
		result = device->CreatePixelShader(GetTokens(AssembleShader(PIXEL_SHADER)), &m_uiPixelShader);
		TRenderD3DInterface::TD3DAssert(result, "Failure to create the pixel shader");
		if (FAILED(result))
			return false;
	}
	ValidateMeshType1();
	return TGrassShader::Validate();
}

void TGrassShaderHAL::Invalidate()
{
	if (!IsValid())
		return;
	if (m_bHighEndGrass)
	{
		IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
		device->DeleteVertexShader(m_uiVertexShader);
		m_uiVertexShader = NO_SHADER;
		DeletePixelShader(device, m_uiPixelShader);
	}
	InvalidateMeshType1();
	TGrassShader::Invalidate();
}

bool TGrassShaderHAL::OnLostDevice()
{
	Invalidate();
	return true;
}

bool TGrassShaderHAL::OnResetDevice()
{
	Validate();
	return true;
}

TGrassMaterial* TGrassShaderHAL::CreateMaterial(const char* name)
{
	auto* material =
	    static_cast<TGrassMaterialHAL*>(GetRenderer()->CreateResource(&TGrassMaterialHAL::m_sClass, name, this));
	material->SetShader(this);
	m_oOrderTable.RegisterMaterial(material);
	return material;
}

TGrassMesh* TGrassShaderHAL::CreateMesh(const char* name)
{
	auto* mesh = static_cast<TGrassMeshHAL*>(GetRenderer()->CreateResource(&TGrassMeshHAL::m_sClass, name, this));
	mesh->SetShader(this);
	mesh->SetMaterial(m_pMaterial);
	return mesh;
}

void TGrassShaderHAL::CreateMeshType1()
{
	TRandom random;
	if (m_bHighEndGrass && m_pVertexPool == nullptr)
		m_pVertexPool = static_cast<TVertexPoolResource*>(
		    static_cast<TVertexFactoryResourceInterface*>(m_pVertexFactory)->CreatePool(NUM_VERTICES, 1));
	if (m_pIndexPool == nullptr)
		m_pIndexPool = static_cast<TIndexPoolResource*>(
		    static_cast<TIndexFactoryResourceInterface*>(m_pIndexFactory)->CreatePool(2 * NUM_INDICES, 0x11));

	if (m_aCentres == nullptr)
		m_aCentres = new TVector2[NUM_TUFTS];
	for (unsigned int i = 0; i < NUM_TUFTS; ++i)
		m_aCentres[i] = TVector2(TUFT_CENTRES[i][0] * TYPE1PATCHSIZEX, TUFT_CENTRES[i][1] * TYPE1PATCHSIZEZ);

	TVertexPoolResourceInterface::LockBuffer vertexBuffer = {};
	if (m_bHighEndGrass && m_pVertexPool->Lock(&vertexBuffer))
	{
		auto* vertices = static_cast<SharedVertex*>(vertexBuffer.apStreams[0]);
		for (unsigned int i = 0; i < NUM_TUFTS; ++i)
		{
			const float height = random.GetFloat() * 0.5f + 0.5f;
			const float width = random.GetFloat() * 1.1f + 1.1f;
			float sin;
			float cos;
			TMath::SinCos(TMath::HALF_PI * random.GetFloat(), sin, cos);
			for (const auto& vertex : TUFT)
			{
				const TVector2 offset = Rotate(vertex[0] * width, vertex[2] * width, sin, cos);
				const TVector3 position(offset.x + m_aCentres[i].x, vertex[1] * height, offset.y + m_aCentres[i].y);
				*vertices++ = {position, vertex[3], vertex[4]};
			}
		}
		m_pVertexPool->Unlock(NUM_VERTICES);
	}
	TIndexPoolResourceInterface::LockBuffer indexBuffer = {};
	if (m_pIndexPool->Lock(&indexBuffer))
	{
		unsigned short* indices = indexBuffer.pIndices;
		for (unsigned int i = 0; i < NUM_TUFTS; ++i)
			for (const unsigned short index : TUFT_INDICES)
				*indices++ = static_cast<unsigned short>(i * VERTICES_PER_TUFT + index);
		m_pIndexPool->Unlock(NUM_INDICES);
	}
}

void TGrassShaderHAL::DestroyMeshType1()
{
	InvalidateMeshType1();
	if (m_pIndexPool != nullptr)
		m_pIndexPool->DestroyResource();
	m_pIndexPool = nullptr;
	if (m_pVertexPool != nullptr)
		m_pVertexPool->DestroyResource();
	m_pVertexPool = nullptr;
	delete[] m_aCentres;
	m_aCentres = nullptr;
}

void TGrassShaderHAL::ValidateMeshType1()
{
	if (m_pVertexPool != nullptr)
		m_pVertexPool->Validate();
	if (m_pIndexPool != nullptr)
		m_pIndexPool->Validate();
}

void TGrassShaderHAL::InvalidateMeshType1()
{
	if (m_pVertexPool != nullptr)
		m_pVertexPool->Invalidate();
	if (m_pIndexPool != nullptr)
		m_pIndexPool->Invalidate();
}

void TGrassShaderHAL::Flush()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (m_pTerrain == nullptr)
		return;
	auto& context = static_cast<TRenderContextD3D&>(*GetRenderer()->GetCurrentRenderContext());
	float fogStart;
	float fogEnd;
	context.GetFogDistance(fogStart, fogEnd);
	const auto setBlending = [device]
	{
		device->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		device->SetRenderState(D3DRS_ALPHAREF, 0x80);
		device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
	};
	const auto setAddressMode = [device](DWORD stage, DWORD mode)
	{
		device->SetTextureStageState(stage, D3D8TSS_ADDRESSU, mode);
		device->SetTextureStageState(stage, D3D8TSS_ADDRESSV, mode);
	};

	const auto setTextureStage = [device](DWORD stage, DWORD colourOperation, DWORD colour1, DWORD colour2,
	                                      DWORD alphaOperation, DWORD alpha1, DWORD alpha2)
	{
		device->SetTextureStageState(stage, D3DTSS_COLOROP, colourOperation);
		device->SetTextureStageState(stage, D3DTSS_COLORARG1, colour1);
		device->SetTextureStageState(stage, D3DTSS_COLORARG2, colour2);
		device->SetTextureStageState(stage, D3DTSS_ALPHAOP, alphaOperation);
		device->SetTextureStageState(stage, D3DTSS_ALPHAARG1, alpha1);
		device->SetTextureStageState(stage, D3DTSS_ALPHAARG2, alpha2);
	};

	if (m_bHighEndGrass)
	{
		TRenderD3DInterface::TD3DAssert(device->SetVertexShader(GetVertexShaderHandle()), nullptr);
		TRenderD3DInterface::TD3DAssert(device->SetPixelShader(m_uiPixelShader), nullptr);
		setBlending();
		setTextureStage(0, D3DTOP_MODULATE, D3DTA_CURRENT, D3DTA_TEXTURE, D3DTOP_MODULATE, D3DTA_CURRENT,
		                D3DTA_TEXTURE);
		DisableTextureStage(device, 1);
		setAddressMode(1, D3DTADDRESS_WRAP);
		if (m_bLightScattering)
		{
			device->SetRenderState(D3DRS_FOGENABLE, FALSE);
			SetConstant(device, CONSTANT_FOG, TVector4(0.0f, 0.0f, 0.0f, 0.0f));
		}
		else
		{
			SetConstant(device, CONSTANT_INSCATTERING, TVector4(0.0f, 0.0f, 0.0f, 0.0f));
			SetFog(device, context, 1.0f, 0.0f);
			const float oneOverLength = 1.0f / (fogEnd - fogStart);
			SetConstant(device, CONSTANT_AIR, TVector4(0.0f, 0.0f, 0.0f, 0.0f));
			SetConstant(device, CONSTANT_FOG, TVector4(fogEnd * oneOverLength, -oneOverLength, 1.0f, 0.0f));
		}
		const TMatrix44& worldView = context.GetWorldViewMatrix();
		SetMatrix(device, CONSTANT_PROJECTION, MultiplyLikeD3DX(worldView, context.GetViewProjectionMatrix()));
		TMatrix44 viewWorld = worldView;
		viewWorld.InvertOrthogonal();
		viewWorld.GetTranslate(m_oCamera);
	}
	else
	{
		device->SetTransform(D3DTS_VIEW, ToD3D(TMatrix44::IDENTITY));
		device->SetTransform(D3DTS_PROJECTION, ToD3D(context.GetViewProjectionMatrix()));
		device->SetTransform(D3D8TS_WORLD, ToD3D(context.GetModelViewMatrix()));
		setAddressMode(0, D3DTADDRESS_WRAP);
		device->SetTextureStageState(0, D3D8TSS_MINFILTER, D3DTEXF_LINEAR);
		device->SetTextureStageState(0, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR);
		device->SetTextureStageState(0, D3D8TSS_MIPFILTER, D3DTEXF_POINT);
		setAddressMode(1, D3DTADDRESS_CLAMP);
		device->SetTextureStageState(1, D3D8TSS_MINFILTER, D3DTEXF_LINEAR);
		device->SetTextureStageState(1, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR);
		device->SetTextureStageState(1, D3D8TSS_MIPFILTER, D3DTEXF_POINT);
		// The colour of the terrain, and the alpha of the texture times that of the mesh.
		device->SetRenderState(D3DRS_TEXTUREFACTOR, 0xFFFFFFFF);
		setTextureStage(0, D3DTOP_SELECTARG1, D3DTA_TEXTURE, D3DTA_CURRENT, D3DTOP_BLENDFACTORALPHA, D3DTA_TEXTURE,
		                D3DTA_TFACTOR);
		setTextureStage(1, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_CURRENT, D3DTOP_MODULATE, D3DTA_TEXTURE,
		                D3DTA_CURRENT);
		DisableTextureStage(device, 2);
		device->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
		setBlending();
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		SetFog(device, context, fogStart, fogEnd);
		device->SetVertexShader(D3DFVF_XYZ | D3DFVF_TEX2);
		device->SetPixelShader(0);
	}
	device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
	m_oOrderTable.Render();
	device->SetPixelShader(0);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
}

void TGrassShaderHAL::Render(TRenderPacket* packet)
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	auto* mesh = static_cast<TGrassMeshHAL*>(packet->GetMesh());
	const TVector3& position = mesh->m_oPosition;
	TIndexBlockResource::HALBuffer indices = {};
	const auto draw = [&](unsigned int numVertices)
	{
		device->SetIndices(indices.pBuffer, 0);
		const HRESULT result = device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, numVertices, indices.uiOffset,
		                                                    m_pIndexPool->GetNumIndices() / 3);
		TRenderD3DInterface::TD3DAssert(result, nullptr);
	};
	if (!m_bHighEndGrass)
	{
		TMatrix44 viewWorld = GetRenderer()->GetCurrentRenderContext()->GetWorldViewMatrix();
		viewWorld.InvertOrthogonal();
		TVector3 toCamera;
		viewWorld.GetTranslate(toCamera);
		toCamera.Subtract(position);
		const float distance = std::min(std::max(toCamera.Magnitude(), m_fAlphaNear), m_fAlphaFar);
		const float alpha = 1.0f - (distance - m_fAlphaNear) / (m_fAlphaFar - m_fAlphaNear);
		if (!(alpha > 0.0f))
			return;
		device->SetRenderState(D3DRS_TEXTUREFACTOR, static_cast<DWORD>(alpha * 255.0f) << 24 | 0xFFFFFF);
		m_pIndexPool->GetHAL(&indices);
		device->SetStreamSource(0, mesh->m_pVertexBuffer, sizeof(LowEndVertex));
		draw(NUM_VERTICES);
		return;
	}

	SetConstant(device, CONSTANT_POSITION, TVector4(position.x, position.y, position.z - 1.0f, 0.0f));
	TVector3 toCamera = m_oCamera;
	if (m_bLightScattering)
		SetTerrainScatteringConstantsGrass(mesh->GetAverageWorldspaceCentre(), toCamera, &s_oColour.x);
	toCamera.Subtract(position);
	const float distance2 = toCamera.MagnitudeSq();
	if (distance2 >= m_fAlphaFar2)
		return;
	s_oColour.w = 1.0f;
	if (distance2 > m_fAlphaNear2)
		s_oColour.w = (TMath::Sqrt(distance2) - m_fAlphaNear) * -m_fOneOverAlphaRange + 1.0f;
	device->SetRenderState(D3DRS_ALPHAREF, static_cast<DWORD>(s_oColour.w * 128.0f));
	SetConstant(device, CONSTANT_COLOUR, s_oColour);
	SetConstant(device, CONSTANT_TERRAIN_SCALE, TVector4(1.0f / 1024.0f, 1.0f / 1024.0f, 1.0f, 1.0f));

	const float time = GetRenderer()->GetKernelInterface()->GetSystemTimer()->GetCurrent();
	// The sine and the cosine are only rounded with the next operation.
	const double sin = std::sin(static_cast<double>(position.x + time));
	const double cos = std::cos(static_cast<double>(position.z + time));
	const float windX = static_cast<float>(sin * (1.0f / 6.0f)) * m_oWind.x;
	const float windZ = static_cast<float>(cos + 0.5) * (1.0f / 6.0f) * m_oWind.z;
	SetConstant(device, CONSTANT_WIND, TVector4(windX, 0.0f, windZ, 1.0f));
	if (mesh->m_iType != 0)
		return;

	TVertexBlockResource::HALBuffer vertices = {};
	m_pVertexPool->GetHAL(&vertices);
	m_pIndexPool->GetHAL(&indices);
	TRenderD3DInterface::TD3DAssert(device->SetStreamSource(0, vertices.apStreams[0], sizeof(SharedVertex)), nullptr);
	TRenderD3DInterface::TD3DAssert(device->SetStreamSource(1, mesh->m_pVertexBuffer, sizeof(float)), nullptr);
	draw(m_pVertexPool->GetNumVertices());
}

void TGrassShaderHAL::SetTerrainScatteringConstantsGrass(TVector3& centre, TVector3& camera, float* colour)
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	const LightScattering scattering = GetLightScattering(*GetRenderer()->GetCurrentRenderContext(), centre, camera);
	const float start = scattering.fStart * scattering.fOneOverLength;
	SetConstant(device, CONSTANT_INSCATTERING, scattering.oInscattering);
	SetConstant(device, CONSTANT_AIR, TVector4(start, scattering.fOneOverLength, 1.0f, 0.0f));
	SetConstant(device, CONSTANT_FOG, TVector4(-start, scattering.fOneOverLength, 1.0f, 0.0f));
	colour[0] = scattering.oExtinction.x;
	colour[1] = scattering.oExtinction.y;
	colour[2] = scattering.oExtinction.z;
}

bool TGrassShaderHAL::IsLightScattering()
{
	return m_bLightScattering;
}

void TGrassShaderHAL::SetLightScattering(bool enable)
{
	m_bLightScattering = enable && m_bHighEndGrass;
}

void TGrassShaderHAL::SetSunTheta(float theta)
{
	GetUnusedSky().oSun.SetTheta(theta);
}

void TGrassShaderHAL::SetSunIntensity(float intensity)
{
	GetUnusedSky().oSun.SetIntensity(intensity);
}

void TGrassShaderHAL::SetBetaRayMult(float mult)
{
	GetUnusedSky().oAtmosphere.SetAtmBetaRayMult(mult);
}

void TGrassShaderHAL::SetBetaMieMult(float mult)
{
	GetUnusedSky().oAtmosphere.SetAtmBetaMieMult(mult);
}

void TGrassShaderHAL::SetInscatteringMult(float mult)
{
	GetUnusedSky().oAtmosphere.SetAtmInscatteringMult(mult);
}

void TGrassShaderHAL::SetHG(float hg)
{
	GetUnusedSky().oAtmosphere.SetAtmHGg(hg);
}

void TGrassShaderHAL::SetReflectance(float reflectance)
{
	GetUnusedSky().fReflectance = reflectance;
}

float TGrassShaderHAL::GetSunTheta()
{
	return GetUnusedSky().oSun.GetTheta();
}

float TGrassShaderHAL::GetSunIntensity()
{
	return GetUnusedSky().oSun.GetIntensity();
}

float TGrassShaderHAL::GetBetaRayMult()
{
	return GetUnusedSky().oAtmosphere.GetAtmBetaRayMult();
}

float TGrassShaderHAL::GetBetaMieMult()
{
	return GetUnusedSky().oAtmosphere.GetAtmBetaMieMult();
}

float TGrassShaderHAL::GetInscatteringMult()
{
	return GetUnusedSky().oAtmosphere.GetAtmInscatteringMult();
}

float TGrassShaderHAL::GetHG()
{
	return GetUnusedSky().oAtmosphere.GetAtmHGg();
}

float TGrassShaderHAL::GetReflectance()
{
	return GetUnusedSky().fReflectance;
}

void TGrassShaderHAL::SetAmbient(TVector3& ambient)
{
	m_oAmbient = ambient;
}

void TGrassShaderHAL::SetSun(TVector3& sun)
{
	m_oSun = sun;
}

void TGrassShaderHAL::SetAlphaNear(float distance)
{
	m_fAlphaNear = distance;
	m_fAlphaNear2 = distance * distance;
	m_fOneOverAlphaRange = 1.0f / (m_fAlphaFar - distance);
}

void TGrassShaderHAL::SetAlphaFar(float distance)
{
	m_fAlphaFar = distance;
	m_fAlphaFar2 = distance * distance;
	m_fOneOverAlphaRange = 1.0f / (distance - m_fAlphaNear);
}

float TGrassShaderHAL::GetAlphaNear()
{
	return m_fAlphaNear;
}

float TGrassShaderHAL::GetAlphaFar()
{
	return m_fAlphaFar;
}

bool TGrassShaderHAL::IsCapableGrass(TTerrainShader* terrain)
{
	if (terrain == nullptr && m_pTerrain != nullptr)
		terrain = m_pTerrain->GetTerrainShader();
	if (terrain == nullptr)
		return true;
	if (!terrain->IsCapableGrass())
		return false;
	const D3DCAPS8 caps = GetCaps(*GetRenderer());
	return caps.MaxSimultaneousTextures >= 2 && (caps.TextureOpCaps & D3D8TEXOPCAPS_MODULATE) != 0;
}

bool TGrassShaderHAL::IsGrass()
{
	return m_bGrass;
}

void TGrassShaderHAL::EnableGrass(bool enable)
{
	m_bGrass = IsCapableGrass(nullptr) && enable;
}

bool TGrassShaderHAL::HighEndGrassCapable()
{
	const D3DCAPS8 caps = GetCaps(*GetRenderer());
	return (caps.VertexShaderVersion & 0xFFFF) > 0x100 && (caps.PixelShaderVersion & 0xFFFF) > 0x100;
}

bool TGrassShaderHAL::HighEndGrassStatus()
{
	return m_bHighEndGrass;
}

unsigned long TGrassShaderHAL::GetVertexShaderHandle()
{
	Validate();
	return m_uiVertexShader;
}

unsigned long TGrassShaderHAL::GetPixelShaderHandle()
{
	return m_uiPixelShader;
}

TOrderTable* TGrassShaderHAL::GetOrderTable()
{
	return &m_oOrderTable;
}

TRenderD3DInterface* TGrassShaderHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TGrassShader::GetRenderer());
}

TVector2* TGrassShaderHAL::GetType1CentreArray()
{
	return m_aCentres;
}

float TGrassShaderHAL::QuickExp(float x)
{
	return jpog::QuickExp(x);
}

} // namespace Toshi
