#pragma once

#include "common/layout.h"
#include "toshi/kernel/math/TAABox.h"
#include "toshi/render/TIndexPoolResource.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TVertexPoolResource.h"

namespace Toshi
{

// The mesh of a model: vertices that move with up to four bones each. The engine defines it inline; TSkinMeshHAL
// (TSkinShaderD3D.dll) draws it. The names of the members and of the new virtuals are ours, as the slots have none.
class TSkinMesh : public TMesh
{
public:
	static constexpr unsigned int MAX_BONES = 28;
	static constexpr int VERTEX_SIZE = 40;
	static constexpr unsigned int FLAG_LOCKED = 0x8000;
	static constexpr unsigned short ALL = 0xFFFF; // for Unlock

	// The triangles that move with the same bones.
	struct SubMesh
	{
		TSkinMesh* pMesh = nullptr;
		unsigned short uiUnknown4 = 0;
		unsigned short uiNumVertices = 0; // which come after those of the sub-mesh before
		TIndexPoolResourceInterface* pIndexPool = nullptr;
		TAABox oBounds;
		unsigned int uiNumBones = 0;
		unsigned int aBones[MAX_BONES]; // of the skeleton
	};

	bool Validate() override;
	void Invalidate() override;

	virtual bool Create(unsigned int flags, unsigned short maxVertices, unsigned int numSubMeshes);
	virtual bool Lock(TVertexPoolResourceInterface::LockBuffer* buffer);
	virtual void Unlock(unsigned short numVertices);
	virtual TVertexPoolResourceInterface* GetVertexPool();
	using TMesh::SetMaterial;
	using TMesh::SetShader;
	using TResource::Create;

	unsigned int m_uiFlags = 0;
	unsigned short m_uiMaxVertices = 0;
	unsigned short m_uiNumSubMeshes = 0;
	TVertexPoolResourceInterface* m_pVertexPool = nullptr;
	SubMesh* m_aSubMeshes = nullptr;
	unsigned int m_uiUnknown48 = 0;

protected:
	void OnDestroy() override;
};

JPOG_ASSERT_SIZE(TSkinMesh::SubMesh, 0x98);
JPOG_ASSERT_SIZE(TSkinMesh, 0x4C);

} // namespace Toshi
