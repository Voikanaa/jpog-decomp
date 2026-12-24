#include "toshi/render/TResourceNameMap.h"

#include "toshi/kernel/TSystem.h"

#include <cstddef>
#include <cstring>

namespace Toshi
{

namespace
{

template <std::size_t Size> void CopyName(char (&target)[Size], const char* name)
{
	const std::size_t length = std::strlen(name);
	const std::size_t count = length < Size ? length : Size - 1;
	std::memmove(target, name, count);
	target[count] = '\0';
}

} // namespace

// --- ResourceName ------------------------------------------------------------------------------

ResourceName& ResourceName::operator=(const ResourceName& other) = default;

bool ResourceName::Compare(ResourceName& other)
{
	return Compare(other.m_szName, other.m_uiLength);
}

bool ResourceName::Compare(const char* name)
{
	return Compare(name, TSystem::StringLength(name) & 0xFF);
}

bool ResourceName::Compare(const char* name, int length)
{
	return m_uiLength == (length & 0xFF) && TSystem::StringCompareNoCase(m_szName, name, length) == 0;
}

const char* ResourceName::GetName()
{
	return m_szName;
}

int ResourceName::GetNameLength()
{
	return m_uiLength;
}

void ResourceName::SetName(const char* name)
{
	SetName(name, TSystem::StringLength(name));
}

void ResourceName::SetName(const char* name, int length)
{
	m_uiLength = static_cast<unsigned char>(length);
	CopyName(m_szName, name);
}

// --- TResourceNameMap::Item --------------------------------------------------------------------

TResourceNameMap::Item::Item() : m_szName(), m_pResource(nullptr)
{
}

TResourceNameMap::Item& TResourceNameMap::Item::operator=(const Item& other) = default;

bool TResourceNameMap::Item::IsValid()
{
	return m_pResource != nullptr;
}

const char* TResourceNameMap::Item::GetName() const
{
	return m_szName;
}

void TResourceNameMap::Item::SetName(const char* name)
{
	CopyName(m_szName, name);
}

TResource* TResourceNameMap::Item::GetResource()
{
	return m_pResource;
}

void TResourceNameMap::Item::SetResource(TResource* resource)
{
	m_pResource = resource;
}

// --- TResourceNameMap --------------------------------------------------------------------------

TResourceNameMap::TResourceNameMap(int growSize) : m_oItems(growSize, 0)
{
}

TResourceNameMap::~TResourceNameMap() = default;

TResourceNameMap::Item* TResourceNameMap::AddItem()
{
	return &m_oItems.Push(Item());
}

TResourceNameMap::Item* TResourceNameMap::Find(const char* name)
{
	for (int i = 0; i < m_oItems.GetNumElements(); ++i)
	{
		if (TSystem::StringCompareNoCase(m_oItems[i].GetName(), name, -1) == 0)
			return &m_oItems[i];
	}
	return nullptr;
}

TArray<TResourceNameMap::Item>& TResourceNameMap::GetItemList()
{
	return m_oItems;
}

bool TResourceNameMap::SetNum(int count)
{
	m_oItems.Resize(count);
	return true;
}

} // namespace Toshi
