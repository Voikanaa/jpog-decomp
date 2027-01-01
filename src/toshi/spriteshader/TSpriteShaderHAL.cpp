#include "toshi/spriteshader/TSpriteShaderHAL.h"

#include "toshi/render/DefineClass.h"
#include "toshi/renderd3d/ShaderHelpers.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TRenderContextD3D.h"
#include "toshi/renderd3d/TVertexBlockResource.h"

#include <bit>
#include <new>

namespace Toshi
{

using namespace jpog;

namespace
{

constexpr DWORD VERTEX_FORMAT = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1;
constexpr DWORD CONSTANT_PROJECTION = 0; // from model to clip coordinates, 4 registers
constexpr DWORD CONSTANT_COLOUR = 4;

constexpr const char* VERTEX_SHADER = R"(
	vs.1.0
	m4x4 oPos, v0, c0
	mul oD0, v1, c4
	mov oT0.xy, v2
)";

struct ShaderBase
{
	static inline AbstractClass m_sClass{"TSpriteShader", TShader::m_sClass};
};
struct MaterialBase
{
	static inline AbstractClass m_sClass{"TSpriteMaterial", TMaterial::m_sClass};
};
struct MeshBase
{
	static inline AbstractClass m_sClass{"TSpriteMesh", TMesh::m_sClass};
};

} // namespace

JPOG_DEFINE_CLASS(TSpriteMaterialHAL, MaterialBase)
JPOG_DEFINE_CLASS(TSpriteMeshHAL, MeshBase)
JPOG_DEFINE_CLASS(TSpriteShaderHAL, ShaderBase)

// ---------------------------------------------------------------------------------------------
// TSpriteMaterialHAL
// ---------------------------------------------------------------------------------------------

TSpriteMaterialHAL::TSpriteMaterialHAL() = default;
TSpriteMaterialHAL::TSpriteMaterialHAL(const TSpriteMaterialHAL& other) = default;
TSpriteMaterialHAL::~TSpriteMaterialHAL() = default;

void TSpriteMaterialHAL::PreRender()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (m_pTexture != nullptr)
		BindTexture(*GetRenderer(), m_pTexture);
	else
		device->SetTexture(0, nullptr);
	SetMaterialStates(device, GetFlags(), m_iBlendMode);
	if (m_iBlendMode == BLENDMODE_OPAQUE)
		SetBlending(device, D3DBLEND_ONE, D3DBLEND_ZERO, true);
}

void TSpriteMaterialHAL::PostRender()
{
	ResetMaterialStates(*GetRenderer(), GetFlags());
}

TSpriteShaderHAL* TSpriteMaterialHAL::GetShader()
{
	return static_cast<TSpriteShaderHAL*>(TMaterial::GetShader());
}

TRenderD3DInterface* TSpriteMaterialHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TMaterial::GetRenderer());
}

// ---------------------------------------------------------------------------------------------
// TSpriteMeshHAL
// ---------------------------------------------------------------------------------------------

TSpriteMeshHAL::TSpriteMeshHAL() = default;
TSpriteMeshHAL::TSpriteMeshHAL(const TSpriteMeshHAL& other) = default;
TSpriteMeshHAL::~TSpriteMeshHAL() = default;

bool TSpriteMeshHAL::Create(unsigned int flags, unsigned short, unsigned short)
{
	m_uiFlags = flags;
	SetPools(GetShader()->GetVertexPool(), GetShader()->GetIndexPool());
	return TMesh::Create();
}

bool TSpriteMeshHAL::Render()
{
	if (!TMesh::Render())
		return false;
	// The original crashes if there are too many.
	if (TRenderPacket* packet = GetShader()->GetOrderTable()->AllocRenderPacket())
	{
		packet->SetMesh(this);
		packet->SetModelViewMatrix(TMesh::GetRenderer()->GetCurrentRenderContext()->GetModelViewMatrix());
	}
	return true;
}

TSpriteMaterialHAL* TSpriteMeshHAL::GetMaterial()
{
	return static_cast<TSpriteMaterialHAL*>(TMesh::GetMaterial());
}

TSpriteShaderHAL* TSpriteMeshHAL::GetShader()
{
	return static_cast<TSpriteShaderHAL*>(TMesh::GetShader());
}

// ---------------------------------------------------------------------------------------------
// TSpriteShaderOrderTable
// ---------------------------------------------------------------------------------------------

TSpriteShaderOrderTable::TSpriteShaderOrderTable(TSpriteShaderHAL* shader, unsigned int, unsigned int maxPackets)
    : m_pShader(shader), m_uiMaxRendPackets(maxPackets), m_pRenderPackets(new TRenderPacket[maxPackets])
{
}

TSpriteShaderOrderTable::~TSpriteShaderOrderTable()
{
	delete[] m_pRenderPackets;
}

void TSpriteShaderOrderTable::Render()
{
	for (unsigned int i = 0; i < m_uiNumRendPackets; ++i)
		m_pShader->Render(&m_pRenderPackets[i]);
	m_uiNumRendPackets = 0;
}

// The original counts on when it is full, and then writes past the end.
TRenderPacket* TSpriteShaderOrderTable::AllocRenderPacket()
{
	if (m_uiNumRendPackets + 1 >= m_uiMaxRendPackets)
		return nullptr;
	return &m_pRenderPackets[m_uiNumRendPackets++];
}

TSpriteShaderHAL* TSpriteShaderOrderTable::GetShader()
{
	return m_pShader;
}

unsigned int TSpriteShaderOrderTable::GetNumRendPackets()
{
	return m_uiNumRendPackets;
}

unsigned int TSpriteShaderOrderTable::GetMaxRendPackets()
{
	return m_uiMaxRendPackets;
}

// ---------------------------------------------------------------------------------------------
// TSpriteShaderHAL
// ---------------------------------------------------------------------------------------------

// Stream 0: three floats for v0, a colour for v1 and two floats for v2.
const unsigned long TSpriteShaderHAL::SHADERDECL[] = {0x20000000, 0x40020000, 0x40040001, 0x40010002, 0xFFFFFFFF};

TSpriteShaderHAL::TSpriteShaderHAL() : m_uiVertexShader(NO_SHADER), m_oOrderTable(this, 1000, 5000)
{
}

TSpriteShaderHAL::~TSpriteShaderHAL() = default;

bool TSpriteShaderHAL::Create()
{
	OnResetDevice(); // makes the pools, which the meshes need
	if (!TSpriteShader::Create())
		return false;
	m_pLineMaterial = CreateMaterial("LineMat");
	m_pLineMaterial->SetPrimitive(TSpriteMaterial::PRIMITIVE_LINES);
	m_pLineMaterial->SetBlendMode(TSpriteMaterial::BLEND_ALPHA);
	m_pFillMaterial = CreateMaterial("FillMat");
	m_pFillMaterial->SetBlendMode(TSpriteMaterial::BLEND_ALPHA);
	return true;
}

bool TSpriteShaderHAL::Validate()
{
	if (IsValid())
		return true;
	m_bMipMapLODBias = SupportsMipMapLODBias();
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	if (device == nullptr)
		return false;
	m_bUseVertexShader = SUCCEEDED(
	    device->CreateVertexShader(SHADERDECL, GetTokens(AssembleShader(VERTEX_SHADER)), &m_uiVertexShader, 0));
	if (!m_bUseVertexShader)
		m_uiVertexShader = VERTEX_FORMAT;
	return TSpriteShader::Validate();
}

void TSpriteShaderHAL::Invalidate()
{
	if (!IsValid())
		return;
	if (m_bUseVertexShader)
		GetRenderer()->GetD3DDevice()->DeleteVertexShader(m_uiVertexShader);
	m_uiVertexShader = NO_SHADER;
	TSpriteShader::Invalidate();
}

bool TSpriteShaderHAL::OnLostDevice()
{
	Invalidate();
	// The original crashes if the device is lost twice.
	if (m_pVertexPool != nullptr)
		m_pVertexPool->DestroyResource();
	if (m_pIndexPool != nullptr)
		m_pIndexPool->DestroyResource();
	m_pVertexPool = nullptr;
	m_pIndexPool = nullptr;
	return true;
}

bool TSpriteShaderHAL::OnResetDevice()
{
	// The first of the three bits that is set.
	const auto getUsage = [flags = m_uiMeshFlags](unsigned int first)
	{
		for (unsigned int usage = 1; usage <= 4; usage *= 2)
		{
			if ((flags & first * usage) != 0)
				return usage;
		}
		return 0u;
	};
	auto* vertices = static_cast<TVertexFactoryResourceInterface*>(
	    GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_VFSYSVNDUV1));
	m_pVertexPool = vertices->CreatePool(m_uiMaxVertices, getUsage(0x1));
	auto* indices = static_cast<TIndexFactoryResourceInterface*>(
	    GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_IFSYS));
	m_pIndexPool = indices->CreatePool(m_uiMaxIndices, getUsage(0x8) | ((m_uiMeshFlags & 0x40) != 0 ? 0x8u : 0x10u));
	for (MeshNode* node = m_oMeshes.Begin(); node != m_oMeshes.End(); node = node->Next())
		node->m_pMesh->SetPools(m_pVertexPool, m_pIndexPool);
	Validate();
	return true;
}

void TSpriteShaderHAL::OnDestroy()
{
	TSpriteShader::OnDestroy();
}

void TSpriteShaderHAL::Flush()
{
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	TRenderD3DInterface::TD3DAssert(device->SetVertexShader(GetVertexShaderHandle()), nullptr);
	device->SetPixelShader(0);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_ALPHAREF, 0);
	device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
	SetFirstTextureStage(device, D3DTA_CURRENT, D3DTA_TEXTURE);
	if (m_bMipMapLODBias) // sharper
		device->SetTextureStageState(0, D3D8TSS_MIPMAPLODBIAS, std::bit_cast<DWORD>(-2.0f));
	DisableTextureStage(device, 1);
	device->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	m_oOrderTable.Render();
	if (m_bMipMapLODBias)
		device->SetTextureStageState(0, D3D8TSS_MIPMAPLODBIAS, 0);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

void TSpriteShaderHAL::Render(TRenderPacket* packet)
{
	auto* mesh = static_cast<TSpriteMeshHAL*>(packet->GetMesh());
	if (mesh->IsDying())
		return;
	IDirect3DDevice8* device = GetRenderer()->GetD3DDevice();
	auto& context = static_cast<TRenderContextD3D&>(*GetRenderer()->GetCurrentRenderContext());
	// Quirk `sprite-no-material`: the original crashes if the picture's library isn't loaded any more.
	TSpriteMaterialHAL* material = mesh->GetMaterial();
	if (material == nullptr)
		return;
	material->PreRender();
	if (m_bUseVertexShader)
	{
		SetConstant(device, CONSTANT_COLOUR, TVector4(1.0f, 1.0f, 1.0f, 1.0f));
		SetMatrix(device, CONSTANT_PROJECTION,
		          MultiplyLikeD3DX(packet->GetModelViewMatrix(), context.GetViewProjectionMatrix()));
	}
	else
	{
		device->SetTransform(D3DTS_PROJECTION, ToD3D(context.GetViewProjectionMatrix()));
		device->SetTransform(D3D8TS_WORLD, ToD3D(packet->GetModelViewMatrix()));
		device->SetTransform(D3DTS_VIEW, ToD3D(TMatrix44::IDENTITY));
		SetTextureStages(device);
	}
	device->SetRenderState(D3D8RS_ZBIAS, 0);

	auto* vertices = static_cast<TVertexPoolResource*>(mesh->GetVertexPool());
	auto* indices = static_cast<TIndexPoolResource*>(mesh->GetIndexPool());
	TVertexBlockResource::HALBuffer vertexBuffer = {};
	TIndexBlockResource::HALBuffer indexBuffer = {};
	vertices->GetHAL(&vertexBuffer);
	indices->GetHAL(&indexBuffer);
	device->SetStreamSource(0, vertexBuffer.apStreams[0], sizeof(Vertex));
	device->SetIndices(indexBuffer.pBuffer, vertexBuffer.uiOffset);

	const auto draw = [&](D3DPRIMITIVETYPE type, unsigned int count)
	{
		// The original forgets the offset of the pool, which is 0 as long as the buffer has only this one.
		device->DrawIndexedPrimitive(type, 0, vertices->GetNumVertices(), indexBuffer.uiOffset + mesh->GetFirstIndex(),
		                             count);
	};
	const unsigned int numIndices = mesh->GetNumIndices();
	if (material->GetPrimitive() == TSpriteMaterial::PRIMITIVE_LINES)
		draw(D3DPT_LINELIST, numIndices / 2);
	else if (material->GetPrimitive() == TSpriteMaterial::PRIMITIVE_TRIANGLES)
	{
		if ((static_cast<TIndexPoolResourceInterface*>(indices)->GetFlags() & 0x8) != 0)
			draw(D3DPT_TRIANGLESTRIP, numIndices - 2);
		else
			draw(D3DPT_TRIANGLELIST, numIndices / 3);
	}
	material->PostRender();
}

TSpriteMaterial* TSpriteShaderHAL::CreateMaterial(const char* name)
{
	Validate();
	auto* material =
	    static_cast<TSpriteMaterialHAL*>(GetRenderer()->CreateResource(&TSpriteMaterialHAL::m_sClass, name, this));
	material->SetShader(this);
	material->SetFlag(FLAG_TWO_SIDED, true);
	return material;
}

TSpriteMesh* TSpriteShaderHAL::CreateMesh(const char* name)
{
	Validate();
	auto* mesh = static_cast<TSpriteMeshHAL*>(GetRenderer()->CreateResource(&TSpriteMeshHAL::m_sClass, name, this));
	mesh->SetShader(this);
	return mesh;
}

TSpriteMesh* TSpriteShaderHAL::CreateMesh(int count, int& size)
{
	size = sizeof(TSpriteMeshHAL);
	auto* memory =
	    static_cast<TSpriteMeshHAL*>(::operator new(sizeof(TSpriteMeshHAL) * static_cast<std::size_t>(count)));
	for (int i = 0; i < count; ++i)
	{
		auto* mesh = static_cast<TSpriteMeshHAL*>(
		    GetRenderer()->CreateResourceInPlace(&TSpriteMeshHAL::m_sClass, memory + i, nullptr, this));
		mesh->SetShader(this);
	}
	return memory;
}

void TSpriteShaderHAL::BeginMeshGeneration()
{
	m_pIndexPool->Lock(&m_oIndices);
	m_pVertexPool->Lock(&m_oVertices);
	BeginMeshes();
}

void TSpriteShaderHAL::EndMeshGeneration()
{
	EndMeshes();
	m_pIndexPool->Unlock(static_cast<unsigned short>(GetNumIndices()));
	m_pVertexPool->Unlock(static_cast<unsigned short>(GetNumVertices()));
}

bool TSpriteShaderHAL::SupportsMipMapLODBias()
{
	return (GetCaps(*GetRenderer()).RasterCaps & D3D8PRASTERCAPS_MIPMAPLODBIAS) != 0;
}

void TSpriteShaderHAL::SetMaterial(TSpriteMaterial* material)
{
	TSpriteShader::SetMaterial(material);
}

void TSpriteShaderHAL::SetColour(const TGUIColour& colour)
{
	TSpriteShader::SetColour(colour);
}

void TSpriteShaderHAL::SetFont(TGUIFont* font)
{
	TSpriteShader::SetFont(font);
}

void TSpriteShaderHAL::RenderRectangle(const TVector2& position0, const TVector2& uv0, const TVector2& position1,
                                       const TVector2& uv1, float z)
{
	TSpriteShader::RenderRectangle(position0, uv0, position1, uv1, z);
}

void TSpriteShaderHAL::SetAlphaTestEnabled(bool)
{
}

void TSpriteShaderHAL::SetAlphaBlendEnabled(bool)
{
}

void TSpriteShaderHAL::SetDepthWriteEnabled(bool)
{
}

void TSpriteShaderHAL::SetDepthReadEnabled(bool)
{
}

void TSpriteShaderHAL::SetClipEnabled(bool)
{
}

void TSpriteShaderHAL::SetAlphaTest(CompareFunction, float)
{
}

void TSpriteShaderHAL::SetAlphaBlendMode(BlendMode, BlendMode)
{
}

void TSpriteShaderHAL::SetAlphaBlendOp(BlendOp)
{
}

void TSpriteShaderHAL::SetDepthTest(CompareFunction)
{
}

void TSpriteShaderHAL::SetClip(TVector2, TVector2)
{
}

void TSpriteShaderHAL::RenderString(const TWString&, const TVector2&)
{
}

void TSpriteShaderHAL::RenderString(const TWString&, const TVector2&, const TVector2&, float, float)
{
}

void TSpriteShaderHAL::BatchRenderRectangle(BatchHandle&, const TVector2&, const TVector2&, float, const TVector2&,
                                            const TVector2&)
{
}

TVertexPoolResourceInterface* TSpriteShaderHAL::GetVertexPool()
{
	return m_pVertexPool;
}

TIndexPoolResourceInterface* TSpriteShaderHAL::GetIndexPool()
{
	return m_pIndexPool;
}

unsigned long TSpriteShaderHAL::GetVertexShaderHandle()
{
	Validate();
	return m_uiVertexShader;
}

TSpriteShaderOrderTable* TSpriteShaderHAL::GetOrderTable()
{
	return &m_oOrderTable;
}

TRenderD3DInterface* TSpriteShaderHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TSpriteShader::GetRenderer());
}

} // namespace Toshi
