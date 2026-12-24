#pragma once

#include "common/layout.h"
#include "toshi/render/TIndexPoolResource.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TVertexPoolResource.h"

namespace Toshi
{

// The mesh of a model. The engine defines it inline; TSkinMeshHAL (TSkinShaderD3D.dll) implements it. The names
// of the members and of the new virtuals are ours, as the slots have none.
class TSkinMesh : public TMesh
{
public:
	static constexpr unsigned int MAX_BONES = 28;
	static constexpr int VERTEX_SIZE = 40;

	// The triangles that move with the same bones.
	struct SubMesh
	{
		TSkinMesh* pMesh;
		unsigned short uiUnknown4;
		unsigned short uiUnknown6;
		TIndexPoolResourceInterface* pIndexPool;
		unsigned int aUnknownC[6];
		unsigned int uiNumBones;
		unsigned int aBones[MAX_BONES];
	};

	virtual bool Create(unsigned int flags, unsigned short maxVertices, unsigned int numSubMeshes) = 0;
	virtual bool Lock(TVertexPoolResourceInterface::LockBuffer* buffer) = 0;
	virtual void Unlock(unsigned short numVertices) = 0;
	using TMesh::SetMaterial;
	using TResource::Create;

	unsigned int m_aUnknown38[3];
	SubMesh* m_aSubMeshes;
};

JPOG_ASSERT_SIZE(TSkinMesh::SubMesh, 0x98);
JPOG_ASSERT_SIZE(TSkinMesh, 0x48);

} // namespace Toshi
