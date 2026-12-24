#include "toshi/sysshader/TSysShader.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/ShaderAssembler.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TRenderContextD3D.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"
#include "toshi/renderd3d/TTextureResourceHAL.h"
#include "toshi/renderd3d/TVertexBlockResource.h"

#include <bit>
#include <cstdint>
#include <vector>

namespace Toshi
{

namespace
{

constexpr unsigned long NO_SHADER = 0xFFFFFFFF;
constexpr DWORD VERTEX_FORMAT = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1;

// The constants of the vertex shaders.
enum : DWORD
{
	CONSTANT_PROJECTION = 0,     // from model to clip coordinates, 4 registers
	CONSTANT_COLOUR = 4,         // of the material
	CONSTANT_LIGHTS = 6,         // the ambient and the sun's colour; no shader here uses them
	CONSTANT_MODEL_VIEW = 17,    // 4 registers
	CONSTANT_CAMERA = 21,        // in model coordinates
	CONSTANT_SUN_DIRECTION = 22, //
	CONSTANT_NUMBERS = 23,       // 1, 1 / log(2), 0 and 0.08
	CONSTANT_BETA_1_PLUS_2 = 24, // the atmosphere's
	CONSTANT_REFLECTANCE = 25,   // of the ground
	CONSTANT_HG = 26,            // the atmosphere's
	CONSTANT_BETA_DASH_1 = 27,   // the atmosphere's
	CONSTANT_BETA_DASH_2 = 28,   // the atmosphere's
	CONSTANT_ONE_OVER_BETA = 29, // the atmosphere's
	CONSTANT_MULTIPLIERS = 30,   // the atmosphere's extinction and inscattering
	CONSTANT_SUN_COLOUR = 31,    // and its intensity
	CONSTANT_32 = 32,            // no shader here uses it
	CONSTANT_UP = 33,            // no shader here uses it
	CONSTANT_FOG = 34,           // start, 1 / length, and 1
	CONSTANT_SCATTERING = 35,    // start, 1 / length, and 1
	CONSTANT_EXPONENTIAL = 36,   // for the approximation of exp()
};

constexpr const char* VERTEX_SHADER = R"(
	vs.1.0
	m4x4 r7, v0, c0
	mov oPos, r7
	mul oD0, v1, c4
	mov oT0.xy, v2

	; Fog that gets thicker linearly
	sge r7.y, r7.z, c34.x
	add r7.z, r7.z, -c34.x
	mul r7.z, r7.z, r7.y
	mul r7.z, r7.z, c34.y
	add oFog.x, c34.z, -r7.z
)";

// Hoffman and Preetham's model of the light that the air scatters, see TAtmosphere. The pixel shader mixes the
// result (oD1) with the picture by its alpha.
constexpr const char* SCATTERING_VERTEX_SHADER = R"(
	vs.1.1
	m4x4 oPos, v0, c0
	mov oT0.xy, v2
	mov r8, v0

	; r1 = direction to the camera
	add r1, c21, -r8
	dp3 r1.w, r1, r1
	rsq r1.w, r1.w
	mul r1, r1, r1.w

	; r0.x = cosine of the angle to the sun, r0.y = 1 + its square
	dp3 r0.x, r1, c22
	max r0.x, r0.x, c23.z
	mad r0.y, r0.x, r0.x, c23.x

	; r0.z = distance
	m4x4 r1, r8, c17
	mov r0.z, r1.z

	; r1 = how much light gets through: exp(-distance * beta), approximated
	mul r1, c24, r0.z
	mul r1, r1, c23.y
	mul r3, r1, r1
	mad r1.xyz, r3.xyz, c36.y, r1
	add r1.xyz, r1.xyz, c36.x
	rcp r1.x, r1.x
	rcp r1.y, r1.y
	rcp r1.z, r1.z
	mul r3, r1, c25

	; r0.w = the phase function of Henyey and Greenstein
	mad r4.x, c26.z, r0.x, c26.y
	rsq r4.x, r4.x
	mul r4.y, r4.x, r4.x
	mul r4.x, r4.y, r4.x
	mul r0.w, r4.x, c26.x

	; r4 = the light scattered towards the camera
	mul r4, c27, r0.y
	mul r5, c28, r0.w
	add r6, c23.x, -r1
	add r4, r4, r5
	mul r4, r4, r6
	mul r4, r4, c29
	mul r4, r4, c30.y
	mul r4, r4, c31
	mul r4, r4, c31.w

	; r3 = the light of the ground, which isn't used
	mul r3, r3, c30.x
	mul r3, r3, c31
	mul r3, r3, c31.w
	mov r3.w, c23.x
	mul r3, v1, r3

	mul oD0, c4, v1
	add r5.z, r0.z, -c35.x
	mul r5.z, r5.z, c35.y
	mov oD1.xyz, r4
	mov oD1.w, r5.z
)";

constexpr const char* SCATTERING_PIXEL_SHADER = R"(
	ps.1.1
	tex t0
	mul r0, v0, t0
	lrp r0.xyz, v1.w, v1, r0
)";

// The engine's headers have the abstract classes, but each shader DLL registers its own.
TObject* TSTDCALL CreateNothing()
{
	return nullptr;
}

TObject* TSTDCALL CreateNothingInPlace(void*)
{
	return nullptr;
}

void TSTDCALL DoNothing()
{
}

struct ShaderBase
{
	static inline TClass m_sClass{"TSysShader", &TShader::m_sClass, CreateNothing, CreateNothingInPlace,
	                              DoNothing,    DoNothing,          0x10000};
};
struct MaterialBase
{
	static inline TClass m_sClass{
	    "TSysMaterial", &TMaterial::m_sClass, CreateNothing, CreateNothingInPlace, DoNothing, DoNothing, 0x10000};
};
struct MeshBase
{
	static inline TClass m_sClass{"TSysMesh", &TMesh::m_sClass, CreateNothing, CreateNothingInPlace,
	                              DoNothing,  DoNothing,        0x10000};
};

unsigned int GetShaderVersion(TRenderD3DInterface& renderer, DWORD D3DCAPS8::* version)
{
	D3DCAPS8 caps = {};
	if (IDirect3DDevice8* device = renderer.GetD3DDevice())
		device->GetDeviceCaps(&caps);
	else if (IDirect3D8* d3d = renderer.GetD3DInterface())
		d3d->GetDeviceCaps(0, D3DDEVTYPE_HAL, &caps);
	return caps.*version & 0xFFFF;
}

const DWORD* GetTokens(const std::vector<std::uint32_t>& shader)
{
	static_assert(sizeof(DWORD) == sizeof(std::uint32_t));
	return reinterpret_cast<const DWORD*>(shader.data());
}

const D3DMATRIX* ToD3D(const TMatrix44& matrix)
{
	return reinterpret_cast<const D3DMATRIX*>(&matrix);
}

DWORD GetBits(float value)
{
	return std::bit_cast<DWORD>(value);
}

DWORD GetFogColour(const TRenderContext& context)
{
	const auto channel = [](float value) { return static_cast<DWORD>(static_cast<std::int64_t>(value * 255.0f)); };
	const TVector4& colour = context.GetFogColour();
	return 0xFF000000 | channel(colour.x) << 16 | channel(colour.y) << 8 | channel(colour.z);
}

// `a` first, then `b`. D3DX adds in another order than TMatrix44, which changes the last bit.
TMatrix44 MultiplyLikeD3DX(const TMatrix44& a, const TMatrix44& b)
{
	TMatrix44 result;
	for (int row = 0; row < 4; ++row)
	{
		for (int column = 0; column < 4; ++column)
		{
			const float sum02 = a(row, 0) * b(0, column) + a(row, 2) * b(2, column);
			const float sum13 = a(row, 1) * b(1, column) + a(row, 3) * b(3, column);
			result(row, column) = sum02 + sum13;
		}
	}
	return result;
}

// Shaders want the columns of a matrix.
void SetMatrix(IDirect3DDevice8* device, DWORD firstRegister, const TMatrix44& matrix)
{
	TMatrix44 transposed;
	transposed.Transpose(matrix);
	device->SetVertexShaderConstant(firstRegister, &transposed, 4);
}

void SetConstant(IDirect3DDevice8* device, DWORD index, const TVector4& value)
{
	device->SetVertexShaderConstant(index, &value, 1);
}

// The texture times the vertex colour.
void SetTextureStages(IDirect3DDevice8* device)
{
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
	device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

} // namespace

JPOG_DEFINE_CLASS(TSysMaterialHAL, MaterialBase)
JPOG_DEFINE_CLASS(TSysMeshHAL, MeshBase)
JPOG_DEFINE_CLASS(TSysShaderHAL, ShaderBase)

// ---------------------------------------------------------------------------------------------
// TSysMaterialHAL
// ---------------------------------------------------------------------------------------------

TSysMaterialHAL::TSysMaterialHAL() = default;
TSysMaterialHAL::TSysMaterialHAL(const TSysMaterialHAL& other) = default;

TSysMaterialHAL::~TSysMaterialHAL()
{
	if (TRegMaterial* material = GetRegMaterial())
		material->GetOrderTable()->DeregisterMaterial(material);
}

void TSysMaterialHAL::PreRender()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (auto* texture = static_cast<TTextureResourceHAL*>(m_apTextures[0]))
	{
		texture->Validate();
		if (IDirect3DTexture8* d3dTexture = texture->GetD3DTexture())
		{
			device->SetTexture(0, d3dTexture);
			GetRenderer()->SetTextureAddressMode(0, texture->GetAddressMode());
		}
	}
	if ((GetFlags() & FLAG_TWO_SIDED) != 0)
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	const auto setBlending = [device](D3DBLEND source, D3DBLEND destination, bool writeDepth)
	{
		device->SetRenderState(D3DRS_SRCBLEND, source);
		device->SetRenderState(D3DRS_DESTBLEND, destination);
		device->SetRenderState(D3DRS_ZWRITEENABLE, writeDepth);
	};
	switch (m_iBlendMode)
	{
	case BLENDMODE_NONE:
		setBlending(D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, true);
		break;
	case BLENDMODE_ALPHA:
		setBlending(D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, false);
		break;
	case BLENDMODE_SUBTRACT:
		setBlending(D3DBLEND_ZERO, D3DBLEND_SRCCOLOR, false);
		break;
	case BLENDMODE_ADD:
		setBlending(D3DBLEND_SRCALPHA, D3DBLEND_ONE, false);
		break;
	default:
		break;
	}
}

void TSysMaterialHAL::PostRender()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->SetTexture(0, nullptr);
	if ((GetFlags() & FLAG_TWO_SIDED) != 0)
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	GetRenderer()->SetTextureAddressMode(0, 0);
	device->SetTexture(0, nullptr);
	device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

TSysShaderHAL* TSysMaterialHAL::GetShader()
{
	return static_cast<TSysShaderHAL*>(TMaterial::GetShader());
}

TRenderD3DInterface* TSysMaterialHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TMaterial::GetRenderer());
}

// ---------------------------------------------------------------------------------------------
// TSysMesh
// ---------------------------------------------------------------------------------------------

bool TSysMesh::Validate()
{
	if (IsValid())
		return true;
	// The original crashes if the mesh has a name but no vertices.
	if (m_pVertexPool == nullptr || m_pIndexPool == nullptr)
		return false;
	m_pVertexPool->Validate();
	m_pIndexPool->Validate();
	return TMesh::Validate();
}

void TSysMesh::Invalidate()
{
	if (m_pVertexPool != nullptr && m_pIndexPool != nullptr)
	{
		GetRenderer()->DestroyResource(m_pVertexPool);
		GetRenderer()->DestroyResource(m_pIndexPool);
		m_pVertexPool = nullptr;
		m_pIndexPool = nullptr;
		m_uiFlags = 0;
		m_uiMaxVertices = 0;
		m_uiMaxIndices = 0;
	}
	if (IsValid())
		TMesh::Invalidate();
}

bool TSysMesh::Create(unsigned int, const char* name)
{
	m_oName = name;
	return TMesh::Create();
}

bool TSysMesh::Create(unsigned int flags, unsigned short maxVertices, unsigned short maxIndices)
{
	m_uiFlags = flags;
	m_uiMaxVertices = maxVertices;
	m_uiMaxIndices = maxIndices;

	// The first of the three bits that is set.
	const auto getUsage = [flags](unsigned int first)
	{
		for (unsigned int usage = 1; usage <= 4; usage *= 2)
		{
			if ((flags & first * usage) != 0)
				return usage;
		}
		return 0u;
	};
	TRenderInterface* renderer = GetRenderer();
	auto* vertices = static_cast<TVertexFactoryResourceInterface*>(
	    renderer->GetSystemResource(TRenderInterface::SYSRESOURCE_VFSYSVNDUV1));
	m_pVertexPool = vertices->CreatePool(maxVertices, getUsage(FLAG_VERTICES_1));
	auto* indices =
	    static_cast<TIndexFactoryResourceInterface*>(renderer->GetSystemResource(TRenderInterface::SYSRESOURCE_IFSYS));
	m_pIndexPool =
	    indices->CreatePool(maxIndices, getUsage(FLAG_INDICES_1) | ((flags & FLAG_STRIP) != 0 ? 0x8u : 0x10u));
	return TMesh::Create();
}

bool TSysMesh::Lock(LockBuffer* buffer)
{
	if (!m_pVertexPool->Lock(&buffer->oVertices) || !m_pIndexPool->Lock(&buffer->oIndices))
		return false;
	m_uiFlags |= FLAG_LOCKED;
	return true;
}

void TSysMesh::Unlock(unsigned short numVertices, unsigned short numIndices)
{
	if (numVertices == ALL)
		numVertices = static_cast<unsigned short>(m_pVertexPool->GetNumVertices());
	if (numIndices == ALL)
		numIndices = static_cast<unsigned short>(m_pIndexPool->GetNumIndices());
	m_pVertexPool->Unlock(numVertices);
	m_pIndexPool->Unlock(numIndices);
	m_uiFlags &= ~static_cast<unsigned int>(FLAG_LOCKED);
}

TVertexPoolResourceInterface* TSysMesh::GetVertexPool()
{
	return m_pVertexPool;
}

TIndexPoolResourceInterface* TSysMesh::GetIndexPool()
{
	return m_pIndexPool;
}

// ---------------------------------------------------------------------------------------------
// TSysMeshHAL
// ---------------------------------------------------------------------------------------------

TSysMeshHAL::TSysMeshHAL() : m_uiZBias(0)
{
}

TSysMeshHAL::TSysMeshHAL(const TSysMeshHAL& other) = default;
TSysMeshHAL::~TSysMeshHAL() = default;

bool TSysMeshHAL::Render()
{
	if (!TMesh::Render())
		return false;
	TRenderContext* context = TMesh::GetRenderer()->GetCurrentRenderContext();
	// The original crashes if the order table is full.
	if (TRenderPacket* packet = GetMaterial()->GetRegMaterial()->AddRenderPacket(this))
		packet->SetModelViewMatrix(context->GetModelViewMatrix());
	return true;
}

void TSysMeshHAL::SetZBias(int bias)
{
	m_uiZBias = static_cast<unsigned long>(bias);
}

unsigned long TSysMeshHAL::GetZBias()
{
	return m_uiZBias;
}

TSysMaterialHAL* TSysMeshHAL::GetMaterial()
{
	return static_cast<TSysMaterialHAL*>(TMesh::GetMaterial());
}

TSysShaderHAL* TSysMeshHAL::GetShader()
{
	return static_cast<TSysShaderHAL*>(TMesh::GetShader());
}

// ---------------------------------------------------------------------------------------------
// TSysShaderHAL
// ---------------------------------------------------------------------------------------------

// Stream 0: three floats for v0, a colour for v1 and two floats for v2.
const unsigned long TSysShaderHAL::SHADERDECL[] = {0x20000000, 0x40020000, 0x40040001, 0x40010002, 0xFFFFFFFF};

TSysShaderHAL::TSysShaderHAL()
    : m_uiVertexShader(NO_SHADER), m_uiScatteringPixelShader(NO_SHADER), m_uiScatteringVertexShader(NO_SHADER),
      m_bHighEnd(true), m_bLightScattering(true), m_oOrderTable(this, 1000, 5000), m_pTerrainShader(nullptr)
{
}

TSysShaderHAL::~TSysShaderHAL() = default;

bool TSysShaderHAL::Create()
{
	const bool created = TSysShader::Create();
	Validate();
	return created;
}

bool TSysShaderHAL::Validate()
{
	if (IsValid())
		return true;
	EnableHighEnd(true);
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (device == nullptr)
		return false;

	if (m_bHighEnd)
	{
		const HRESULT result = device->CreateVertexShader(SHADERDECL, GetTokens(jpog::AssembleShader(VERTEX_SHADER)),
		                                                  &m_uiVertexShader, 0);
		TRenderD3DInterface::TD3DAssert(result, "Failure to create the vertex shader!");
	}
	else
		m_uiVertexShader = VERTEX_FORMAT;

	if (m_bLightScattering)
	{
		HRESULT result = device->CreateVertexShader(
		    SHADERDECL, GetTokens(jpog::AssembleShader(SCATTERING_VERTEX_SHADER)), &m_uiScatteringVertexShader, 0);
		TRenderD3DInterface::TD3DAssert(result, "Failure to create the light scattering vertex shader!");
		if (FAILED(result))
		{
			m_uiScatteringVertexShader = NO_SHADER;
			m_bLightScattering = false;
		}
		result = device->CreatePixelShader(GetTokens(jpog::AssembleShader(SCATTERING_PIXEL_SHADER)),
		                                   &m_uiScatteringPixelShader);
		TRenderD3DInterface::TD3DAssert(result, "Failure to create the light scattering pixel shader!");
		if (FAILED(result))
		{
			m_uiScatteringPixelShader = NO_SHADER;
			m_bLightScattering = false;
		}
	}
	return TSysShader::Validate();
}

void TSysShaderHAL::Invalidate()
{
	if (!IsValid())
		return;
	if (m_bHighEnd)
	{
		IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
		device->DeleteVertexShader(m_uiVertexShader);
		m_uiVertexShader = NO_SHADER;
		if (m_uiScatteringVertexShader != NO_SHADER)
		{
			device->DeleteVertexShader(m_uiScatteringVertexShader);
			m_uiScatteringVertexShader = NO_SHADER;
		}
		if (m_uiScatteringPixelShader != NO_SHADER)
		{
			device->DeletePixelShader(m_uiScatteringPixelShader);
			m_uiScatteringPixelShader = NO_SHADER;
		}
	}
	TSysShader::Invalidate();
}

bool TSysShaderHAL::OnLostDevice()
{
	Invalidate();
	return true;
}

bool TSysShaderHAL::OnResetDevice()
{
	Validate();
	return true;
}

void TSysShaderHAL::OnDestroy()
{
	TSysShader::OnDestroy();
}

void TSysShaderHAL::Flush()
{
	Validate();
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->SetTextureStageState(0, D3D8TSS_MINFILTER, D3DTEXF_LINEAR);
	device->SetTextureStageState(0, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR);
	device->SetTextureStageState(0, D3D8TSS_MIPFILTER, D3DTEXF_POINT);
	auto& context = static_cast<TRenderContextD3D&>(*GetRenderer()->GetCurrentRenderContext());
	float fogStart;
	float fogEnd;
	context.GetFogDistance(fogStart, fogEnd);

	if (!m_bHighEnd)
	{
		device->SetVertexShader(VERTEX_FORMAT);
		// Render() sets the matrices again.
		TMatrix44 modelView = context.GetModelViewMatrix();
		modelView.InvertOrthogonal();
		modelView.InvertOrthogonal();
		device->SetTransform(D3DTS_VIEW, ToD3D(TMatrix44::IDENTITY));
		device->SetTransform(D3DTS_PROJECTION, ToD3D(context.GetViewProjectionMatrix()));
		device->SetTransform(D3D8TS_WORLD, ToD3D(modelView));
	}
	device->SetPixelShader(0);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
	device->SetRenderState(D3DRS_ALPHAREF, 1);
	device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
	SetTextureStages(device);
	device->SetRenderState(D3DRS_SPECULARENABLE, m_bHighEnd && m_bLightScattering);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);

	if (!m_bHighEnd)
	{
		device->SetRenderState(D3DRS_FOGENABLE, TRUE);
		device->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
		device->SetRenderState(D3DRS_FOGCOLOR, GetFogColour(context));
		device->SetRenderState(D3DRS_FOGSTART, GetBits(fogStart));
		device->SetRenderState(D3DRS_FOGEND, GetBits(fogEnd));
	}
	else if (m_bLightScattering)
	{
		device->SetVertexShader(m_uiScatteringVertexShader);
		device->SetPixelShader(m_uiScatteringPixelShader);
		SetVertexShaderScatteringConstants();
	}
	else
	{
		device->SetVertexShader(m_uiVertexShader);
		SetVertexShaderScatteringConstants();
		// The vertex shader computes the fog, from 1 (none) to 0.
		device->SetRenderState(D3DRS_FOGENABLE, TRUE);
		device->SetRenderState(D3DRS_FOGCOLOR, GetFogColour(context));
		device->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
		device->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
		device->SetRenderState(D3DRS_RANGEFOGENABLE, FALSE);
		device->SetRenderState(D3DRS_FOGSTART, GetBits(1.0f));
		device->SetRenderState(D3DRS_FOGEND, GetBits(0.0f));
		SetConstant(device, CONSTANT_FOG, TVector4(fogStart, 1.0f / (fogEnd - fogStart), 1.0f, 0.0f));
	}

	m_oOrderTable.Render();
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	if (m_bLightScattering)
		device->SetPixelShader(0);
	else
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
}

void TSysShaderHAL::Render(TRenderPacket* packet)
{
	auto* mesh = static_cast<TSysMeshHAL*>(packet->GetMesh());
	if (mesh->IsDying())
		return;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	auto& context = static_cast<TRenderContextD3D&>(*GetRenderer()->GetCurrentRenderContext());
	const TMatrix44& modelView = packet->GetModelViewMatrix();
	if (m_bHighEnd)
	{
		device->SetVertexShaderConstant(CONSTANT_COLOUR, mesh->GetMaterial()->m_afColour, 1);
		SetVertexShaderScatteringConstants();
		SetMatrix(device, CONSTANT_PROJECTION, MultiplyLikeD3DX(modelView, context.GetViewProjectionMatrix()));
		SetMatrix(device, CONSTANT_MODEL_VIEW, modelView);
		TMatrix44 viewModel = modelView;
		viewModel.Invert();
		device->SetVertexShaderConstant(CONSTANT_CAMERA, &viewModel(3, 0), 1);
	}
	else
	{
		device->SetTransform(D3DTS_PROJECTION, ToD3D(context.GetViewProjectionMatrix()));
		device->SetTransform(D3D8TS_WORLD, ToD3D(modelView));
		device->SetTransform(D3DTS_VIEW, ToD3D(TMatrix44::IDENTITY));
		SetTextureStages(device);
	}

	device->SetRenderState(D3D8RS_ZBIAS, mesh->GetZBias());
	auto* vertices = static_cast<TVertexPoolResource*>(mesh->GetVertexPool());
	auto* indices = static_cast<TIndexPoolResource*>(mesh->GetIndexPool());
	TVertexBlockResource::HALBuffer vertexBuffer = {};
	TIndexBlockResource::HALBuffer indexBuffer = {};
	vertices->GetHAL(&vertexBuffer);
	indices->GetHAL(&indexBuffer);
	device->SetStreamSource(0, vertexBuffer.apStreams[0], TSysMesh::VERTEX_SIZE);
	device->SetIndices(indexBuffer.pBuffer, vertexBuffer.uiOffset);
	const bool strip = (static_cast<TIndexPoolResourceInterface*>(indices)->GetFlags() & 0x8) != 0;
	const unsigned int numIndices = indices->GetNumIndices();
	device->DrawIndexedPrimitive(strip ? D3DPT_TRIANGLESTRIP : D3DPT_TRIANGLELIST, 0, vertices->GetNumVertices(),
	                             indexBuffer.uiOffset, strip ? numIndices - 2 : numIndices / 3);
	device->SetRenderState(D3D8RS_ZBIAS, 0);
}

bool TSysShaderHAL::IsLightScattering()
{
	return m_bLightScattering;
}

void TSysShaderHAL::SetLightScattering(bool enable)
{
	m_bLightScattering = IsCapableLightScattering() && enable;
}

TSysMaterial* TSysShaderHAL::CreateMaterial(const char* name)
{
	Validate();
	auto* material =
	    static_cast<TSysMaterialHAL*>(GetRenderer()->CreateResource(&TSysMaterialHAL::m_sClass, name, this));
	material->SetShader(this);
	m_oOrderTable.RegisterMaterial(material);
	return material;
}

TSysMesh* TSysShaderHAL::CreateMesh(const char* name)
{
	Validate();
	auto* mesh = static_cast<TSysMeshHAL*>(GetRenderer()->CreateResource(&TSysMeshHAL::m_sClass, name, this));
	mesh->SetShader(this);
	return mesh;
}

void TSysShaderHAL::EnableHighEnd(bool enable)
{
	m_bHighEnd = IsCapableHighEnd() && enable;
	m_bLightScattering = IsCapableLightScattering() && enable;
}

bool TSysShaderHAL::IsCapableHighEnd()
{
	return GetShaderVersion(*GetRenderer(), &D3DCAPS8::VertexShaderVersion) >= 0x101;
}

bool TSysShaderHAL::IsCapableLightScattering()
{
	return GetShaderVersion(*GetRenderer(), &D3DCAPS8::PixelShaderVersion) >= 0x101;
}

void TSysShaderHAL::SetVertexShaderScatteringConstants()
{
	TTerrainShader* terrain = GetTerrainShader();
	if (terrain == nullptr)
		return;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	TRenderContext& context = *GetRenderer()->GetCurrentRenderContext();
	const TVector4& ambient = context.GetAmbientColour();
	const TVector4& terrainSun = terrain->GetSun()->GetColor();
	const TVector4 lights[] = {{ambient.x, ambient.y, ambient.z, 1.0f},
	                           {terrainSun.x, terrainSun.y, terrainSun.z, 1.0f}};
	device->SetVertexShaderConstant(CONSTANT_LIGHTS, lights, 2);
	SetConstant(device, CONSTANT_32, TVector4(1.0f, -0.4f, 1.0f, 0.0f));

	const TSun& sun = context.GetSun();
	const TVector3& direction = sun.GetDirection();
	SetConstant(device, CONSTANT_SUN_DIRECTION, TVector4(direction.x, direction.y, direction.z, 1.0f));
	SetConstant(device, CONSTANT_REFLECTANCE, TVector4(0.138f, 0.113f, 0.08f, 1.0f));
	TVector4 sunColour;
	sun.GetColorAndIntensity(sunColour);
	SetConstant(device, CONSTANT_SUN_COLOUR, sunColour);
	SetConstant(device, CONSTANT_NUMBERS, TVector4(1.0f, 1.0f / TMath::Log(2.0f), 0.0f, 0.08f));

	const TAtmosphere& atmosphere = context.GetAtmosphere();
	SetConstant(device, CONSTANT_BETA_DASH_1, atmosphere.GetVSC_BETA_DASH_1());
	SetConstant(device, CONSTANT_BETA_DASH_2, atmosphere.GetVSC_BETA_DASH_2());
	SetConstant(device, CONSTANT_BETA_1_PLUS_2, atmosphere.GetVSC_BETA_1_PLUS_2());
	SetConstant(device, CONSTANT_ONE_OVER_BETA, atmosphere.GetVSC_ONE_OVER_BETA_1_PLUS_2());
	SetConstant(device, CONSTANT_HG, atmosphere.GetVSC_HG());
	SetConstant(device, CONSTANT_MULTIPLIERS,
	            TVector4(atmosphere.GetAtmExtinctionMult(), atmosphere.GetAtmInscatteringMult(), 0.0f, 0.0f));
	SetConstant(device, CONSTANT_UP, TVector4(0.0f, -1.0f, 0.0f, 1.0f));

	// Near and far are parts of the distance to the far plane.
	const float depth = context.GetViewPlanes()[5].d;
	const float start = atmosphere.GetNear() * depth;
	const float end = atmosphere.GetFar() * depth;
	SetConstant(device, CONSTANT_SCATTERING, TVector4(start, 1.0f / (end - start), 1.0f, 0.0f));
	SetConstant(device, CONSTANT_EXPONENTIAL, TVector4(1.0f, 0.5f, 0.0f, 0.0f));
}

unsigned long TSysShaderHAL::GetVertexShaderHandle()
{
	Validate();
	return m_uiVertexShader;
}

TOrderTable* TSysShaderHAL::GetOrderTable()
{
	return &m_oOrderTable;
}

TRenderD3DInterface* TSysShaderHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TSysShader::GetRenderer());
}

TTerrainShader* TSysShaderHAL::GetTerrainShader()
{
	if (m_pTerrainShader == nullptr)
		m_pTerrainShader = static_cast<TTerrainShader*>(GetRenderer()->FindOrphanedResource("SHTERRAIN", nullptr));
	return m_pTerrainShader;
}

} // namespace Toshi
