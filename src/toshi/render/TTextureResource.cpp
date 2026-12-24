#include "toshi/render/TTextureResource.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderInterface.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TTextureFactory, TResource)
JPOG_DEFINE_ABSTRACT_CLASS(TTextureResource, TResource)

int TTextureFactory::s_iHALMemoryUsage = 0;

// --- TTextureFactory::NameEntry ----------------------------------------------------------------

TTextureFactory::NameEntry::NameEntry(const char* name, TTextureResource* texture) : m_szName(), m_pTexture(texture)
{
	if (TSystem::StringLength(name) < static_cast<int>(sizeof(m_szName)))
		TSystem::StringCopy(m_szName, name, sizeof(m_szName));
}

TTextureFactory::NameEntry::~NameEntry() = default;
TTextureFactory::NameEntry& TTextureFactory::NameEntry::operator=(const NameEntry& other) = default;

const char* TTextureFactory::NameEntry::GetName() const
{
	return m_szName;
}

TTextureResource* TTextureFactory::NameEntry::GetTexture()
{
	return m_pTexture;
}

// --- TTextureFactory ---------------------------------------------------------------------------

TTextureFactory::TTextureFactory() = default;
TTextureFactory::~TTextureFactory() = default;

TTextureFactory* TTextureFactory::CreateHAL(TRenderInterface* renderer, const char* name, TResource* parent)
{
	return static_cast<TTextureFactory*>(
	    renderer->CreateResource(TClass::Find("TTextureFactoryHAL", nullptr), name, parent));
}

void TTextureFactory::Dump()
{
	TCString().Format("Texture Factory [%s] Dump:\n>\n", GetName()).Print();
	int count = 0;
	for (TNodeList<NameEntry>& entries : m_aEntries)
	{
		for (NameEntry* entry = entries.Begin(); entry != entries.End(); entry = entry->Next())
		{
			const int height = entry->GetTexture()->GetHeight();
			const int width = entry->GetTexture()->GetWidth();
			TCString().Format("[%d] Texture [%s]: W=%d , H=%d\n", count, entry->GetName(), width, height).Print();
			++count;
		}
	}
	TCString().Format("There are %d registered textures\n", count).Print();
	TCString().Format("<\n").Print();
}

TTextureResource* TTextureFactory::FindTexture(const char* name)
{
	const TNodeList<NameEntry>& entries = m_aEntries[HashName(name)];
	for (NameEntry* entry = entries.Begin(); entry != entries.End(); entry = entry->Next())
	{
		if (TSystem::StringCompareNoCase(entry->GetName(), name, -1) == 0)
			return entry->GetTexture();
	}
	return nullptr;
}

TTextureFactory::NameEntry* TTextureFactory::RegisterTexture(const char* name, TTextureResource* texture)
{
	texture->m_pNameEntry = new NameEntry(name, texture);
	m_aEntries[HashName(name)].InsertHead(texture->m_pNameEntry);
	return texture->m_pNameEntry;
}

// The original leaves the texture's pointer to the deleted entry.
void TTextureFactory::DeregisterTexture(TTextureResource* texture)
{
	if (texture->m_pNameEntry == nullptr)
		return;
	texture->m_pNameEntry->List()->Remove(texture->m_pNameEntry);
	delete texture->m_pNameEntry;
	texture->m_pNameEntry = nullptr;
}

unsigned int TTextureFactory::HashName(const char* name)
{
	unsigned int sum = 0;
	for (; *name != '\0'; ++name)
		sum += static_cast<unsigned int>(static_cast<signed char>(*name));
	return sum & 0x3FF;
}

// --- TTextureResource --------------------------------------------------------------------------

TTextureResource::TTextureResource() : m_eAddressMode(), m_uiCreateFlags(0), m_pNameEntry(nullptr)
{
}

TTextureResource::~TTextureResource()
{
	if (m_pNameEntry == nullptr)
		return;
	constexpr auto kTextureFactory = static_cast<TRenderInterface::SYSRESOURCES>(18);
	static_cast<TTextureFactory*>(TRenderInterface::s_Interface->GetSystemResource(kTextureFactory))
	    ->DeregisterTexture(this);
}

TTextureResource* TTextureResource::CreateHAL(TRenderInterface* renderer, const char* name, TResource* parent)
{
	return static_cast<TTextureResource*>(
	    renderer->CreateResource(TClass::Find("TTextureResourceHAL", nullptr), name, parent));
}

bool TTextureResource::Lock(LOCKSTATE&)
{
	return false;
}

void TTextureResource::Unlock()
{
}

bool TTextureResource::Create(const char*, unsigned int)
{
	return TResource::Create();
}

bool TTextureResource::Create(void*, unsigned int, unsigned int, unsigned int, unsigned int)
{
	return TResource::Create();
}

bool TTextureResource::CreateEx(void*, unsigned int, unsigned int, unsigned int, unsigned int, TTEXTURERESOURCEFORMAT,
                                unsigned int)
{
	return TResource::Create();
}

TTextureResource::ADDRESSMODE TTextureResource::GetAddressMode()
{
	return m_eAddressMode;
}

TTextureResource::ADDRESSMODE TTextureResource::SetAddressModeMode(ADDRESSMODE mode)
{
	m_eAddressMode = mode;
	return mode;
}

unsigned int TTextureResource::GetCreateFlags()
{
	return m_uiCreateFlags;
}

TTextureFactory::NameEntry* TTextureResource::GetNameEntry()
{
	return m_pNameEntry;
}

} // namespace Toshi
