#pragma once

#include "common/layout.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TIndexPoolResource.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TVertexPoolResource.h"

namespace Toshi
{

// A mesh of the system shader, for TSysMeshHAL (TSysShaderD3D.dll), which also has the code of this class: the engine
// defines it inline. The names of the members and most new virtuals are ours, as the slots have none.
class TSysMesh : public TMesh
{
public:
	// How the vertices and indices are used, see the flags of TVertexPoolResource and TIndexPoolResource.
	enum : unsigned int
	{
		FLAG_VERTICES_1 = 0x1,
		FLAG_VERTICES_2 = 0x2,
		FLAG_VERTICES_4 = 0x4,
		FLAG_INDICES_1 = 0x8,
		FLAG_INDICES_2 = 0x10,
		FLAG_INDICES_4 = 0x20,
		FLAG_STRIP = 0x40, // the triangles share edges, instead of being a list
		FLAG_LOCKED = 0x8000,
	};

	static constexpr int VERTEX_SIZE = 24; // position, colour, and texture coordinates
	static constexpr unsigned short ALL = 0xFFFF;

	struct LockBuffer
	{
		TVertexPoolResourceInterface::LockBuffer oVertices;
		TIndexPoolResourceInterface::LockBuffer oIndices;
	};

	// Visual C++ puts overloads into the vtable in reverse order.
	virtual bool Create(unsigned int flags, unsigned short maxVertices, unsigned short maxIndices);
	virtual bool Create(unsigned int flags, const char* name); // the flags are ignored
	virtual bool Lock(LockBuffer* buffer);
	// How many were written; ALL keeps the last number.
	virtual void Unlock(unsigned short numVertices, unsigned short numIndices);
	virtual TVertexPoolResourceInterface* GetVertexPool();
	virtual TIndexPoolResourceInterface* GetIndexPool();
	virtual void SetZBias(int bias) = 0;

	bool Validate() override;
	void Invalidate() override; // also gives the vertices and indices up

	void SetUnknown51(bool set) { m_bUnknown51 = set; }             // nobody looks at it
	unsigned int GetMaxVertices() const { return m_uiMaxVertices; } // our names
	unsigned int GetMaxIndices() const { return m_uiMaxIndices; }

	using TMesh::SetMaterial;
	using TMesh::SetShader;
	using TResource::Create;

protected:
	unsigned int m_uiFlags = 0;
	unsigned short m_uiMaxVertices = 0;
	unsigned short m_uiMaxIndices = 0;
	TCString m_oName;
	TVertexPoolResourceInterface* m_pVertexPool = nullptr;
	TIndexPoolResourceInterface* m_pIndexPool = nullptr;
	bool m_bUnknown50 = false;
	bool m_bUnknown51 = false;
};

JPOG_ASSERT_SIZE(TSysMesh::LockBuffer, 0x30);
JPOG_ASSERT_SIZE(TSysMesh, 0x54);

} // namespace Toshi
