#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/memory/TFreeList.h"
#include "toshi/render/TVertexPoolResource.h"

#include <cstddef>

struct IDirect3DVertexBuffer8;

// Vertex buffers in Direct3D 8 (TRenderD3DInterface.dll). A pool has the vertices of one mesh; it is a part of a
// block, which is one buffer in video memory (one for each stream). Static pools share blocks and keep a copy of
// their vertices, from which the blocks are filled; other pools have a block of their own.
namespace Toshi
{

class TVertexBlockResource;
class TVertexPoolResource;

// Makes the pools and finds blocks for them. Not exported.
class TVertexFactoryResource : public TVertexFactoryResourceInterface
{
	friend class TVertexPoolResource;

public:
	TVertexFactoryResource();
	~TVertexFactoryResource() override;

	TClass& GetClass() const override;
	TVertexPoolResourceInterface* CreatePool(unsigned short count, unsigned int flags) override;

	static TClass m_sClass;

private:
	TVertexBlockResource* CreateBlock(unsigned short maxVertices, unsigned int flags);
	// A block that has room for a static pool, or null.
	TVertexBlockResource* FindBlock(TVertexPoolResource* pool);

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

class TVertexBlockResource : public TResource
{
public:
	// The flags of blocks and pools; our names.
	enum : unsigned int
	{
		FLAG_STATIC = 0x1,  // shared, and rarely changed
		FLAG_DYNAMIC = 0x2, // locking discards the old vertices
		FLAG_STREAM = 0x4,  // locking appends until the block is full; pools become dynamic instead
	};

	// What to draw from.
	class HALBuffer
	{
	public:
		unsigned int uiNumStreams;
		unsigned short uiOffset; // of the first vertex
		IDirect3DVertexBuffer8* apStreams[8];
	};

	TVertexBlockResource();
	TVertexBlockResource(const TVertexBlockResource& other);
	~TVertexBlockResource() override;

	static void* TSTDCALL operator new(std::size_t size);
	static void* TSTDCALL operator new(std::size_t size, char* file, int line);
	static void* TSTDCALL operator new(std::size_t size, void* place);
	static void TSTDCALL operator delete(void* memory);
	static TFreeList& TSTDCALL GetFreeList();

	TClass& GetClass() const override;
	bool Create(TVertexFactoryResource* factory, unsigned short maxVertices, unsigned int flags);
	using TResource::Create;
	// Creates the buffers and fills them if the block is static.
	bool Validate() override;
	void Invalidate() override;
	bool OnLostDevice() override;
	bool OnResetDevice() override;

	bool AttachPool(TVertexPoolResource* pool);
	// Returns whether that was the last one; the block is destroyed then.
	bool DetachPool(TVertexPoolResource* pool);
	bool CanFit(TVertexPoolResource* pool);
	void ChildVertexUsedChanged(int change);

	// `count` is only used for streams.
	bool Lock(TVertexPoolResourceInterface::LockBuffer* buffer, unsigned short count);
	void Unlock();
	bool IsLocked();
	bool GetHAL(HALBuffer* buffer);

	TVertexFactoryResource* GetFactory();
	unsigned int GetFlags();
	unsigned short GetMaxVertices() const;
	unsigned int GetVerticesUsed() const;

	TRENDERD3D_DATA static TClass m_sClass;
	// Buffers and bytes in use now, and since the start.
	TRENDERD3D_DATA static int s_iCurrentNumHALCreated;
	TRENDERD3D_DATA static int s_iTotalNumHALCreated;
	TRENDERD3D_DATA static int s_iTotalNumHALDestroyed;
	TRENDERD3D_DATA static int s_iCurrentVertexBufferBytesAllocated;
	TRENDERD3D_DATA static int s_iTotalVertexBufferBytesAllocated;
	// Always 0: the kernel knows nothing of the video memory on PC, and the original doesn't count the rest.
	TRENDERD3D_DATA static int s_iHALMemoryUsage;
	TRENDERD3D_DATA static int s_iWastedVertexBufferBytesAllocated;
	TRENDERD3D_DATA static int s_iCurrentVertexBufferBytesDestroyed;
	TRENDERD3D_DATA static int s_iTotalVertexBufferBytesDestroyed;

protected:
	bool CreateHAL();
	void DestroyHAL();

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TVertexFactoryResource* m_pFactory;
	unsigned int m_uiFlags;
	unsigned short m_uiMaxVertices;
	unsigned int m_uiStreamOffset; // where the next lock of a stream starts
	unsigned int m_uiVerticesUsed;
	unsigned int m_uiLockCount;
	unsigned int m_uiUnknown48;
	HALBuffer m_oHAL;

	static TFreeList ms_oFreelist;
};

JPOG_ASSERT_SIZE(TVertexBlockResource, 0x74);

class TVertexPoolResource : public TVertexPoolResourceInterface
{
	friend class TVertexBlockResource;
	friend class TVertexFactoryResource;

public:
	TVertexPoolResource();
	~TVertexPoolResource() override;

	TClass& GetClass() const override;
	// Finds or creates a block.
	bool Validate() override;
	void Invalidate() override;
	// Fails if it is locked already, which counts as a lock all the same.
	bool Lock(LockBuffer* buffer) override;
	void Unlock(unsigned short count) override;

	bool GetHAL(TVertexBlockResource::HALBuffer* buffer);
	// Our copy of a stream; null while it is locked.
	unsigned char* GetManagedStream(unsigned int stream);
	TVertexBlockResource* GetVertexBlock();
	TVertexFactoryResource* GetFactory();

	TRENDERD3D_DATA static TClass m_sClass;

protected:
	bool Create(TVertexFactoryResourceInterface* factory, unsigned int maxVertices, unsigned int flags) override;
	using TResource::Create;
	void OnDestroy() override;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned short m_uiOffset; // of the first vertex in the block
	void* m_apManagedStreams[8];
	unsigned int m_uiNumLocks; // since the start
};

JPOG_ASSERT_SIZE(TVertexPoolResource, 0x64);

} // namespace Toshi
