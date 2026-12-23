#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/memory/TFreeList.h"
#include "toshi/render/TIndexPoolResource.h"

#include <cstddef>

struct IDirect3DIndexBuffer8;

// Index buffers in Direct3D 8 (TRenderD3DInterface.dll). A pool has the indices of one mesh; it is a part of a
// block, which is one buffer in video memory (one for each stream). Static pools share blocks and keep a copy of
// their indices, from which the blocks are filled; other pools have a block of their own.
namespace Toshi
{

class TIndexBlockResource;
class TIndexPoolResource;

// Makes the pools and finds blocks for them. Not exported.
class TIndexFactoryResource : public TIndexFactoryResourceInterface
{
	friend class TIndexPoolResource;

public:
	TIndexFactoryResource();
	~TIndexFactoryResource() override;

	TClass& GetClass() const override;
	TIndexPoolResourceInterface* CreatePool(unsigned short count, unsigned int flags) override;

	static TClass m_sClass;

private:
	TIndexBlockResource* CreateBlock(unsigned short maxIndices, unsigned int flags);
	// A block that has room for a static pool, or null.
	TIndexBlockResource* FindBlock(TIndexPoolResource* pool);

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

class TIndexBlockResource : public TResource
{
public:
	// The flags of blocks and pools; our names.
	enum : unsigned int
	{
		FLAG_STATIC = 0x1,  // shared, and rarely changed
		FLAG_DYNAMIC = 0x2, // locking discards the old indices
		FLAG_STREAM = 0x4,  // locking appends until the block is full; pools become dynamic instead
	};

	// What to draw from.
	class HALBuffer
	{
	public:
		unsigned short uiOffset; // of the first index
		IDirect3DIndexBuffer8* pBuffer;
	};

	TIndexBlockResource();
	TIndexBlockResource(const TIndexBlockResource& other);
	~TIndexBlockResource() override;

	static void* TSTDCALL operator new(std::size_t size);
	static void* TSTDCALL operator new(std::size_t size, char* file, int line);
	static void* TSTDCALL operator new(std::size_t size, void* place);
	static void TSTDCALL operator delete(void* memory);
	static TFreeList& TSTDCALL GetFreeList();

	TClass& GetClass() const override;
	bool Create(TIndexFactoryResource* factory, unsigned short maxIndices, unsigned int flags);
	using TResource::Create;
	// Creates the buffers and fills them if the block is static.
	bool Validate() override;
	void Invalidate() override;
	bool OnLostDevice() override;
	bool OnResetDevice() override;

	bool AttachPool(TIndexPoolResource* pool);
	// Returns whether that was the last one; the block is destroyed then.
	bool DetachPool(TIndexPoolResource* pool);
	bool CanFit(TIndexPoolResource* pool);
	void ChildIndexUsedChanged(int change);

	// `count` is only used for streams.
	bool Lock(TIndexPoolResourceInterface::LockBuffer* buffer, unsigned short count);
	void Unlock();
	bool IsLocked();
	bool GetHAL(HALBuffer* buffer);

	TIndexFactoryResource* GetFactory();
	unsigned int GetFlags();
	unsigned short GetMaxIndices() const;
	unsigned int GetIndicesUsed() const;

	TRENDERD3D_DATA static TClass m_sClass;
	// Always 0: the kernel knows nothing of the video memory on PC.
	TRENDERD3D_DATA static int s_iHALMemoryUsage;

protected:
	bool CreateHAL();
	void DestroyHAL();

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TIndexFactoryResource* m_pFactory;
	unsigned int m_uiFlags;
	unsigned short m_uiMaxIndices;
	unsigned int m_uiStreamOffset; // where the next lock of a stream starts
	unsigned int m_uiIndicesUsed;
	unsigned int m_uiLockCount;
	unsigned int m_uiUnknown48;
	HALBuffer m_oHAL;

	static TFreeList ms_oFreelist;
};

JPOG_ASSERT_SIZE(TIndexBlockResource, 0x54);

class TIndexPoolResource : public TIndexPoolResourceInterface
{
	friend class TIndexBlockResource;
	friend class TIndexFactoryResource;

public:
	TIndexPoolResource();
	~TIndexPoolResource() override;

	TClass& GetClass() const override;
	// Finds or creates a block.
	bool Validate() override;
	void Invalidate() override;
	// Fails if it is locked already, which counts as a lock all the same.
	bool Lock(LockBuffer* buffer) override;
	void Unlock(unsigned short count) override;

	bool GetHAL(TIndexBlockResource::HALBuffer* buffer);
	// Our copy of the indices; null while they are locked.
	unsigned short* GetManagedBuffer();
	TIndexBlockResource* GetIndexBlock();
	TIndexFactoryResource* GetFactory();

	TRENDERD3D_DATA static TClass m_sClass;

protected:
	bool Create(TIndexFactoryResourceInterface* factory, unsigned int maxIndices, unsigned int flags) override;
	using TResource::Create;
	void OnDestroy() override;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned short m_uiOffset; // of the first index in the block
	unsigned short* m_pManagedBuffer;
	unsigned int m_uiNumLocks; // since the start
};

JPOG_ASSERT_SIZE(TIndexPoolResource, 0x48);

} // namespace Toshi
