#include "toshi/renderd3d/TModelD3D.h"

#include "toshi/kernel/TObject.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkinMesh.h"

#include <cstdint>

namespace Toshi
{

namespace
{

// The meshes in a `.tmd` file, after the skeleton: a FileMeshes, then the levels of detail, each followed by its
// meshes, each followed by its sub-meshes, each followed by its bones, vertices and indices.
struct FileMeshes
{
	std::int32_t iLODCount;
	float fCoarseBoundingRadius;
};

struct FileLOD
{
	std::int32_t iMeshCount;
	std::int32_t iUnknown4; // the original makes room for this many more, but never fills it
	float afVisSphere[4];
};
static_assert(sizeof(FileLOD) == 0x18);

struct FileMesh
{
	std::uint32_t uiSubMeshCount;
	std::uint32_t uiMaxIndices; // of a sub-mesh
	std::uint32_t uiVertexCount;
	char szMaterial[32];
};
static_assert(sizeof(FileMesh) == 0x2C);

struct FileSubMesh
{
	std::uint32_t uiIndexCount;
	std::uint32_t uiVertexCount;
	std::uint32_t uiBoneCount;
	std::uint32_t uiNumVertices; // TSkinMesh::SubMesh::uiNumVertices
	float aBounds[6];
};
static_assert(sizeof(FileSubMesh) == 0x28);

constexpr std::int32_t MAX_MESHES = 0x10000;
constexpr std::uint32_t MAX_SUB_MESHES = 0x10000;

bool ReadAll(TFile* file, void* target, std::uint32_t size)
{
	return file->Read(target, static_cast<int>(size)) == static_cast<int>(size);
}

TMaterial* GetMaterial(TRenderInterface* renderer, TSkinShader* shader, const char* name)
{
	TMaterial* material = renderer->GetMaterialLibraryManager()->GetMaterial(name);
	const TClass* skinMaterial = TClass::Find("TSkinMaterial", nullptr);
	if (material != nullptr && skinMaterial != nullptr && material->IsA(*skinMaterial))
		return material;
	// Without the right material the mesh shows the renderer's texture for missing ones.
	TSkinMaterial* replacement = shader->CreateMaterial(nullptr);
	replacement->Create(0);
	replacement->SetFlag(1, false);
	replacement->m_apTextures[0] = renderer->GetInvalidTexture();
	return replacement;
}

bool ReadSubMesh(TFile* file, TSkinMesh* mesh, TSkinMesh::SubMesh& subMesh, unsigned short maxIndices)
{
	FileSubMesh header;
	if (!ReadAll(file, &header, sizeof(header)) || header.uiBoneCount > TSkinMesh::MAX_BONES ||
	    !ReadAll(file, subMesh.aBones, header.uiBoneCount * 4))
		return false;
	subMesh.pMesh = mesh;
	if (subMesh.pIndexPool == nullptr)
	{
		auto* factory = static_cast<TIndexFactoryResourceInterface*>(
		    mesh->GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_IFSYS));
		subMesh.pIndexPool = factory->CreatePool(maxIndices, 9);
	}
	subMesh.uiNumBones = header.uiBoneCount;
	subMesh.uiNumVertices = static_cast<unsigned short>(header.uiNumVertices);
	const float* bounds = header.aBounds;
	subMesh.oBounds.SetBox(bounds[0], bounds[1], bounds[2], bounds[3], bounds[4], bounds[5]);

	if (header.uiVertexCount != 0)
	{
		TVertexPoolResourceInterface::LockBuffer buffer = {};
		if (mesh->Lock(&buffer))
		{
			const bool read = ReadAll(file, buffer.apStreams[0], header.uiVertexCount * TSkinMesh::VERTEX_SIZE);
			mesh->Unlock(static_cast<unsigned short>(header.uiVertexCount));
			if (!read)
				return false;
		}
	}
	if (header.uiIndexCount != 0)
	{
		TIndexPoolResourceInterface::LockBuffer buffer = {};
		if (header.uiIndexCount > maxIndices || !subMesh.pIndexPool->Lock(&buffer))
			return false;
		const bool read = ReadAll(file, buffer.pIndices, header.uiIndexCount * 2);
		subMesh.pIndexPool->Unlock(static_cast<unsigned short>(header.uiIndexCount));
		if (!read)
			return false;
	}
	return true;
}

} // namespace

TModelD3D::TModelD3D() = default;
TModelD3D::~TModelD3D() = default;

bool TModelD3D::Create(const char* path, bool load)
{
	m_uiFlags |= FLAG_CREATED;
	if (load && !Load(path))
	{
		m_uiFlags &= ~FLAG_CREATED;
		return false;
	}
	return true;
}

void TModelD3D::Delete()
{
	Unload();
	delete this;
}

bool TModelD3D::Load(const char* path)
{
	if (IsLoaded())
		return true;
	if (!LoadTMD(path))
	{
		Unload(); // what was read before the error
		return false;
	}
	m_uiFlags |= FLAG_LOADED;
	return true;
}

void TModelD3D::Unload()
{
	if (m_pSkeleton != nullptr)
	{
		m_pSkeleton->Delete();
		m_pSkeleton = nullptr;
	}
	for (int i = 0; i < m_iLODCount; ++i)
	{
		TModelLOD& lod = m_aLODs[i];
		for (int j = 0; j < lod.m_iMeshCount; ++j)
			if (lod.m_apMeshes[j] != nullptr)
				lod.m_apMeshes[j]->DestroyResource();
		tfree(lod.m_apMeshes);
		lod.m_apMeshes = nullptr;
		lod.m_iMeshCount = 0;
	}
	m_uiFlags &= ~FLAG_LOADED;
}

// The original doesn't check the file.
bool TModelD3D::LoadTMDHAL(TFile* file)
{
	TRenderInterface* renderer = TRenderInterface::GetRenderer();
	auto* shader = static_cast<TSkinShader*>(renderer->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSKIN));
	FileMeshes header;
	if (!ReadAll(file, &header, sizeof(header)) || header.iLODCount > MAX_LODS)
		return false;
	m_iLODCount = header.iLODCount;
	m_fCoarseBoundingRadius = header.fCoarseBoundingRadius;
	for (int i = 0; i < m_iLODCount; ++i)
	{
		FileLOD fileLOD;
		if (!ReadAll(file, &fileLOD, sizeof(fileLOD)) || fileLOD.iMeshCount < 0 || fileLOD.iMeshCount > MAX_MESHES)
			return false;
		TModelLOD& lod = m_aLODs[i];
		lod.m_oVisSphere =
		    TSphere(fileLOD.afVisSphere[0], fileLOD.afVisSphere[1], fileLOD.afVisSphere[2], fileLOD.afVisSphere[3]);
		lod.m_apMeshes =
		    static_cast<TMesh**>(tmalloc(fileLOD.iMeshCount * static_cast<int>(sizeof(TMesh*)), nullptr, -1));
		for (int j = 0; j < fileLOD.iMeshCount; ++j)
		{
			FileMesh fileMesh;
			if (!ReadAll(file, &fileMesh, sizeof(fileMesh)) || fileMesh.uiSubMeshCount > MAX_SUB_MESHES)
				return false;
			fileMesh.szMaterial[sizeof(fileMesh.szMaterial) - 1] = '\0';
			TSkinMesh* mesh = shader->CreateMesh(nullptr);
			lod.m_apMeshes[lod.m_iMeshCount++] = mesh;
			mesh->Create(0, static_cast<unsigned short>(fileMesh.uiVertexCount), fileMesh.uiSubMeshCount);
			mesh->SetMaterial(GetMaterial(renderer, shader, fileMesh.szMaterial));
			for (std::uint32_t k = 0; k < fileMesh.uiSubMeshCount; ++k)
				if (!ReadSubMesh(file, mesh, mesh->m_aSubMeshes[k], static_cast<unsigned short>(fileMesh.uiMaxIndices)))
					return false;
		}
	}
	return true;
}

} // namespace Toshi
