#include "toshi/renderd3d/TVertexBlockResource.h"

#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/DefineClass.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

#include <algorithm>
#include <cstring>

namespace Toshi
{

namespace
{

constexpr unsigned int KIND =
    TVertexBlockResource::FLAG_STATIC | TVertexBlockResource::FLAG_DYNAMIC | TVertexBlockResource::FLAG_STREAM;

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
	TVertexBlockResource* pBlock;
	TVertexPoolResource* pPool;
};

bool TSTDCALL FindBlockWithRoom(TResource* resource, void* data)
{
	auto* find = static_cast<FindData*>(data);
	if (!resource->GetClass().IsExactly(TVertexBlockResource::m_sClass))
		return true;
	auto* block = static_cast<TVertexBlockResource*>(resource);
	if (!block->CanFit(find->pPool) || block->IsDying())
		return true;
	find->pBlock = block;
	return false;
}

} // namespace

JPOG_DEFINE_CLASS(TVertexFactoryResource, TVertexFactoryResourceInterface)
JPOG_DEFINE_CLASS(TVertexBlockResource, TResource)
JPOG_DEFINE_CLASS(TVertexPoolResource, TVertexPoolResourceInterface)

TFreeList TVertexBlockResource::ms_oFreelist(sizeof(TVertexBlockResource), 0, 8,
                                             const_cast<char*>("TVertexBlockResource"));
int TVertexBlockResource::s_iCurrentNumHALCreated = 0;
int TVertexBlockResource::s_iTotalNumHALCreated = 0;
int TVertexBlockResource::s_iTotalNumHALDestroyed = 0;
int TVertexBlockResource::s_iCurrentVertexBufferBytesAllocated = 0;
int TVertexBlockResource::s_iTotalVertexBufferBytesAllocated = 0;
int TVertexBlockResource::s_iHALMemoryUsage = 0;
int TVertexBlockResource::s_iWastedVertexBufferBytesAllocated = 0;
int TVertexBlockResource::s_iCurrentVertexBufferBytesDestroyed = 0;
int TVertexBlockResource::s_iTotalVertexBufferBytesDestroyed = 0;

// --- TVertexFactoryResource ---

TVertexFactoryResource::TVertexFactoryResource() = default;

TVertexFactoryResource::~TVertexFactoryResource() = default;

TVertexPoolResourceInterface* TVertexFactoryResource::CreatePool(unsigned short count, unsigned int flags)
{
	auto* pool =
	    static_cast<TVertexPoolResource*>(GetRenderer()->CreateResource(&TVertexPoolResource::m_sClass, nullptr, this));
	pool->Create(this, count, flags);
	TVertexFactoryResourceInterface::CreatePool(count, flags);
	return pool;
}

TVertexBlockResource* TVertexFactoryResource::CreateBlock(unsigned short maxVertices, unsigned int flags)
{
	auto* block = static_cast<TVertexBlockResource*>(
	    GetRenderer()->CreateResource(&TVertexBlockResource::m_sClass, nullptr, this));
	block->Create(this, maxVertices, flags);
	return block;
}

TVertexBlockResource* TVertexFactoryResource::FindBlock(TVertexPoolResource* pool)
{
	if ((pool->GetFlags() & TVertexBlockResource::FLAG_DYNAMIC) != 0)
		return nullptr;
	FindData data = {nullptr, pool};
	RecurseSimple(FindBlockWithRoom, this, &data);
	return data.pBlock;
}

// --- TVertexBlockResource ---

TVertexBlockResource::TVertexBlockResource()
    : m_pFactory(nullptr), m_uiFlags(0), m_uiMaxVertices(0), m_uiStreamOffset(0), m_uiVerticesUsed(0), m_uiLockCount(0),
      m_uiUnknown48(0), m_oHAL()
{
}

TVertexBlockResource::TVertexBlockResource(const TVertexBlockResource& other) = default;

TVertexBlockResource::~TVertexBlockResource() = default;

void* TSTDCALL TVertexBlockResource::operator new(std::size_t size)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* TSTDCALL TVertexBlockResource::operator new(std::size_t size, char*, int)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* TSTDCALL TVertexBlockResource::operator new(std::size_t, void* place)
{
	return place;
}

void TSTDCALL TVertexBlockResource::operator delete(void* memory)
{
	ms_oFreelist.Delete(memory);
}

TFreeList& TSTDCALL TVertexBlockResource::GetFreeList()
{
	return ms_oFreelist;
}

bool TVertexBlockResource::Create(TVertexFactoryResource* factory, unsigned short maxVertices, unsigned int flags)
{
	m_pFactory = factory;
	m_uiMaxVertices = maxVertices;
	m_uiFlags = flags;
	return TResource::Create();
}

namespace
{

struct FillData
{
	TVertexPoolResourceInterface::LockBuffer oBuffer;
	unsigned int uiMaxVertices;
};

} // namespace

bool TVertexBlockResource::Validate()
{
	// Puts a static pool after the ones before it.
	const RecurseCallback copyPool = [](TResource* resource, void* fillData)
	{
		if (!resource->GetClass().IsExactly(TVertexPoolResource::m_sClass))
			return true;
		auto* pool = static_cast<TVertexPoolResource*>(resource);
		if ((pool->GetFlags() & FLAG_STATIC) == 0)
			return true;
		auto* data = static_cast<FillData*>(fillData);
		const unsigned int count = pool->GetNumVertices();
		// Pools that grew after they got their block; the original writes past the end then.
		if (data->oBuffer.uiOffset + count > data->uiMaxVertices)
			return true;
		pool->m_uiOffset = static_cast<unsigned short>(data->oBuffer.uiOffset);
		data->oBuffer.uiOffset += count;
		const TVertexFactoryFormat* format = pool->GetFactory()->GetVertexFormat();
		for (unsigned int i = 0; i < format->m_uiNumStreams; ++i)
		{
			const std::size_t size = format->m_aStreams[i].uiVertexSize;
			const unsigned char* source = pool->GetManagedStream(i);
			if (source != nullptr) // not locked; the original copies from null then
				std::memcpy(static_cast<unsigned char*>(data->oBuffer.apStreams[i]) + pool->m_uiOffset * size, source,
				            count * size);
		}
		return true;
	};

	if (IsValid())
		return true;
	if (!CreateHAL())
		return false;
	if ((m_uiFlags & FLAG_STATIC) != 0)
	{
		FillData data = {{}, m_uiMaxVertices};
		if (Lock(&data.oBuffer, 0))
		{
			RecurseSimple(copyPool, this, &data);
			Unlock();
		}
	}
	return TResource::Validate();
}

void TVertexBlockResource::Invalidate()
{
	if (!IsValid())
		return;
	DestroyHAL();
	TResource::Invalidate();
}

bool TVertexBlockResource::OnLostDevice()
{
	if ((m_uiFlags & FLAG_STATIC) == 0) // Direct3D keeps the static ones
		Invalidate();
	return true;
}

bool TVertexBlockResource::OnResetDevice()
{
	if ((m_uiFlags & FLAG_STATIC) == 0)
		Validate();
	return true;
}

bool TVertexBlockResource::AttachPool(TVertexPoolResource* pool)
{
	m_uiVerticesUsed += pool->GetNumVertices();
	pool->SetParent(this);
	if ((m_uiFlags & FLAG_STATIC) != 0)
		Invalidate();
	return true;
}

bool TVertexBlockResource::DetachPool(TVertexPoolResource* pool)
{
	pool->SetParent(Parent());
	m_uiVerticesUsed -= pool->GetNumVertices();
	if (m_uiVerticesUsed != 0 || Child() != nullptr)
		return false;
	GetRenderer()->DestroyResource(this);
	return true;
}

bool TVertexBlockResource::CanFit(TVertexPoolResource* pool)
{
	if ((m_uiFlags & FLAG_STATIC) != 0)
		return (pool->GetFlags() & FLAG_STATIC) != 0 && m_uiVerticesUsed + pool->GetNumVertices() <= m_uiMaxVertices;
	return false;
}

void TVertexBlockResource::ChildVertexUsedChanged(int change)
{
	m_uiVerticesUsed += static_cast<unsigned int>(change);
}

bool TVertexBlockResource::Lock(TVertexPoolResourceInterface::LockBuffer* buffer, unsigned short count)
{
	const TVertexFactoryFormat* format = m_pFactory->GetVertexFormat();
	buffer->uiNumStreams = format->m_uiNumStreams;
	DWORD flags = D3DLOCK_NOSYSLOCK;
	if ((m_uiFlags & KIND) == FLAG_STREAM)
	{
		Validate();
		if (m_uiStreamOffset + count > m_uiMaxVertices)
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
	for (unsigned int i = 0; i < buffer->uiNumStreams; ++i)
	{
		// The original multiplies the size by that of every stream before, too.
		const unsigned int size = format->m_aStreams[i].uiVertexSize;
		const HRESULT result = m_oHAL.apStreams[i]->Lock(buffer->uiOffset * size, count * size,
		                                                 reinterpret_cast<BYTE**>(&buffer->apStreams[i]), flags);
		TRenderD3DInterface::TD3DAssert(result, "Couldn't lock stream vertex buffer");
	}
	++m_uiLockCount;
	return true;
}

void TVertexBlockResource::Unlock()
{
	if (m_uiLockCount == 0)
		return;
	for (unsigned int i = 0; i < m_pFactory->GetVertexFormat()->m_uiNumStreams; ++i)
		TRenderD3DInterface::TD3DAssert(m_oHAL.apStreams[i]->Unlock(), "Couldn't unlock stream vertex buffer");
	--m_uiLockCount;
}

bool TVertexBlockResource::IsLocked()
{
	return m_uiLockCount != 0;
}

bool TVertexBlockResource::GetHAL(HALBuffer* buffer)
{
	if (!Validate())
		return false;
	*buffer = m_oHAL;
	return true;
}

TVertexFactoryResource* TVertexBlockResource::GetFactory()
{
	return m_pFactory;
}

unsigned int TVertexBlockResource::GetFlags()
{
	return m_uiFlags;
}

unsigned short TVertexBlockResource::GetMaxVertices() const
{
	return m_uiMaxVertices;
}

unsigned int TVertexBlockResource::GetVerticesUsed() const
{
	return m_uiVerticesUsed;
}

bool TVertexBlockResource::CreateHAL()
{
	DestroyHAL();
	const bool isStatic = (m_uiFlags & FLAG_STATIC) != 0;
	const D3DPOOL pool = isStatic ? D3DPOOL_MANAGED : D3DPOOL_DEFAULT;
	if (!isStatic)
		m_uiStreamOffset = 0;
	const TVertexFactoryFormat* format = m_pFactory->GetVertexFormat();
	auto* renderer = static_cast<TRenderD3DInterface*>(GetRenderer());
	m_oHAL.uiNumStreams = format->m_uiNumStreams;
	for (unsigned int i = 0; i < m_oHAL.uiNumStreams; ++i)
	{
		const unsigned int size = format->m_aStreams[i].uiVertexSize * m_uiMaxVertices;
		const HRESULT result = renderer->GetD3DDevice()->CreateVertexBuffer(size, GetUsage(renderer, isStatic), 0, pool,
		                                                                    &m_oHAL.apStreams[i]);
		TRenderD3DInterface::TD3DAssert(result, "Unable to create a new vertex buffer");
		if (FAILED(result))
			return false;
		++s_iCurrentNumHALCreated;
		++s_iTotalNumHALCreated;
		s_iCurrentVertexBufferBytesAllocated += static_cast<int>(size);
		s_iTotalVertexBufferBytesAllocated += static_cast<int>(size);
	}
	return true;
}

void TVertexBlockResource::DestroyHAL()
{
	for (unsigned int i = 0; i < m_oHAL.uiNumStreams; ++i)
	{
		if (m_oHAL.apStreams[i] == nullptr)
			continue;
		m_oHAL.apStreams[i]->Release();
		m_oHAL.apStreams[i] = nullptr;
		--s_iCurrentNumHALCreated;
		++s_iTotalNumHALDestroyed;
		s_iCurrentVertexBufferBytesAllocated -=
		    static_cast<int>(m_pFactory->GetVertexFormat()->m_aStreams[i].uiVertexSize * m_uiMaxVertices);
	}
	m_oHAL.uiNumStreams = 0;
}

// --- TVertexPoolResource ---

TVertexPoolResource::TVertexPoolResource() : m_uiOffset(0), m_apManagedStreams(), m_uiNumLocks(0)
{
}

TVertexPoolResource::~TVertexPoolResource() = default;

bool TVertexPoolResource::Create(TVertexFactoryResourceInterface* factory, unsigned int maxVertices, unsigned int flags)
{
	if ((flags & TVertexBlockResource::FLAG_STREAM) != 0)
		flags = (flags & ~TVertexBlockResource::FLAG_STREAM) | TVertexBlockResource::FLAG_DYNAMIC;
	if (!TVertexPoolResourceInterface::Create(factory, maxVertices, flags))
		return false;
	if ((GetFlags() & TVertexBlockResource::FLAG_STATIC) != 0)
	{
		const TVertexFactoryFormat* format = GetFactory()->GetVertexFormat();
		for (unsigned int i = 0; i < format->m_uiNumStreams; ++i)
			m_apManagedStreams[i] =
			    tmalloc(static_cast<int>(format->m_aStreams[i].uiVertexSize * maxVertices), nullptr, -1);
	}
	return true;
}

void TVertexPoolResource::OnDestroy()
{
	for (void*& stream : m_apManagedStreams)
	{
		if (stream != nullptr)
			tfree(stream);
		stream = nullptr;
	}
	TVertexPoolResourceInterface::OnDestroy();
}

bool TVertexPoolResource::Validate()
{
	if (IsValid())
		return true;
	TVertexBlockResource* block = GetFactory()->FindBlock(this);
	if (block == nullptr)
	{
		const unsigned int kind = GetFlags() & KIND;
		const bool isStatic = kind == TVertexBlockResource::FLAG_STATIC;
		const unsigned int maxVertices = isStatic ? GetFactory()->GetMaxStaticVertices() : GetMaxVertices();
		block = GetFactory()->CreateBlock(static_cast<unsigned short>(maxVertices), kind);
		if (block == nullptr)
			return false;
	}
	block->AttachPool(this);
	return TResource::Validate();
}

void TVertexPoolResource::Invalidate()
{
	if (!IsValid())
		return;
	GetVertexBlock()->DetachPool(this);
	TResource::Invalidate();
}

bool TVertexPoolResource::Lock(LockBuffer* buffer)
{
	++m_uiNumLocks;
	if (m_uiLockCount++ != 0)
		return false;
	if ((GetFlags() & KIND) == TVertexBlockResource::FLAG_STATIC)
	{
		const unsigned int numStreams = GetFactory()->GetVertexFormat()->m_uiNumStreams;
		buffer->uiNumStreams = numStreams;
		std::copy_n(m_apManagedStreams, numStreams, buffer->apStreams);
		return true;
	}
	Validate();
	if (!GetVertexBlock()->Lock(buffer, static_cast<unsigned short>(GetMaxVertices())))
		return false;
	m_uiOffset = static_cast<unsigned short>(buffer->uiOffset);
	return true;
}

void TVertexPoolResource::Unlock(unsigned short count)
{
	if (m_uiLockCount == 0 || --m_uiLockCount != 0)
		return;
	const int change = count - m_uiNumVertices;
	if (change != 0 && Parent() != nullptr && Parent()->IsA(TVertexBlockResource::m_sClass))
		static_cast<TVertexBlockResource*>(Parent())->ChildVertexUsedChanged(change);
	m_uiNumVertices = count;
	if ((GetFlags() & (TVertexBlockResource::FLAG_DYNAMIC | TVertexBlockResource::FLAG_STREAM)) != 0)
		GetVertexBlock()->Unlock();
	else if ((GetFlags() & TVertexBlockResource::FLAG_STATIC) != 0)
		Validate();
}

bool TVertexPoolResource::GetHAL(TVertexBlockResource::HALBuffer* buffer)
{
	if (!Validate() || !GetVertexBlock()->GetHAL(buffer))
		return false;
	buffer->uiOffset = m_uiOffset;
	return true;
}

unsigned char* TVertexPoolResource::GetManagedStream(unsigned int stream)
{
	if (IsLocked() || stream >= GetFactory()->GetVertexFormat()->m_uiNumStreams)
		return nullptr;
	return static_cast<unsigned char*>(m_apManagedStreams[stream]);
}

TVertexBlockResource* TVertexPoolResource::GetVertexBlock()
{
	TResource* parent = Parent();
	if (parent == nullptr ||
	    !parent->GetClass().IsExactly(TVertexBlockResource::m_sClass)) // the original wants a parent
		return nullptr;
	return static_cast<TVertexBlockResource*>(parent);
}

TVertexFactoryResource* TVertexPoolResource::GetFactory()
{
	return static_cast<TVertexFactoryResource*>(TVertexPoolResourceInterface::GetFactory());
}

} // namespace Toshi
