#include "toshi/render/TVertexPoolResource.h"

#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TVertexFactoryResourceInterface, TResource)
JPOG_DEFINE_ABSTRACT_CLASS(TVertexPoolResourceInterface, TResource)

// --- TVertexFactoryResourceInterface ---

TVertexFactoryResourceInterface::TVertexFactoryResourceInterface()
    : m_iNumPools(0), m_oFormat(), m_uiMaxStatic(0), m_uiFlags(0)
{
}

TVertexFactoryResourceInterface::~TVertexFactoryResourceInterface() = default;

bool TVertexFactoryResourceInterface::Create(TVertexFactoryFormat* format, unsigned short maxStatic, unsigned int flags)
{
	m_oFormat = *format;
	m_uiMaxStatic = maxStatic;
	m_uiFlags = flags;
	return TResource::Create();
}

TVertexPoolResourceInterface* TVertexFactoryResourceInterface::CreatePool(unsigned short, unsigned int)
{
	++m_iNumPools;
	return nullptr;
}

unsigned int TVertexFactoryResourceInterface::GetFlags()
{
	return m_uiFlags;
}

unsigned short TVertexFactoryResourceInterface::GetMaxStaticVertices()
{
	return m_uiMaxStatic;
}

TVertexFactoryFormat* TVertexFactoryResourceInterface::GetVertexFormat()
{
	return &m_oFormat;
}

// --- TVertexPoolResourceInterface ---

TVertexPoolResourceInterface::TVertexPoolResourceInterface()
    : m_pFactory(nullptr), m_uiFlags(0), m_uiMaxVertices(0), m_uiNumVertices(0), m_uiLockCount(0)
{
}

TVertexPoolResourceInterface::~TVertexPoolResourceInterface() = default;

bool TVertexPoolResourceInterface::Create(TVertexFactoryResourceInterface* factory, unsigned int maxVertices,
                                          unsigned int flags)
{
	m_pFactory = factory;
	m_uiMaxVertices = static_cast<unsigned short>(maxVertices);
	m_uiFlags = static_cast<unsigned short>(flags);
	return TResource::Create();
}

void TVertexPoolResourceInterface::OnDestroy()
{
	--m_pFactory->m_iNumPools;
	TResource::OnDestroy();
}

TVertexFactoryResourceInterface* TVertexPoolResourceInterface::GetFactory()
{
	return m_pFactory;
}

unsigned int TVertexPoolResourceInterface::GetFlags() const
{
	return m_uiFlags;
}

unsigned int TVertexPoolResourceInterface::GetMaxVertices() const
{
	return m_uiMaxVertices;
}

unsigned int TVertexPoolResourceInterface::GetNumVertices() const
{
	return m_uiNumVertices;
}

bool TVertexPoolResourceInterface::IsLocked() const
{
	return m_uiLockCount != 0;
}

} // namespace Toshi
