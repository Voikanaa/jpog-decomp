#include "toshi/renderd3d/TIndexBlockResource.h"

#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/DefineClass.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

#include <algorithm>

namespace Toshi
{

namespace
{

constexpr unsigned int KIND =
    TIndexBlockResource::FLAG_STATIC | TIndexBlockResource::FLAG_DYNAMIC | TIndexBlockResource::FLAG_STREAM;

DWORD GetUsage(TRenderInterface* renderer, bool isStatic)
{
	DWORD usage = D3DUSAGE_WRITEONLY;
	if (!isStatic)
		usage |= D3DUSAGE_DYNAMIC;
	if (!renderer->GetCurrentDevice()->SupportsHardwareTransfomations())
		usage |= D3DUSAGE_SOFTWAREPROCESSING;
	return usage;
}

struct FindData
{
	TIndexBlockResource* pBlock;
	TIndexPoolResource* pPool;
};

bool TSTDCALL FindBlockWithRoom(TResource* resource, void* data)
{
	auto* find = static_cast<FindData*>(data);
	if (!resource->GetClass().IsExactly(TIndexBlockResource::m_sClass))
		return true;
	auto* block = static_cast<TIndexBlockResource*>(resource);
	if (!block->CanFit(find->pPool) || block->IsDying())
		return true;
	find->pBlock = block;
	return false;
}

} // namespace

JPOG_DEFINE_CLASS(TIndexFactoryResource, TIndexFactoryResourceInterface)
JPOG_DEFINE_CLASS(TIndexBlockResource, TResource)
JPOG_DEFINE_CLASS(TIndexPoolResource, TIndexPoolResourceInterface)

TFreeList TIndexBlockResource::ms_oFreelist(sizeof(TIndexBlockResource), 0, 8,
                                            const_cast<char*>("TIndexBlockResource"));
int TIndexBlockResource::s_iHALMemoryUsage = 0;

// --- TIndexFactoryResource ---

TIndexFactoryResource::TIndexFactoryResource() = default;

TIndexFactoryResource::~TIndexFactoryResource() = default;

TIndexPoolResourceInterface* TIndexFactoryResource::CreatePool(unsigned short count, unsigned int flags)
{
	auto* pool =
	    static_cast<TIndexPoolResource*>(GetRenderer()->CreateResource(&TIndexPoolResource::m_sClass, nullptr, this));
	pool->Create(this, count, flags);
	TIndexFactoryResourceInterface::CreatePool(count, flags);
	return pool;
}

TIndexBlockResource* TIndexFactoryResource::CreateBlock(unsigned short maxIndices, unsigned int flags)
{
	auto* block =
	    static_cast<TIndexBlockResource*>(GetRenderer()->CreateResource(&TIndexBlockResource::m_sClass, nullptr, this));
	block->Create(this, maxIndices, flags);
	return block;
}

TIndexBlockResource* TIndexFactoryResource::FindBlock(TIndexPoolResource* pool)
{
	if ((pool->GetFlags() & TIndexBlockResource::FLAG_DYNAMIC) != 0)
		return nullptr;
	FindData data = {nullptr, pool};
	RecurseSimple(FindBlockWithRoom, this, &data);
	return data.pBlock;
}

// --- TIndexBlockResource ---

TIndexBlockResource::TIndexBlockResource()
    : m_pFactory(nullptr), m_uiFlags(0), m_uiMaxIndices(0), m_uiStreamOffset(0), m_uiIndicesUsed(0), m_uiLockCount(0),
      m_uiUnknown48(0), m_oHAL()
{
}

TIndexBlockResource::TIndexBlockResource(const TIndexBlockResource& other) = default;

TIndexBlockResource::~TIndexBlockResource() = default;

void* TSTDCALL TIndexBlockResource::operator new(std::size_t size)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* TSTDCALL TIndexBlockResource::operator new(std::size_t size, char*, int)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* TSTDCALL TIndexBlockResource::operator new(std::size_t, void* place)
{
	return place;
}

void TSTDCALL TIndexBlockResource::operator delete(void* memory)
{
	ms_oFreelist.Delete(memory);
}

TFreeList& TSTDCALL TIndexBlockResource::GetFreeList()
{
	return ms_oFreelist;
}

bool TIndexBlockResource::Create(TIndexFactoryResource* factory, unsigned short maxIndices, unsigned int flags)
{
	m_pFactory = factory;
	m_uiMaxIndices = maxIndices;
	m_uiFlags = flags;
	return TResource::Create();
}

namespace
{

struct FillData
{
	TIndexPoolResourceInterface::LockBuffer oBuffer;
	unsigned int uiMaxIndices;
};

} // namespace

bool TIndexBlockResource::Validate()
{
	// Puts a static pool after the ones before it.
	const RecurseCallback copyPool = [](TResource* resource, void* fillData)
	{
		if (!resource->GetClass().IsExactly(TIndexPoolResource::m_sClass))
			return true;
		auto* pool = static_cast<TIndexPoolResource*>(resource);
		if ((pool->GetFlags() & FLAG_STATIC) == 0)
			return true;
		auto* data = static_cast<FillData*>(fillData);
		const unsigned int count = pool->GetNumIndices();
		// Pools that grew after they got their block; the original writes past the end then.
		if (data->oBuffer.uiOffset + count > data->uiMaxIndices)
			return true;
		pool->m_uiOffset = static_cast<unsigned short>(data->oBuffer.uiOffset);
		data->oBuffer.uiOffset += count;
		const unsigned short* source = pool->GetManagedBuffer();
		if (source != nullptr) // not locked; the original copies from null then
			std::copy_n(source, count, data->oBuffer.pIndices + pool->m_uiOffset);
		return true;
	};

	if (IsValid())
		return true;
	if (!CreateHAL())
		return false;
	if ((m_uiFlags & FLAG_STATIC) != 0)
	{
		FillData data = {{}, m_uiMaxIndices};
		if (Lock(&data.oBuffer, 0))
		{
			RecurseSimple(copyPool, this, &data);
			Unlock();
		}
	}
	return TResource::Validate();
}

void TIndexBlockResource::Invalidate()
{
	if (!IsValid())
		return;
	DestroyHAL();
	TResource::Invalidate();
}

bool TIndexBlockResource::OnLostDevice()
{
	if ((m_uiFlags & FLAG_STATIC) == 0) // Direct3D keeps the static ones
		Invalidate();
	return true;
}

bool TIndexBlockResource::OnResetDevice()
{
	if ((m_uiFlags & FLAG_STATIC) == 0)
		Validate();
	return true;
}

bool TIndexBlockResource::AttachPool(TIndexPoolResource* pool)
{
	m_uiIndicesUsed += pool->GetNumIndices();
	pool->SetParent(this);
	if ((m_uiFlags & FLAG_STATIC) != 0)
		Invalidate();
	return true;
}

bool TIndexBlockResource::DetachPool(TIndexPoolResource* pool)
{
	pool->SetParent(Parent());
	m_uiIndicesUsed -= pool->GetNumIndices();
	if (m_uiIndicesUsed != 0 || Child() != nullptr)
		return false;
	GetRenderer()->DestroyResource(this);
	return true;
}

bool TIndexBlockResource::CanFit(TIndexPoolResource* pool)
{
	if ((m_uiFlags & FLAG_STATIC) != 0)
		return (pool->GetFlags() & FLAG_STATIC) != 0 &&
		       m_uiIndicesUsed + pool->GetNumIndices() < m_uiMaxIndices; // so a block is never quite full
	return (m_uiFlags & FLAG_STREAM) != 0 && (pool->GetFlags() & FLAG_STREAM) != 0;
}

void TIndexBlockResource::ChildIndexUsedChanged(int change)
{
	m_uiIndicesUsed += static_cast<unsigned int>(change);
}

bool TIndexBlockResource::Lock(TIndexPoolResourceInterface::LockBuffer* buffer, unsigned short count)
{
	DWORD flags = D3DLOCK_NOSYSLOCK;
	if ((m_uiFlags & KIND) == FLAG_STREAM)
	{
		Validate();
		if (m_uiStreamOffset + count > m_uiMaxIndices)
		{
			flags |= D3DLOCK_DISCARD;
			m_uiStreamOffset = 0;
		}
		else
		{
			flags |= D3DLOCK_NOOVERWRITE;
		}
		buffer->uiOffset = m_uiStreamOffset;
		m_uiStreamOffset += count;
	}
	else
	{
		if ((m_uiFlags & KIND) == FLAG_DYNAMIC)
		{
			Validate();
			flags |= D3DLOCK_DISCARD;
		}
		buffer->uiOffset = 0;
		count = 0; // all of it
	}
	const HRESULT result =
	    m_oHAL.pBuffer->Lock(buffer->uiOffset * 2, count * 2u, reinterpret_cast<BYTE**>(&buffer->pIndices), flags);
	TRenderD3DInterface::TD3DAssert(result, "Couldn't lock stream index buffer");
	++m_uiLockCount;
	return true;
}

void TIndexBlockResource::Unlock()
{
	if (m_uiLockCount == 0)
		return;
	TRenderD3DInterface::TD3DAssert(m_oHAL.pBuffer->Unlock(), "Couldn't unlock stream index buffer");
	--m_uiLockCount;
}

bool TIndexBlockResource::IsLocked()
{
	return m_uiLockCount != 0;
}

bool TIndexBlockResource::GetHAL(HALBuffer* buffer)
{
	if (!Validate())
		return false;
	*buffer = m_oHAL;
	return true;
}

TIndexFactoryResource* TIndexBlockResource::GetFactory()
{
	return m_pFactory;
}

unsigned int TIndexBlockResource::GetFlags()
{
	return m_uiFlags;
}

unsigned short TIndexBlockResource::GetMaxIndices() const
{
	return m_uiMaxIndices;
}

unsigned int TIndexBlockResource::GetIndicesUsed() const
{
	return m_uiIndicesUsed;
}

bool TIndexBlockResource::CreateHAL()
{
	DestroyHAL();
	const bool isStatic = (m_uiFlags & FLAG_STATIC) != 0;
	const D3DPOOL pool = isStatic ? D3DPOOL_MANAGED : D3DPOOL_DEFAULT;
	if (!isStatic)
		m_uiStreamOffset = 0;
	auto* renderer = static_cast<TRenderD3DInterface*>(GetRenderer());
	const HRESULT result = renderer->GetD3DDevice()->CreateIndexBuffer(
	    m_uiMaxIndices * 2u, GetUsage(renderer, isStatic), D3DFMT_INDEX16, pool, &m_oHAL.pBuffer);
	TRenderD3DInterface::TD3DAssert(result, "Unable to create a new index buffer");
	return SUCCEEDED(result);
}

void TIndexBlockResource::DestroyHAL()
{
	if (m_oHAL.pBuffer != nullptr)
		m_oHAL.pBuffer->Release();
	m_oHAL.pBuffer = nullptr;
}

// --- TIndexPoolResource ---

TIndexPoolResource::TIndexPoolResource() : m_uiOffset(0), m_pManagedBuffer(nullptr), m_uiNumLocks(0)
{
}

TIndexPoolResource::~TIndexPoolResource() = default;

bool TIndexPoolResource::Create(TIndexFactoryResourceInterface* factory, unsigned int maxIndices, unsigned int flags)
{
	if ((flags & TIndexBlockResource::FLAG_STREAM) != 0)
		flags = (flags & ~TIndexBlockResource::FLAG_STREAM) | TIndexBlockResource::FLAG_DYNAMIC;
	if (!TIndexPoolResourceInterface::Create(factory, maxIndices, flags))
		return false;
	if ((GetFlags() & TIndexBlockResource::FLAG_STATIC) != 0)
		m_pManagedBuffer = static_cast<unsigned short*>(tmalloc(static_cast<int>(maxIndices * 2), nullptr, -1));
	return true;
}

void TIndexPoolResource::OnDestroy()
{
	if (m_pManagedBuffer != nullptr)
		tfree(m_pManagedBuffer);
	m_pManagedBuffer = nullptr;
	TIndexPoolResourceInterface::OnDestroy();
}

bool TIndexPoolResource::Validate()
{
	if (IsValid())
		return true;
	TIndexBlockResource* block = GetFactory()->FindBlock(this);
	if (block == nullptr)
	{
		const unsigned int kind = GetFlags() & KIND;
		const bool isStatic = kind == TIndexBlockResource::FLAG_STATIC;
		const unsigned int maxIndices = isStatic ? GetFactory()->GetMaxStaticIndices() : GetMaxIndices();
		block = GetFactory()->CreateBlock(static_cast<unsigned short>(maxIndices), kind);
		if (block == nullptr)
			return false;
	}
	block->AttachPool(this);
	return TResource::Validate();
}

void TIndexPoolResource::Invalidate()
{
	if (!IsValid())
		return;
	GetIndexBlock()->DetachPool(this);
	TResource::Invalidate();
}

bool TIndexPoolResource::Lock(LockBuffer* buffer)
{
	++m_uiNumLocks;
	if (m_uiLockCount++ != 0)
		return false;
	if ((GetFlags() & KIND) == TIndexBlockResource::FLAG_STATIC)
	{
		buffer->pIndices = m_pManagedBuffer;
		return true;
	}
	Validate();
	if (!GetIndexBlock()->Lock(buffer, static_cast<unsigned short>(GetMaxIndices())))
		return false;
	m_uiOffset = static_cast<unsigned short>(buffer->uiOffset);
	return true;
}

void TIndexPoolResource::Unlock(unsigned short count)
{
	if (m_uiLockCount == 0 || --m_uiLockCount != 0)
		return;
	const int change = count - m_uiNumIndices;
	if (change != 0 && Parent() != nullptr && Parent()->IsA(TIndexBlockResource::m_sClass))
		static_cast<TIndexBlockResource*>(Parent())->ChildIndexUsedChanged(change);
	m_uiNumIndices = count;
	if ((GetFlags() & (TIndexBlockResource::FLAG_DYNAMIC | TIndexBlockResource::FLAG_STREAM)) != 0)
		GetIndexBlock()->Unlock();
	else if ((GetFlags() & TIndexBlockResource::FLAG_STATIC) != 0)
		Validate();
}

bool TIndexPoolResource::GetHAL(TIndexBlockResource::HALBuffer* buffer)
{
	if (!Validate() || !GetIndexBlock()->GetHAL(buffer))
		return false;
	buffer->uiOffset = m_uiOffset;
	return true;
}

unsigned short* TIndexPoolResource::GetManagedBuffer()
{
	return IsLocked() ? nullptr : m_pManagedBuffer;
}

TIndexBlockResource* TIndexPoolResource::GetIndexBlock()
{
	TResource* parent = Parent();
	if (parent == nullptr ||
	    !parent->GetClass().IsExactly(TIndexBlockResource::m_sClass)) // the original wants a parent
		return nullptr;
	return static_cast<TIndexBlockResource*>(parent);
}

TIndexFactoryResource* TIndexPoolResource::GetFactory()
{
	return static_cast<TIndexFactoryResource*>(TIndexPoolResourceInterface::GetFactory());
}

} // namespace Toshi
