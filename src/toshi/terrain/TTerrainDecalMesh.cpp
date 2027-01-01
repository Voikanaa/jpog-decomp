#include "toshi/terrain/TTerrainDecalMesh.h"

#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSysMesh.h"
#include "toshi/terrain/TTerrainSection.h"
#include "toshi/terrain/TerrainDecalVertex.h"

namespace Toshi
{

namespace
{

constexpr unsigned int NUM_MESHES = 16;
constexpr unsigned int NUM_VERTICES = 12;
constexpr float BLOCK_SIZE = 8.0f;
constexpr float HEIGHT = -1.775f; // a bit above the height that roads are at

} // namespace

TMaterial* TTerrainDecalMesh::sm_pAltMaterial = nullptr;
TMaterial* TTerrainDecalMesh::sm_pNormMaterial = nullptr;
TSysMesh** TTerrainDecalMesh::sm_apMeshes = nullptr;
bool TTerrainDecalMesh::sm_bCreated = false;

TTerrainDecalMesh::TTerrainDecalMesh() : m_uiExitMask(0), m_ui8BlockMask(0)
{
}

TTerrainDecalMesh::~TTerrainDecalMesh()
{
	Remove();
}

TTerrainDecalMesh& TTerrainDecalMesh::operator=(const TTerrainDecalMesh& other)
{
	TNode::operator=(other);
	m_uiExitMask = other.m_uiExitMask;
	m_ui8BlockMask = other.m_ui8BlockMask;
	return *this;
}

unsigned int TTerrainDecalMesh::GetExitMask()
{
	return m_uiExitMask;
}

unsigned char TTerrainDecalMesh::GetBlockMask()
{
	return m_ui8BlockMask;
}

void TTerrainDecalMesh::SetMasks(unsigned int exitMask, unsigned char blockMask)
{
	m_uiExitMask = exitMask;
	m_ui8BlockMask = blockMask;
}

void TSTDCALL TTerrainDecalMesh::SetMaterials(TMaterial* normal, TMaterial* alternative)
{
	sm_pNormMaterial = normal;
	sm_pAltMaterial = alternative;
}

void TSTDCALL TTerrainDecalMesh::Create()
{
	if (sm_bCreated)
		return;
	sm_bCreated = true;
	sm_apMeshes = static_cast<TSysMesh**>(tmalloc(NUM_MESHES * sizeof(TSysMesh*), nullptr, -1));
	const TVector2 corners[] = {{BLOCK_SIZE, 0.0f}, {BLOCK_SIZE, BLOCK_SIZE}, {0.0f, BLOCK_SIZE}, {0.0f, 0.0f}};
	const TVector2 uvs[] = {{1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f}};
	const auto makeVertex = [](const TVector2& position, const TVector2& uv)
	{ return jpog::TerrainDecalVertex{position.x, HEIGHT, position.y, 0xFFFFFFFF, uv.x, uv.y}; };
	const jpog::TerrainDecalVertex centre = makeVertex({BLOCK_SIZE / 2.0f, BLOCK_SIZE / 2.0f}, {0.5f, 0.5f});
	TResource* shader = TRenderInterface::GetInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS);
	for (unsigned int exits = 0; exits < NUM_MESHES; exits++)
	{
		TSysMesh* mesh = static_cast<TSysShader*>(shader)->CreateMesh(nullptr);
		sm_apMeshes[exits] = mesh;
		if (mesh == nullptr ||
		    !mesh->Create(TSysMesh::FLAG_VERTICES_1 | TSysMesh::FLAG_INDICES_1, NUM_VERTICES, NUM_VERTICES))
			continue;
		TSysMesh::LockBuffer buffer = {};
		mesh->Lock(&buffer);
		auto* vertices = static_cast<jpog::TerrainDecalVertex*>(buffer.oVertices.apStreams[0]);
		// The original expects that the mesh could be locked; we check it.
		if (vertices != nullptr && buffer.oIndices.pIndices != nullptr)
		{
			for (unsigned int side = 0; side < 4; side++)
			{
				// Two opposite sides have the next part of the texture with an exit, the others without one.
				const bool hasExit = (exits >> side & 1) != 0;
				const unsigned int turn = hasExit == (side == 1 || side == 3) ? 1 : 0;
				*vertices++ = makeVertex(corners[(side + 1) & 3], uvs[(side + 1 + turn) & 3]);
				*vertices++ = centre;
				*vertices++ = makeVertex(corners[side], uvs[(side + turn) & 3]);
			}
			for (unsigned int i = 0; i < NUM_VERTICES; i++)
				buffer.oIndices.pIndices[i] = static_cast<unsigned short>(i);
		}
		mesh->Unlock(NUM_VERTICES, NUM_VERTICES);
		mesh->SetZBias(2);
	}
}

void TTerrainDecalMesh::Render(TTerrainSection* section)
{
	if (m_ui8BlockMask == 0)
		return;
	TRenderContext* context = TRenderInterface::GetInterface()->GetCurrentRenderContext();
	const TMatrix44 modelView = context->GetModelViewMatrix();
	unsigned int sectionX;
	unsigned int sectionZ;
	section->GetPos(sectionX, sectionZ);
	const float x = static_cast<float>(sectionX * 16);
	const float z = static_cast<float>(sectionZ * 16);
	for (unsigned int block = 0; block < 4; block++)
	{
		if ((m_ui8BlockMask >> block & 1) == 0)
			continue;
		TSysMesh* mesh = sm_apMeshes[m_uiExitMask >> (block * 4) & 15];
		mesh->SetMaterial((m_ui8BlockMask >> (block + 4) & 1) != 0 ? sm_pAltMaterial : sm_pNormMaterial);
		TMatrix44 matrix = modelView;
		matrix.Translate(TVector3((block & 1) != 0 ? x + BLOCK_SIZE : x, 0.0f, block >= 2 ? z + BLOCK_SIZE : z));
		context->SetModelViewMatrix(matrix);
		mesh->Render();
	}
	context->SetModelViewMatrix(modelView);
}

void TSTDCALL TTerrainDecalMesh::Destroy()
{
	if (!sm_bCreated)
		return;
	sm_bCreated = false;
	for (int i = 0; i < 16; i++)
		sm_apMeshes[i]->DestroyResource();
	tfree(sm_apMeshes);
	sm_apMeshes = nullptr;
	sm_pNormMaterial = nullptr;
	sm_pAltMaterial = nullptr;
}

} // namespace Toshi
