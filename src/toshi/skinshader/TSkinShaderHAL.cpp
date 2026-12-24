#include "toshi/skinshader/TSkinShaderHAL.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderAdapter.h"
#include "toshi/render/TSkeletonInstance.h"
#include "toshi/renderd3d/ShaderHelpers.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TRenderContextD3D.h"
#include "toshi/renderd3d/TVertexBlockResource.h"

#include <algorithm>
#include <iterator>
#include <string>

namespace jpog
{

namespace
{

constexpr UINT SKINNED_VERTICES_SIZE = 2400 * Toshi::TSkinMesh::VERTEX_SIZE;

} // namespace

TSkinnedVertices::TSkinnedVertices(IDirect3DDevice8* device)
{
	if (FAILED(device->CreateVertexBuffer(SKINNED_VERTICES_SIZE, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY,
	                                      D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1, D3DPOOL_DEFAULT, &m_pBuffer)))
		m_pBuffer = nullptr;
}

TSkinnedVertices::~TSkinnedVertices()
{
	if (m_pBuffer != nullptr)
		m_pBuffer->Release();
}

} // namespace jpog

namespace Toshi
{

using namespace jpog;

namespace
{

// Position, normal, bone weights, bones and texture coordinates.
constexpr DWORD VERTEX_FORMAT = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1;

// The constants of the vertex shaders.
enum : DWORD
{
	CONSTANT_PROJECTION = 0,    // from model to clip coordinates, 4 registers
	CONSTANT_BONE_SCALE = 4,    // from colours to numbers of registers
	CONSTANT_BONES = 5,         // 3 registers each
	CONSTANT_COLOUR = 88,       // of the whole model
	CONSTANT_LIGHT = 89,        // its direction in model coordinates
	CONSTANT_AMBIENT = 90,      //
	CONSTANT_DIFFUSE = 91,      //
	CONSTANT_FOG = 92,          // start, 1 / length, 1 and 0
	CONSTANT_INSCATTERING = 93, // the light that the air adds
	CONSTANT_EXTINCTION = 94,   // how much light the air lets through
	CONSTANT_WATER = 95,        // the plane above which the reflection is drawn
};

// Four bones move the position (r2) and the normal (r6). oT2 is negative under the water.
#define JPOG_SKINNING \
	R"(
	vs.1.1
	mul r0, c4, v3
	mov a0.x, r0.x
	mul r3, c[a0.x + 5], v2.x
	mul r4, c[a0.x + 6], v2.x
	mul r5, c[a0.x + 7], v2.x
	mov a0.x, r0.y
	mad r3, c[a0.x + 5], v2.y, r3
	mad r4, c[a0.x + 6], v2.y, r4
	mad r5, c[a0.x + 7], v2.y, r5
	mov a0.x, r0.z
	mad r3, c[a0.x + 5], v2.z, r3
	mad r4, c[a0.x + 6], v2.z, r4
	mad r5, c[a0.x + 7], v2.z, r5
	mov a0.x, r0.w
	mad r3, c[a0.x + 5], v2.w, r3
	mad r4, c[a0.x + 6], v2.w, r4
	mad r5, c[a0.x + 7], v2.w, r5
	dp4 r2.x, r3, v0
	dp3 r6.x, r3, v1
	dp4 r2.y, r4, v0
	dp3 r6.y, r4, v1
	dp4 r2.z, r5, v0
	dp3 r6.z, r5, v1
	sge r2.w, r2.x, r2.x
	dp4 oT2, r2, c95
	m4x4 r7, r2, c0
	mov oPos, r7

	; r0 = the light
	dp3 r0.x, r6, -c89
	slt r2.x, r2.x, r2.x
	max r2.x, r0.x, r2.x
	mul r0, r2.x, c91.xyzz
	add r0, r0, c90
)"

constexpr const char* VERTEX_SHADER = JPOG_SKINNING R"(
	; the light with fog, which isn't used
	add r3.z, r7.z, -c92.x
	mul r1.w, r3.z, c92.y
	mul r0, r0, r1.w
	add r1.w, c92.z, -r1.w
	mad r0, c94, r1.w, r0
	sge r0.w, r0.w, r0.w

	mov r0, c94
	sge r0.w, r0.w, r0.w
	mul oD0, r0, c88
	mov oD1, c93
	mov oT0.xy, v4
	mov oT1.xy, v4

	sge r7.y, r7.z, c92.x
	add r7.z, r7.z, -c92.x
	mul r7.z, r7.z, r7.y
	mul r7.z, r7.z, c92.y
	add oFog.x, c92.z, -r7.z
)";

constexpr const char* SCATTERING_VERTEX_SHADER = JPOG_SKINNING R"(
	sge r0.w, r0.w, r0.w
	mul oD0, r0, c88
	mov oD1.xyz, c93
	add r3.z, r7.z, -c92.x
	mul oD1.w, r3.z, c92.y
	mov oT0.xy, v4
	mov oT1.xy, v4
)";
#undef JPOG_SKINNING

constexpr const char* ENV_MAP_PIXEL_SHADER = R"(
	ps.1.1
	tex t0
	texkill t2
	mad r0, v0, t0, v1
)";

// c1.w mixes the two textures.
constexpr const char* SCATTERING_PIXEL_SHADER = R"(
	ps.1.1
	tex t0
	tex t1
	lrp r1, c1.w, t0, t1
	mul r0, r1, v0
	lrp r0.xyz, v1.w, v1, r0
)";

constexpr const char* SCATTERING_ENV_MAP_PIXEL_SHADER = R"(
	ps.1.1
	tex t0
	tex t1
	texkill t2
	lrp r1, c1.w, t0, t1
	lrp r0.xyz, v1.w, v1, r1
	mul r0.w, t0.w, v0.w
)";

struct ShaderBase
{
	static inline AbstractClass m_sClass{"TSkinShader", TShader::m_sClass};
};
struct MaterialBase
{
	static inline AbstractClass m_sClass{"TSkinMaterial", TMaterial::m_sClass};
};
struct MeshBase
{
	static inline AbstractClass m_sClass{"TSkinMesh", TMesh::m_sClass};
};

struct SkinVertex
{
	TVector3 oPosition;
	TVector3 oNormal;
	unsigned char aWeights[4]; // 255 is all of it
	unsigned char aBones[4];   // of the sub-mesh, times 3
	float u, v;
};
static_assert(sizeof(SkinVertex) == TSkinMesh::VERTEX_SIZE);

// See SetSunTheta. Made when they are first used, because they need the renderer's constants.
TSun& GetUnusedSun()
{
	static TSun s_oSun(1.45f, TMath::PI * 0.25f);
	return s_oSun;
}

TAtmosphere& GetUnusedAtmosphere()
{
	static TAtmosphere s_oAtmosphere(0.5f, 0.5f, 7.5f, 0.5f, -0.25f);
	return s_oAtmosphere;
}

float s_fReflectance = 8.1f;
TMatrix44 s_oWorldView; // of the mesh that was added last

TVector4 ToVector4(const TVector3& vec, float w)
{
	return TVector4(vec.x, vec.y, vec.z, w);
}

TVector3 GetRow(const TMatrix44& matrix, unsigned int row)
{
	return TVector3(matrix(row, 0), matrix(row, 1), matrix(row, 2));
}

unsigned int GetVertexShaderUsage(TRenderInterface* renderer)
{
	return renderer->GetCurrentDevice()->SupportsHardwareTransfomations() ? 0 : D3DUSAGE_SOFTWAREPROCESSING;
}

unsigned long CreatePixelShader(IDirect3DDevice8* device, const char* source)
{
	DWORD shader;
	return SUCCEEDED(device->CreatePixelShader(GetTokens(AssembleShader(source)), &shader)) ? shader : NO_SHADER;
}

void DeletePixelShader(IDirect3DDevice8* device, unsigned long& shader)
{
	if (shader != NO_SHADER)
		device->DeletePixelShader(shader);
	shader = NO_SHADER;
}

// With `skinned` from there instead of the current stream.
void DrawSubMesh(IDirect3DDevice8* device, const TSkinMesh::SubMesh& subMesh, UINT firstVertex, UINT numVertices,
                 const TSkinnedVertices* skinned = nullptr)
{
	auto* indices = static_cast<TIndexPoolResource*>(subMesh.pIndexPool);
	TIndexBlockResource::HALBuffer buffer = {};
	indices->GetHAL(&buffer);
	if (skinned != nullptr)
		device->SetStreamSource(0, skinned->m_pBuffer, TSkinMesh::VERTEX_SIZE);
	device->SetIndices(buffer.pBuffer, firstVertex);
	TRenderD3DInterface::TD3DAssert(device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, numVertices, buffer.uiOffset,
	                                                             indices->GetNumIndices() - 2),
	                                nullptr);
}

// From the base pose to where the vertex is now.
TMatrix44 GetVertexTransform(const SkinVertex& vertex, const TSkinMesh::SubMesh& subMesh,
                             const TSkeletonInstanceBone* bones)
{
	const auto getWeight = [&](int i) { return static_cast<float>(vertex.aWeights[i]) * (1.0f / 255.0f); };
	const auto getBone = [&](int i) -> const TMatrix44&
	{ return bones[subMesh.aBones[vertex.aBones[i] / 3]].m_oTransform; };
	if (getWeight(0) == 1.0f)
		return getBone(0);

	int numBones = 2;
	if (vertex.aWeights[2] != 0)
		numBones = vertex.aWeights[3] != 0 ? 4 : 3;
	TMatrix44 transform;
	transform.Multiply(getBone(0), getWeight(0));
	for (int i = 1; i < numBones; ++i)
	{
		const TMatrix44& bone = getBone(i);
		const float weight = getWeight(i);
		for (unsigned int row = 0; row < 4; ++row)
			for (unsigned int column = 0; column < 4; ++column)
				transform(row, column) += bone(row, column) * weight;
	}
	return transform;
}

TVector3 Transform(const TVector3& vec, const TMatrix44& matrix, const TVector3& translation)
{
	const auto component = [&](unsigned int column, float offset)
	{ return vec.x * matrix(0, column) + vec.y * matrix(1, column) + vec.z * matrix(2, column) + offset; };
	return TVector3(component(0, translation.x), component(1, translation.y), component(2, translation.z));
}

// The bone weights and the bones stay as they are in the buffer: nothing reads them.
void SkinVertices(const TSkinMesh& mesh, const TSkeletonInstanceBone* bones, const SkinVertex* source,
                  unsigned int numVertices, SkinVertex* target)
{
	const TSkinMesh::SubMesh* subMesh = mesh.m_aSubMeshes;
	const TSkinMesh::SubMesh* last = subMesh + mesh.m_uiNumSubMeshes - 1;
	unsigned int end = subMesh->uiNumVertices;
	for (unsigned int i = 0; i < numVertices; ++i)
	{
		while (i == end && subMesh != last)
			end += (++subMesh)->uiNumVertices;
		const TMatrix44 transform = GetVertexTransform(source[i], *subMesh, bones);
		target[i].oPosition = Transform(source[i].oPosition, transform, GetRow(transform, 3));
		target[i].oNormal = Transform(source[i].oNormal, transform, TVector3(0.0f, 0.0f, 0.0f));
		target[i].u = source[i].u;
		target[i].v = source[i].v;
	}
}

SkinVertex* LockSkinnedVertices(const TSkinnedVertices& vertices, unsigned int numVertices)
{
	BYTE* data;
	if (vertices.m_pBuffer == nullptr || FAILED(vertices.m_pBuffer->Lock(0, numVertices * sizeof(SkinVertex), &data,
	                                                                     D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK)))
		return nullptr;
	return reinterpret_cast<SkinVertex*>(data);
}

} // namespace

JPOG_DEFINE_CLASS(TSkinMaterialHAL, MaterialBase)
JPOG_DEFINE_CLASS(TSkinMeshHAL, MeshBase)
JPOG_DEFINE_CLASS(TSkinShaderHAL, ShaderBase)

// ---------------------------------------------------------------------------------------------
// TSkinMaterialHAL
// ---------------------------------------------------------------------------------------------

TSkinMaterialHAL::TSkinMaterialHAL() = default;
TSkinMaterialHAL::TSkinMaterialHAL(const TSkinMaterialHAL& other) = default;

TSkinMaterialHAL::~TSkinMaterialHAL()
{
	if (TRegMaterial* regMaterial = GetRegMaterial())
		regMaterial->GetOrderTable()->DeregisterMaterial(regMaterial);
	if (m_pAlphaMaterial != nullptr)
		m_pAlphaMaterial->DestroyResource();
}

void TSkinMaterialHAL::PreRender()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (auto* texture = static_cast<TTextureResourceHAL*>(m_apTextures[0]))
	{
		texture->Validate();
		if (texture->GetD3DTexture() != nullptr)
		{
			device->SetTexture(0, texture->GetD3DTexture());
			if (auto* second = static_cast<TTextureResourceHAL*>(m_apTextures[1]))
			{
				second->Validate();
				device->SetTexture(1, second->GetD3DTexture());
				device->SetTextureStageState(1, D3D8TSS_MIPFILTER, D3DTEXF_LINEAR);
			}
			device->SetTextureStageState(0, D3D8TSS_MIPFILTER, D3DTEXF_LINEAR);
		}
	}
	else
		device->SetTexture(0, nullptr);

	if ((GetFlags() & FLAG_TWO_SIDED) != 0)
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	const DWORD alphaRef = (GetFlags() & FLAG_BLENDED) != 0 ? 1 : 0x80;
	device->SetRenderState(D3DRS_ALPHAREF, alphaRef);
	GetShader()->SetCurAlphaRef(alphaRef);
	device->SetRenderState(D3DRS_COLORVERTEX, FALSE);
}

void TSkinMaterialHAL::PostRender()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	device->SetRenderState(D3DRS_COLORVERTEX, TRUE);
	device->SetTexture(0, nullptr);
	device->SetRenderState(D3DRS_ALPHAREF, 0x80);
	GetShader()->SetCurAlphaRef(0x80);
	if ((GetFlags() & FLAG_TWO_SIDED) != 0)
		device->SetRenderState(D3DRS_CULLMODE, GetShader()->IsEnableRenderEnvMap() ? D3DCULL_CCW : D3DCULL_CW);
}

void TSkinMaterialHAL::InitAlphaMaterial()
{
	if (m_pAlphaMaterial == nullptr)
		return;
	m_pAlphaMaterial->SetNumTextures(GetNumTextures());
	std::copy(std::begin(m_apTextures), std::end(m_apTextures), m_pAlphaMaterial->m_apTextures);
	m_pAlphaMaterial->SetFlags(GetFlags() | FLAG_BLENDED);
}

TSkinShaderHAL* TSkinMaterialHAL::GetShader()
{
	return static_cast<TSkinShaderHAL*>(TMaterial::GetShader());
}

TRenderD3DInterface* TSkinMaterialHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TMaterial::GetRenderer());
}

// ---------------------------------------------------------------------------------------------
// TSkinMeshHAL
// ---------------------------------------------------------------------------------------------

TSkinMeshHAL::TSkinMeshHAL() = default;
TSkinMeshHAL::TSkinMeshHAL(const TSkinMeshHAL& other) = default;
TSkinMeshHAL::~TSkinMeshHAL() = default;

bool TSkinMeshHAL::Render()
{
	if (!TMesh::Render())
		return false;
	TRenderInterface* renderer = TMesh::GetRenderer();
	TRenderContext* context = renderer->GetCurrentRenderContext();
	if (context->GetSkeletonInstance() == nullptr)
		return true;

	const TSkinShaderHAL* shader = GetShader();
	TSkinMaterialHAL* material = GetMaterial();
	// The original crashes if the material was created before the alpha materials were enabled.
	if (GetShader()->IsAlphaBlendMaterial() && shader->GetAlpha() < 1.0f && material->m_pAlphaMaterial != nullptr)
		material = material->m_pAlphaMaterial;
	// The original crashes if the order table is full.
	TRenderPacket* packet = material->GetRegMaterial()->AddRenderPacket(this);
	if (packet == nullptr)
		return true;
	packet->SetModelViewMatrix(context->GetModelViewMatrix());
	packet->SetSkeletonInstance(context->GetSkeletonInstance());
	const TVector4& ambient = context->GetAmbientColour();
	packet->SetAmbient(TVector3(ambient.x, ambient.y, ambient.z));
	packet->SetDiffuse(GetRow(renderer->GetLightColourMatrix(), 0));
	packet->SetLightDir(GetRow(renderer->GetLightDirectionMatrix(), 0));
	packet->SetAlphaFade(shader->GetAlpha());
	packet->SetTextureFade(shader->GetSecondAlpha());
	s_oWorldView = context->GetWorldViewMatrix();
	return true;
}

TSkinMaterialHAL* TSkinMeshHAL::GetMaterial()
{
	return static_cast<TSkinMaterialHAL*>(TMesh::GetMaterial());
}

TSkinShaderHAL* TSkinMeshHAL::GetShader()
{
	return static_cast<TSkinShaderHAL*>(TMesh::GetShader());
}

// ---------------------------------------------------------------------------------------------
// TSkinShaderHAL
// ---------------------------------------------------------------------------------------------

// Stream 0: three floats for v0 and v1, colours for v2 and v3, and two floats for v4.
const unsigned long TSkinShaderHAL::SHADERDECL[] = {0x20000000, 0x40020000, 0x40020001, 0x40040002,
                                                    0x40040003, 0x40010004, 0xFFFFFFFF};

TSkinShaderHAL::TSkinShaderHAL()
    : m_uiEnvMapPixelShader(NO_SHADER), m_uiVertexShader(NO_SHADER), m_uiScatteringPixelShader(NO_SHADER),
      m_uiScatteringEnvMapPixelShader(NO_SHADER), m_uiScatteringVertexShader(NO_SHADER), m_oOrderTable(this, 1000, 5000)
{
}

TSkinShaderHAL::~TSkinShaderHAL() = default;

bool TSkinShaderHAL::Create()
{
	return TSkinShader::Create();
}

bool TSkinShaderHAL::Validate()
{
	if (IsValid())
		return true;
	EnableHighEndSkinning(true);
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	const auto createVertexShader = [&](const char* source, unsigned long& shader)
	{
		const HRESULT result = device->CreateVertexShader(SHADERDECL, GetTokens(AssembleShader(source)), &shader,
		                                                  GetVertexShaderUsage(GetRenderer()));
		TRenderD3DInterface::TD3DAssert(result, "Failure to create the vertex shader");
		return SUCCEEDED(result);
	};
	if (IsHighEndSkinning() && !createVertexShader(VERTEX_SHADER, m_uiVertexShader))
		return false;
	if (IsLightScattering())
	{
		m_uiEnvMapPixelShader = CreatePixelShader(device, ENV_MAP_PIXEL_SHADER);
		if (!createVertexShader(SCATTERING_VERTEX_SHADER, m_uiScatteringVertexShader))
			return false;
		m_uiScatteringPixelShader = CreatePixelShader(device, SCATTERING_PIXEL_SHADER);
		m_uiScatteringEnvMapPixelShader = CreatePixelShader(device, SCATTERING_ENV_MAP_PIXEL_SHADER);
	}
	GetBlendMinMax();
	CheckForSSE();
	CheckForSSE2();
	return TSkinShader::Validate();
}

// The original forgets the vertex shader for light scattering. It also looks at whether the graphics card moves the
// vertices now, not whether it did, and then a lost device doesn't come back.
void TSkinShaderHAL::Invalidate()
{
	if (!IsValid())
		return;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	m_oSkinnedVertices.DeleteAll();
	for (unsigned long* shader : {&m_uiVertexShader, &m_uiScatteringVertexShader})
	{
		if (*shader != NO_SHADER)
			device->DeleteVertexShader(*shader);
		*shader = NO_SHADER;
	}
	DeletePixelShader(device, m_uiEnvMapPixelShader);
	DeletePixelShader(device, m_uiScatteringPixelShader);
	DeletePixelShader(device, m_uiScatteringEnvMapPixelShader);
	TSkinShader::Invalidate();
}

bool TSkinShaderHAL::OnLostDevice()
{
	Invalidate();
	return true;
}

bool TSkinShaderHAL::OnResetDevice()
{
	Validate();
	return true;
}

void TSkinShaderHAL::OnDestroy()
{
	TSkinShader::OnDestroy();
}

void TSkinShaderHAL::Flush()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	const TRenderContext& context = *GetRenderer()->GetCurrentRenderContext();
	float fogStart;
	float fogEnd;
	context.GetFogDistance(fogStart, fogEnd);

	HRESULT result;
	if (!IsHighEndSkinning())
	{
		result = device->SetVertexShader(VERTEX_FORMAT);
		device->SetRenderState(D3DRS_LIGHTING, TRUE);
		device->SetRenderState(D3DRS_FOGENABLE, TRUE);
		device->SetRenderState(D3DRS_FOGCOLOR, GetFogColour(context));
		device->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
		device->SetRenderState(D3DRS_FOGSTART, GetBits(fogStart));
		device->SetRenderState(D3DRS_FOGEND, GetBits(fogEnd));
	}
	else if (!m_bLightScattering)
	{
		result = device->SetVertexShader(GetVertexShaderHandle());
		SetVertexShaderFog(device, context);
		SetConstant(device, CONSTANT_INSCATTERING, TVector4(0.0f, 0.0f, 0.0f, 0.0f));
		SetConstant(device, CONSTANT_EXTINCTION, TVector4(1.0f, 1.0f, 1.0f, 0.0f));
		SetConstant(device, CONSTANT_FOG, TVector4(fogStart, 1.0f / (fogEnd - fogStart), 1.0f, 0.0f));
	}
	else
		result = device->SetVertexShader(m_uiScatteringVertexShader);
	TRenderD3DInterface::TD3DAssert(result, nullptr);

	unsigned long pixelShader = m_bLightScattering ? m_uiScatteringPixelShader : 0;
	if (m_bRenderEnvMap)
	{
		pixelShader = m_bLightScattering ? m_uiScatteringEnvMapPixelShader : m_uiEnvMapPixelShader;
		if (pixelShader == NO_SHADER)
			return;
	}
	device->SetPixelShader(pixelShader);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
	DWORD specular = FALSE;
	device->GetRenderState(D3DRS_SPECULARENABLE, &specular);
	device->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
	jpog::SetTextureStages(device);
	device->SetRenderState(D3DRS_CULLMODE, m_bRenderEnvMap ? D3DCULL_CCW : D3DCULL_CW);
	m_oOrderTable.Render();
	device->SetRenderState(D3DRS_SPECULARENABLE, specular);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	TRenderD3DInterface::TD3DAssert(device->SetPixelShader(0), nullptr);
}

void TSkinShaderHAL::Render(TRenderPacket* packet)
{
	if (packet == nullptr || packet->GetMesh() == nullptr)
		return;
	auto* mesh = static_cast<TSkinMeshHAL*>(packet->GetMesh());
	if (mesh->IsDying() || mesh->m_uiNumSubMeshes == 0)
		return;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	auto& context = static_cast<TRenderContextD3D&>(*GetRenderer()->GetCurrentRenderContext());
	const TMatrix44& modelView = packet->GetModelViewMatrix();
	const TSkeletonInstanceBone* bones = packet->GetSkeletonInstance()->GetBones();
	TSkinMesh::SubMesh* const subMeshes = mesh->m_aSubMeshes;
	TSkinMesh::SubMesh* const subMeshesEnd = subMeshes + mesh->m_uiNumSubMeshes;

	TVector4 textureFade(1.0f, 1.0f, 1.0f, packet->GetTextureFade());
	TMath::Clip(textureFade.w, m_fBlendMin, m_fBlendMax);
	device->SetPixelShaderConstant(1, &textureFade, 1);

	const bool rigid =
	    std::none_of(subMeshes, subMeshesEnd, [](const auto& subMesh) { return subMesh.uiNumBones > 1; });
	const bool highEnd = IsHighEndSkinning();
	if (highEnd)
	{
		SetMatrix(device, CONSTANT_PROJECTION, MultiplyLikeD3DX(modelView, context.GetViewProjectionMatrix()));

		// The water is at a height of 0 in the world.
		TMatrix44 modelWorld;
		modelWorld.InvertOrthogonal(context.GetWorldViewMatrix());
		TVector3 camera = GetRow(modelWorld, 3);
		modelWorld.Multiply(modelView);
		TVector3 model = GetRow(modelWorld, 3);
		TMatrix44& worldModel = modelWorld;
		worldModel.InvertOrthogonal();
		const TVector3 up = GetRow(worldModel, 1);
		TVector4 surface;
		TMatrix44::TransformVector(surface, worldModel, TVector4(model.x, 0.0f, model.z, 1.0f));
		const float distance = TVector3::DotProduct(TVector3(surface.x, surface.y, surface.z), up) + 0.05f;
		SetConstant(device, CONSTANT_WATER, TVector4(-up.x, -up.y, -up.z, distance));

		if (m_bLightScattering)
			SetTerrainScatteringConstantsSkin(device, model, camera);
		SetConstant(device, CONSTANT_BONE_SCALE, TVector4(256.0f, 256.0f, 256.0f, 256.0f));
	}
	else
	{
		device->SetTransform(D3DTS_VIEW, ToD3D(TMatrix44::IDENTITY));
		device->SetTransform(D3DTS_PROJECTION, ToD3D(context.GetViewProjectionMatrix()));
		if (!rigid)
			device->SetTransform(D3D8TS_WORLD, ToD3D(modelView));
	}

	const TVector4 ambient = ToVector4(packet->GetAmbient(), 1.0f);
	const TVector4 diffuse = ToVector4(packet->GetDiffuse(), 1.0f);
	const TVector3& lightDirection = packet->GetLightDir();
	const TVector3 fromLight(-lightDirection.x, -lightDirection.y, -lightDirection.z);
	const DWORD alphaRef = std::min<DWORD>(static_cast<DWORD>(packet->GetAlphaFade() * 128.0f), m_uiCurAlphaRef);
	TVector3 direction;
	if (highEnd)
	{
		TMatrix44 viewModel = modelView;
		viewModel.InvertOrthogonal();
		TMatrix44::RotateVector(direction, viewModel * s_oWorldView, fromLight);
		direction.Normalise();
		SetConstant(device, CONSTANT_LIGHT, ToVector4(direction, 0.0f));
		SetConstant(device, CONSTANT_AMBIENT, ambient);
		SetConstant(device, CONSTANT_DIFFUSE, diffuse);
		device->SetRenderState(D3DRS_ALPHAREF, alphaRef);
		SetConstant(device, CONSTANT_COLOUR, TVector4(1.0f, 1.0f, 1.0f, packet->GetAlphaFade()));
	}
	else
	{
		TMatrix44::RotateVector(direction, s_oWorldView, fromLight);
		const bool bytes = diffuse.x > 1.0f || diffuse.y > 1.0f || diffuse.z > 1.0f;
		const float scale = bytes ? 1.0f / 255.0f : 1.0f;
		D3DLIGHT9 light = {};
		light.Type = D3DLIGHT_DIRECTIONAL;
		light.Diffuse = {diffuse.x * scale, diffuse.y * scale, diffuse.z * scale, 1.0f};
		light.Specular = {1.0f, 1.0f, 1.0f, 1.0f};
		light.Ambient = {ambient.x, ambient.y, ambient.z, 0.0f};
		light.Position = {0.0f, -100.0f, 0.0f};
		light.Direction = {direction.x, direction.y, direction.z};
		light.Range = 2000.0f;
		light.Falloff = 1.0f;
		D3DMATERIAL9 material = {};
		material.Diffuse = {1.0f, 1.0f, 1.0f, packet->GetAlphaFade()};
		material.Ambient = {1.0f, 1.0f, 1.0f, 1.0f};
		device->SetRenderState(D3DRS_ALPHAREF, alphaRef);
		device->SetMaterial(&material);
		device->SetLight(0, &light);
		device->LightEnable(0, TRUE);
	}

	auto* vertices = static_cast<TVertexPoolResource*>(mesh->GetVertexPool());
	const unsigned int numVertices = vertices->GetNumVertices();
	if (!highEnd && !rigid)
	{
		// The buffer that was used longest ago.
		TSkinnedVertices* skinned = m_oSkinnedVertices.Begin();
		SkinVertex* target = nullptr;
		for (; skinned != m_oSkinnedVertices.End(); skinned = skinned->Next())
		{
			target = LockSkinnedVertices(*skinned, numVertices);
			if (target != nullptr)
			{
				m_oSkinnedVertices.Remove(skinned);
				m_oSkinnedVertices.InsertTail(skinned);
				break;
			}
		}
		if (target == nullptr)
		{
			skinned = new TSkinnedVertices(device);
			target = LockSkinnedVertices(*skinned, numVertices);
			if (target == nullptr)
			{
				delete skinned;
				return;
			}
			m_oSkinnedVertices.InsertHead(skinned);
		}
		SkinVertices(*mesh, bones, reinterpret_cast<const SkinVertex*>(vertices->GetManagedStream(0)), numVertices,
		             target);
		skinned->m_pBuffer->Unlock();
		for (TSkinMesh::SubMesh* subMesh = subMeshes; subMesh != subMeshesEnd; ++subMesh)
			DrawSubMesh(device, *subMesh, 0, numVertices, skinned);
		return;
	}

	TVertexBlockResource::HALBuffer buffer = {};
	vertices->GetHAL(&buffer);
	TRenderD3DInterface::TD3DAssert(device->SetStreamSource(0, buffer.apStreams[0], TSkinMesh::VERTEX_SIZE), nullptr);
	for (TSkinMesh::SubMesh* subMesh = subMeshes; subMesh != subMeshesEnd; ++subMesh)
	{
		if (highEnd)
		{
			for (unsigned int i = 0; i < subMesh->uiNumBones; ++i)
			{
				TMatrix44 columns;
				columns.Transpose(bones[subMesh->aBones[i]].m_oTransform);
				device->SetVertexShaderConstant(CONSTANT_BONES + i * 3, &columns, 3);
			}
		}
		else
		{
			TMatrix44 transform;
			transform.Multiply(modelView, bones[subMesh->aBones[0]].m_oTransform);
			device->SetTransform(D3D8TS_WORLD, ToD3D(transform));
		}
		DrawSubMesh(device, *subMesh, buffer.uiOffset, numVertices);
	}
}

// The model of Hoffman and Preetham as in the system shader's vertex shader, but once for the whole mesh.
void TSkinShaderHAL::SetTerrainScatteringConstantsSkin(IDirect3DDevice8* device, TVector3& model, TVector3& camera)
{
	TRenderContext& context = *GetRenderer()->GetCurrentRenderContext();
	const TSun& sun = context.GetSun();
	const TAtmosphere& atmosphere = context.GetAtmosphere();
	const float intensity = sun.GetIntensity();
	const TVector4& sunColour = sun.GetColor();
	static const float s_fOneOverLog2 = 1.0f / TMath::Log(2.0f);

	TVector4 toCamera(camera.x - model.x, camera.y - model.y, camera.z - model.z, 0.0f);
	const float distance = TMath::Sqrt(TVector4::DotProduct3(toCamera, toCamera));
	const float oneOverDistance = 1.0f / distance;
	toCamera.x *= oneOverDistance;
	toCamera.y *= oneOverDistance;
	toCamera.z *= oneOverDistance;
	const float cosine = std::max(TVector4::DotProduct3(toCamera, ToVector4(sun.GetDirection(), 1.0f)), 0.0f);
	const float onePlusCosine2 = cosine * cosine + 1.0f;

	// How much light gets through. The fourth part isn't light, and isn't used.
	const TVector4& beta = atmosphere.GetVSC_BETA_1_PLUS_2();
	const auto getDepth = [&](float value) { return value * distance * s_fOneOverLog2; };
	const float throughRed = QuickExp(getDepth(beta.x));
	const float throughGreen = QuickExp(getDepth(beta.y));
	const float throughBlue = QuickExp(getDepth(beta.z));

	// The phase function of Henyey and Greenstein.
	const TVector4& hg = atmosphere.GetVSC_HG();
	const float root = 1.0f / TMath::Sqrt(cosine * hg.z + hg.y);
	const float phase = root * root * root * hg.x;

	const TVector4& mie = atmosphere.GetVSC_BETA_DASH_1();
	const TVector4& rayleigh = atmosphere.GetVSC_BETA_DASH_2();
	const TVector4& oneOverBeta = atmosphere.GetVSC_ONE_OVER_BETA_1_PLUS_2();
	const auto getInscattering = [&](float mie, float rayleigh, float through, float oneOverBeta, float light)
	{
		return (mie * onePlusCosine2 + rayleigh * phase) * (1.0f - through) * oneOverBeta *
		       atmosphere.GetAtmInscatteringMult() * light;
	};
	TVector4 inscattering(getInscattering(mie.x, rayleigh.x, throughRed, oneOverBeta.x, sunColour.x),
	                      getInscattering(mie.y, rayleigh.y, throughGreen, oneOverBeta.y, sunColour.y),
	                      getInscattering(mie.z, rayleigh.z, throughBlue, oneOverBeta.z, sunColour.z),
	                      getInscattering(mie.w, rayleigh.w, getDepth(beta.w), oneOverBeta.w, intensity));
	inscattering.Multiply(intensity);

	// The light of the ground.
	const float extinctionMult = atmosphere.GetAtmExtinctionMult();
	TVector4 extinction(throughRed * 0.138f, throughGreen * 0.113f, throughBlue * 0.08f, 0.0f);
	extinction.Multiply(extinctionMult);
	extinction.Multiply(sunColour);
	extinction.Multiply(intensity);
	extinction.w = extinctionMult;

	// Near and far are parts of the distance to the far plane.
	const float depth = context.GetViewPlanes()[5].d;
	const float start = atmosphere.GetNear() * depth;
	const float end = atmosphere.GetFar() * depth;
	SetConstant(device, CONSTANT_INSCATTERING, inscattering);
	SetConstant(device, CONSTANT_FOG, TVector4(start, 1.0f / (end - start), 1.0f, 0.0f));
	SetConstant(device, CONSTANT_EXTINCTION, extinction);
}

TSkinMaterial* TSkinShaderHAL::CreateMaterial(const char* name)
{
	Validate();
	const auto create = [this](const char* materialName)
	{
		auto* material = static_cast<TSkinMaterialHAL*>(
		    GetRenderer()->CreateResource(&TSkinMaterialHAL::m_sClass, materialName, this));
		material->SetShader(this);
		m_oOrderTable.RegisterMaterial(material);
		return material;
	};
	TSkinMaterialHAL* material = create(name);
	if (m_bAlphaBlendMaterial)
	{
		material->m_pAlphaMaterial = create(nullptr);
		material->m_pAlphaMaterial->TSkinMaterial::Create(1);
	}
	return material;
}

TSkinMesh* TSkinShaderHAL::CreateMesh(const char* name)
{
	Validate();
	auto* mesh = static_cast<TSkinMeshHAL*>(GetRenderer()->CreateResource(&TSkinMeshHAL::m_sClass, name, this));
	mesh->SetShader(this);
	return mesh;
}

unsigned int TSkinShaderHAL::SetTextureStages(int stage0, int stage1, int stage2, int stage3)
{
	m_uiTextureStages = static_cast<unsigned int>(stage0) | static_cast<unsigned int>(stage1) << 8 |
	                    static_cast<unsigned int>(stage2) << 16 | static_cast<unsigned int>(stage3) << 24;
	return m_uiTextureStages;
}

// Only makes the model more transparent, never less. The last two are ignored.
unsigned int TSkinShaderHAL::SetTextureAlphas(unsigned char alpha0, unsigned char alpha1, unsigned char, unsigned char)
{
	const unsigned int texture0 = m_uiTextureStages & 0xFF;
	const unsigned int texture1 = m_uiTextureStages >> 8 & 0xFF;
	if (texture1 < 2)
		m_fSecondAlpha = static_cast<float>(alpha1) * (1.0f / 128.0f);
	else
		m_fSecondAlpha = texture0 == 0 ? 1.0f : 0.0f;
	m_fAlpha = std::min(m_fAlpha, static_cast<float>(alpha0) * (1.0f / 128.0f));
	return m_uiTextureAlphas;
}

void TSkinShaderHAL::SetTextureAlphasDirect(unsigned int alphas)
{
	m_uiTextureAlphas = alphas;
}

void TSkinShaderHAL::EnableRenderEnvMap(bool enable)
{
	m_bRenderEnvMap = enable;
}

bool TSkinShaderHAL::IsEnableRenderEnvMap()
{
	return m_bRenderEnvMap;
}

bool TSkinShaderHAL::IsHighEndSkinning()
{
	return m_bHighEndSkinning;
}

void TSkinShaderHAL::EnableHighEndSkinning(bool enable)
{
	m_bHighEndSkinning = enable && IsCapableHighEndSkinning();
	m_bLightScattering = enable && IsCapableScattering();
}

bool TSkinShaderHAL::IsCapableHighEndSkinning()
{
	const D3DCAPS8 caps = GetCaps(*GetRenderer());
	return (caps.VertexShaderVersion & 0xFFFF) >= 0x101 && (caps.DevCaps & D3D8DEVCAPS_HWTRANSFORMANDLIGHT) != 0;
}

bool TSkinShaderHAL::IsLightScattering()
{
	return m_bLightScattering;
}

void TSkinShaderHAL::SetLightScattering(bool enable)
{
	m_bLightScattering = enable && IsCapableScattering();
}

bool TSkinShaderHAL::IsCapableScattering()
{
	return (GetCaps(*GetRenderer()).PixelShaderVersion & 0xFFFF) >= 0x101 && IsCapableHighEndSkinning();
}

bool TSkinShaderHAL::IsAlphaBlendMaterial()
{
	return m_bAlphaBlendMaterial;
}

void TSkinShaderHAL::SetAlphaBlendMaterial(bool enable)
{
	m_bAlphaBlendMaterial = enable;
}

// This card seems not to mix two textures right if only one is visible.
void TSkinShaderHAL::GetBlendMinMax()
{
	TRenderAdapter* adapter = GetRenderer()->GetCurrentDevice()->GetMode()->GetAdapter();
	if (adapter->GetDescription().CompareNoCase("RADEON 8500 / RADEON 8500LE", -1) == 0)
	{
		m_fBlendMin = 0.005f;
		m_fBlendMax = 0.99995f;
	}
}

void TSkinShaderHAL::CheckForSSE()
{
	m_bSSE = IsProcessorFeaturePresent(PF_XMMI_INSTRUCTIONS_AVAILABLE) != FALSE;
}

void TSkinShaderHAL::CheckForSSE2()
{
	m_bSSE2 = IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE) != FALSE;
}

void TSkinShaderHAL::SSETransformVector(TVector3& result, const TMatrix44& matrix, const TVector3& vec)
{
	result = Transform(vec, matrix, GetRow(matrix, 3));
}

void TSkinShaderHAL::SSERotateVector(TVector3& result, const TMatrix44& matrix, const TVector3& vec)
{
	result = Transform(vec, matrix, TVector3(0.0f, 0.0f, 0.0f));
}

void TSkinShaderHAL::SSETransformAndRotateVector(TVector3& position, TVector3& normal, const TMatrix44& matrix,
                                                 const TVector3& fromPosition, const TVector3& fromNormal)
{
	SSETransformVector(position, matrix, fromPosition);
	SSERotateVector(normal, matrix, fromNormal);
}

float TSkinShaderHAL::QuickExp(float x)
{
	return 1.0f / (x + (x * x * 0.5f + 1.0f));
}

void TSkinShaderHAL::SetSunTheta(float theta)
{
	GetUnusedSun().SetTheta(theta);
}

void TSkinShaderHAL::SetSunIntensity(float intensity)
{
	GetUnusedSun().SetIntensity(intensity);
}

void TSkinShaderHAL::SetBetaRayMult(float mult)
{
	GetUnusedAtmosphere().SetAtmBetaRayMult(mult);
}

void TSkinShaderHAL::SetBetaMieMult(float mult)
{
	GetUnusedAtmosphere().SetAtmBetaMieMult(mult);
}

void TSkinShaderHAL::SetInscatteringMult(float mult)
{
	GetUnusedAtmosphere().SetAtmInscatteringMult(mult);
}

void TSkinShaderHAL::SetHG(float hg)
{
	GetUnusedAtmosphere().SetAtmHGg(hg);
}

void TSkinShaderHAL::SetReflectance(float reflectance)
{
	s_fReflectance = reflectance;
}

float TSkinShaderHAL::GetSunTheta()
{
	return GetUnusedSun().GetTheta();
}

float TSkinShaderHAL::GetSunIntensity()
{
	return GetUnusedSun().GetIntensity();
}

float TSkinShaderHAL::GetBetaRayMult()
{
	return GetUnusedAtmosphere().GetAtmBetaRayMult();
}

float TSkinShaderHAL::GetBetaMieMult()
{
	return GetUnusedAtmosphere().GetAtmBetaMieMult();
}

float TSkinShaderHAL::GetInscatteringMult()
{
	return GetUnusedAtmosphere().GetAtmInscatteringMult();
}

float TSkinShaderHAL::GetHG()
{
	return GetUnusedAtmosphere().GetAtmHGg();
}

float TSkinShaderHAL::GetReflectance()
{
	return s_fReflectance;
}

unsigned long TSkinShaderHAL::GetVertexShaderHandle()
{
	Validate();
	return m_uiVertexShader;
}

unsigned long TSkinShaderHAL::GetPixelShaderHandle()
{
	return m_uiEnvMapPixelShader;
}

void TSkinShaderHAL::SetCurAlphaRef(unsigned long alphaRef)
{
	m_uiCurAlphaRef = alphaRef;
}

TOrderTable* TSkinShaderHAL::GetOrderTable()
{
	return &m_oOrderTable;
}

TRenderD3DInterface* TSkinShaderHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TSkinShader::GetRenderer());
}

} // namespace Toshi
