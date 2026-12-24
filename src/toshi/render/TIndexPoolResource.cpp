#include "toshi/render/TIndexPoolResource.h"

#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TIndexFactoryResourceInterface, TResource)
JPOG_DEFINE_ABSTRACT_CLASS(TIndexPoolResourceInterface, TResource)

// --- TIndexFactoryResourceInterface ---

TIndexFactoryResourceInterface::TIndexFactoryResourceInterface() : m_iNumPools(0), m_uiMaxStatic(0), m_uiFlags(0)
{
}

TIndexFactoryResourceInterface::~TIndexFactoryResourceInterface() = default;

bool TIndexFactoryResourceInterface::Create(unsigned short maxStatic, unsigned int flags)
{
	m_uiMaxStatic = maxStatic;
	m_uiFlags = flags;
	return TResource::Create();
}

TIndexPoolResourceInterface* TIndexFactoryResourceInterface::CreatePool(unsigned short, unsigned int)
{
	++m_iNumPools;
	return nullptr;
}

unsigned int TIndexFactoryResourceInterface::GetFlags()
{
	return m_uiFlags;
}

unsigned short TIndexFactoryResourceInterface::GetMaxStaticIndices()
{
	return m_uiMaxStatic;
}

// --- TIndexPoolResourceInterface ---

TIndexPoolResourceInterface::TIndexPoolResourceInterface()
    : m_pFactory(nullptr), m_uiFlags(0), m_uiMaxIndices(0), m_uiNumIndices(0), m_uiLockCount(0)
{
}

TIndexPoolResourceInterface::~TIndexPoolResourceInterface() = default;

bool TIndexPoolResourceInterface::Create(TIndexFactoryResourceInterface* factory, unsigned int maxIndices,
                                         unsigned int flags)
{
	m_pFactory = factory;
	m_uiMaxIndices = static_cast<unsigned short>(maxIndices);
	m_uiFlags = static_cast<unsigned short>(flags);
	return TResource::Create();
}

void TIndexPoolResourceInterface::OnDestroy()
{
	--m_pFactory->m_iNumPools;
	TResource::OnDestroy();
}

TIndexFactoryResourceInterface* TIndexPoolResourceInterface::GetFactory()
{
	return m_pFactory;
}

unsigned int TIndexPoolResourceInterface::GetFlags() const
{
	return m_uiFlags;
}

unsigned int TIndexPoolResourceInterface::GetMaxIndices() const
{
	return m_uiMaxIndices;
}

unsigned int TIndexPoolResourceInterface::GetNumIndices() const
{
	return m_uiNumIndices;
}

bool TIndexPoolResourceInterface::IsLocked() const
{
	return m_uiLockCount != 0;
}

} // namespace Toshi
