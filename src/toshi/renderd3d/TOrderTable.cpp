#include "toshi/renderd3d/TOrderTable.h"

#include "toshi/render/TMaterial.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"

namespace Toshi
{

TRenderPacket::TRenderPacket()
    : m_pNext(nullptr), m_pRegMaterial(nullptr), m_pMesh(nullptr), m_pSkeletonInstance(nullptr),
      m_oAmbient(0.24f, 0.24f, 0.24f), m_oDiffuse(1.0f, 1.0f, 0.65f), m_oLightDir(-0.47f, 0.74f, 0.47f),
      m_fAlphaFade(1.0f), m_uiTextureFade(255)
{
}

TRenderPacket::~TRenderPacket() = default;

TRenderPacket* TRenderPacket::GetNext()
{
	return m_pNext;
}

TRenderPacket* TRenderPacket::SetNext(TRenderPacket* next)
{
	TRenderPacket* old = m_pNext;
	m_pNext = next;
	return old;
}

TRegMaterial* TRenderPacket::GetRegMat()
{
	return m_pRegMaterial;
}

void TRenderPacket::SetRegMat(TRegMaterial* material)
{
	m_pRegMaterial = material;
}

TMesh* TRenderPacket::GetMesh()
{
	return m_pMesh;
}

void TRenderPacket::SetMesh(TMesh* mesh)
{
	m_pMesh = mesh;
}

TMatrix44& TRenderPacket::GetModelViewMatrix()
{
	return m_oModelView;
}

void TRenderPacket::SetModelViewMatrix(const TMatrix44& matrix)
{
	m_oModelView = matrix;
}

TSkeletonInstance* TRenderPacket::GetSkeletonInstance()
{
	return m_pSkeletonInstance;
}

void TRenderPacket::SetSkeletonInstance(TSkeletonInstance* skeleton)
{
	m_pSkeletonInstance = skeleton;
}

const TVector3& TRenderPacket::GetAmbient()
{
	return m_oAmbient;
}

void TRenderPacket::SetAmbient(const TVector3& colour)
{
	m_oAmbient = colour;
}

const TVector3& TRenderPacket::GetDiffuse()
{
	return m_oDiffuse;
}

void TRenderPacket::SetDiffuse(const TVector3& colour)
{
	m_oDiffuse = colour;
}

const TVector3& TRenderPacket::GetLightDir()
{
	return m_oLightDir;
}

void TRenderPacket::SetLightDir(const TVector3& direction)
{
	m_oLightDir = direction;
}

float TRenderPacket::GetAlphaFade()
{
	return m_fAlphaFade;
}

void TRenderPacket::SetAlphaFade(float fade)
{
	m_fAlphaFade = fade;
}

float TRenderPacket::GetTextureFade()
{
	return static_cast<float>(m_uiTextureFade) * (1.0f / 255.0f);
}

void TRenderPacket::SetTextureFade(float fade)
{
	m_uiTextureFade = static_cast<unsigned char>(static_cast<long long>(fade * 255.0f));
}

TRegMaterial::TRegMaterial()
    : m_uiFlags(0), m_pOrderTable(nullptr), m_pMaterial(nullptr), m_pRenderPackets(nullptr),
      m_pNextUsedMaterial(nullptr)
{
}

TRegMaterial::~TRegMaterial() = default;

TRenderPacket* TRegMaterial::AddRenderPacket(TMesh* mesh)
{
	TRenderPacket* packet = m_pOrderTable->AllocRenderPacket();
	if (packet == nullptr)
		return nullptr;
	packet->SetNext(m_pRenderPackets);
	m_pRenderPackets = packet;
	m_pOrderTable->UseMaterial(this);
	packet->SetMesh(mesh);
	return packet;
}

void TRegMaterial::Render()
{
	m_pMaterial->PreRender();
	for (TRenderPacket* packet = m_pRenderPackets; packet != nullptr; packet = packet->GetNext())
		packet->GetMesh()->GetShader()->Render(packet);
	m_pRenderPackets = nullptr;
	m_uiFlags &= ~FLAG_USED;
	m_pMaterial->PostRender();
}

unsigned int TRegMaterial::GetFlags()
{
	return m_uiFlags;
}

void TRegMaterial::SetFlags(unsigned int flags)
{
	m_uiFlags = flags;
}

TOrderTable* TRegMaterial::GetOrderTable()
{
	return m_pOrderTable;
}

void TRegMaterial::SetOrderTable(TOrderTable* table)
{
	m_pOrderTable = table;
}

TMaterial* TRegMaterial::GetMaterial()
{
	return m_pMaterial;
}

void TRegMaterial::SetMaterial(TMaterial* material)
{
	m_pMaterial = material;
}

TRenderPacket* TRegMaterial::GetRenderPackets()
{
	return m_pRenderPackets;
}

TRegMaterial* TRegMaterial::GetNexUsedMaterial()
{
	return m_pNextUsedMaterial;
}

void TRegMaterial::SetNexUsedMaterial(TRegMaterial* material)
{
	m_pNextUsedMaterial = material;
}

TOrderTable::TOrderTable(TShader* shader, unsigned int maxMaterials, unsigned int maxRendPackets)
    : m_pShader(shader), m_uiMaxMaterials(maxMaterials), m_uiMaxRendPackets(maxRendPackets), m_uiNumRendPackets(0),
      m_pRegMaterials(new TRegMaterial[maxMaterials]), m_pRenderPackets(new TRenderPacket[maxRendPackets]),
      m_pUsedMaterials(nullptr), m_pUsedBlendedMaterials(nullptr)
{
	for (unsigned int i = 0; i < maxMaterials; ++i)
	{
		m_pRegMaterials[i].SetOrderTable(this);
		m_oFreeMaterials.InsertHead(&m_pRegMaterials[i]);
	}
}

TOrderTable::~TOrderTable()
{
	DeregisterAllMaterials();
	while (m_oFreeMaterials.Count() != 0)
		m_oFreeMaterials.Remove(m_oFreeMaterials.Begin());
	delete[] m_pRegMaterials;
	delete[] m_pRenderPackets;
}

TRegMaterial* TOrderTable::RegisterMaterial(TMaterial* material)
{
	if (material->GetRegMaterial() != nullptr)
		return material->GetRegMaterial();
	if (m_oFreeMaterials.Count() == 0)
		return nullptr;
	TRegMaterial* registered = m_oFreeMaterials.Begin();
	m_oFreeMaterials.Remove(registered);
	m_oMaterials.InsertTail(registered);
	registered->SetFlags(TRegMaterial::FLAG_REGISTERED);
	registered->SetMaterial(material);
	material->SetRegMaterial(registered);
	return registered;
}

void TOrderTable::DeregisterMaterial(TRegMaterial* material)
{
	if ((material->GetFlags() & TRegMaterial::FLAG_REGISTERED) == 0)
		return;
	material->List()->Remove(material);
	m_oFreeMaterials.InsertHead(material);
	material->SetFlags(0);
	material->GetMaterial()->SetRegMaterial(nullptr);
	material->SetMaterial(nullptr);
}

void TOrderTable::DeregisterAllMaterials()
{
	while (m_oMaterials.Count() != 0)
		DeregisterMaterial(m_oMaterials.Begin());
}

void TOrderTable::UseMaterial(TRegMaterial* material)
{
	if ((material->GetFlags() & TRegMaterial::FLAG_USED) != 0)
		return;
	material->SetFlags(material->GetFlags() | TRegMaterial::FLAG_USED);
	const bool blended = (material->GetMaterial()->GetFlags() & 2) != 0;
	TRegMaterial*& first = blended ? m_pUsedBlendedMaterials : m_pUsedMaterials;
	material->SetNexUsedMaterial(first);
	first = material;
}

void TOrderTable::Render()
{
	const bool blended = TRenderInterface_GetFlushShaderSorted();
	TRegMaterial*& first = blended ? m_pUsedBlendedMaterials : m_pUsedMaterials;
	for (TRegMaterial* material = first; material != nullptr; material = material->GetNexUsedMaterial())
		material->Render();
	if (blended)
		m_uiNumRendPackets = 0;
	first = nullptr;
}

TRenderPacket* TOrderTable::AllocRenderPacket()
{
	// The original counts on after the last one and then writes past the end.
	if (m_uiNumRendPackets + 1 >= m_uiMaxRendPackets)
		return nullptr;
	return &m_pRenderPackets[m_uiNumRendPackets++];
}

TShader* TOrderTable::GetShader()
{
	return m_pShader;
}

unsigned int TOrderTable::GetMaxMaterials()
{
	return m_uiMaxMaterials;
}

unsigned int TOrderTable::GetNumMaterials()
{
	return static_cast<unsigned int>(m_oMaterials.Count());
}

unsigned int TOrderTable::GetMaxRendPackets()
{
	return m_uiMaxRendPackets;
}

unsigned int TOrderTable::GetNumRendPackets()
{
	return m_uiNumRendPackets;
}

} // namespace Toshi
