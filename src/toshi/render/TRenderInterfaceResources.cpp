// TRenderInterface's resource tree. The rest of the class isn't reimplemented yet (#88).

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"

#include <cstring>

namespace Toshi
{

namespace
{

// A search in progress: counts the resources with the name and stops at the wanted one.
struct NameSearch
{
	int matches;
	TResource* found;
	TRenderInterface::FindFirstData* data;
};

bool TSTDCALL MatchName(TResource* resource, void* data)
{
	auto* search = static_cast<NameSearch*>(data);
	if (TSystem::StringCompareNoCase(resource->GetName(), search->data->m_szName, -1) != 0)
		return true;
	if (search->matches++ != search->data->m_iFound)
		return true;
	++search->data->m_iFound;
	search->found = resource;
	return false;
}

void DumpResources(TResource* first, bool siblings, int depth)
{
	TResource* resource = first;
	do
	{
		for (int i = 0; i < depth; ++i)
			TCString().Format("    ").Print();
		TCString()
		    .Format("\"%s\" : class=\"%s\" : UID = %d %s %s\n", resource->GetName(), resource->GetClass().GetName(),
		            resource->GetUId(), resource->IsDying() ? "[Dying]" : "", "")
		    .Print();
		if (resource->Child() != nullptr)
			DumpResources(resource->Child(), true, depth + 1);
		resource = resource->Next();
	} while (siblings && resource != first);
}

} // namespace

TRenderInterface* TRenderInterface::s_Interface = nullptr;

TResource* TRenderInterface::CreateResource(const TClass* type, const char* name, TResource* parent)
{
	auto* resource = static_cast<TResource*>(type->CreateObject());
	if (resource != nullptr)
	{
		m_oResources.InsertTail(parent == nullptr ? m_oResources.Root() : parent, resource);
		resource->m_uiUId = m_uiNextResourceUId++;
		resource->m_pRenderer = this;
		resource->SetName(name);
	}
	return resource;
}

TResource* TRenderInterface::CreateResourceInPlace(const TClass* type, void* memory, const char* name,
                                                   TResource* parent)
{
	auto* resource = static_cast<TResource*>(type->CreateObjectInPlace(memory));
	if (resource != nullptr)
	{
		m_oResources.InsertTail(parent == nullptr ? m_oResources.Root() : parent, resource);
		resource->m_uiUId = m_uiNextResourceUId++;
		resource->m_pRenderer = this;
		resource->SetName(name);
		resource->m_uiFlags |= TResource::FLAG_IN_PLACE;
	}
	return resource;
}

void TRenderInterface::SetAsLastChild(TResource* resource)
{
	if (resource != nullptr && resource->Parent() != nullptr)
		m_oResources.InsertTail(resource->Parent(), resource);
}

TNodeTree<TResource>* TRenderInterface::GetResourceTree()
{
	return &m_oResources;
}

TResource* TRenderInterface::GetSystemResource(SYSRESOURCES resource)
{
	return m_apSystemResources[resource];
}

// --- Finding resources ---

TResource* TRenderInterface::FindResource(const char* path, TResource* parent)
{
	constexpr const char* kSeparators = "\\/";
	TResource* found = parent == nullptr ? m_oResources.Attached() : parent->Child();
	TResource* first = found;
	for (path += std::strspn(path, kSeparators); found != nullptr && *path != '\0';)
	{
		const std::size_t length = std::strcspn(path, kSeparators);
		for (found = first; found != nullptr;)
		{
			const char* name = found->GetName();
			if (std::strlen(name) == length && TSystem::StringCompareNoCase(name, path, static_cast<int>(length)) == 0)
				break;
			found = found->Next() == first ? nullptr : found->Next();
		}
		if (found != nullptr)
			first = found->Child();
		path += length;
		path += std::strspn(path, kSeparators);
	}
	return found;
}

TResource* TRenderInterface::FindResource(unsigned int, TResource*)
{
	return nullptr;
}

TResource* TRenderInterface::FindOrphanedResource(const char* name, TResource* parent)
{
	FindFirstData data{name, parent, 0};
	return FindNextResource(data);
}

void TRenderInterface::FindNextResourceInit(FindFirstData& data, const char* name, TResource* parent)
{
	data.m_szName = name;
	data.m_pParent = parent;
}

TResource* TRenderInterface::FindNextResource(FindFirstData& data)
{
	NameSearch search{0, nullptr, &data};
	const bool everywhere = data.m_pParent == nullptr;
	TNodeTree<TResource>::Recurse(MatchName, everywhere ? m_oResources.Attached() : data.m_pParent, everywhere,
	                              &search);
	return search.found;
}

void TRenderInterface::DumpResourceTree(TResource* resource)
{
	TCString().Format(">--Renderer resource dump Start--\n").Print();
	const bool everything = resource == nullptr;
	if (everything)
		resource = m_oResources.Attached();
	if (resource != nullptr)
		DumpResources(resource, everything, 0);
	TCString().Format("There are %d resources allocated.\n", m_oResources.Count()).Print();
	TCString().Format("<--Renderer resource dump End--\n").Print();
}

// --- Destroying resources: first they are marked, then FlushDyingResources deletes them ---

void TRenderInterface::DestroyResource(TResource* resource)
{
	if (resource->IsDying())
		return;
	m_bHasDyingResources = true;
	resource->m_uiFlags |= TResource::FLAG_DYING;
	DestroyResourceRecurse(resource->Child());
	resource->Invalidate();
}

// Marks a resource, its siblings and all below them.
void TRenderInterface::DestroyResourceRecurse(TResource* first)
{
	if (first == nullptr)
		return;
	TResource* last = first->Prev();
	for (TResource* resource = first; resource != nullptr;)
	{
		TResource* next = resource == last ? nullptr : resource->Next();
		DestroyResource(resource);
		resource = next;
	}
}

void TRenderInterface::DestroyResourceTypeRecurse(const TClass& type, TResource* first)
{
	for (TResource* resource = first; resource != nullptr;)
	{
		TResource* next = resource->Next() == first ? nullptr : resource->Next();
		if (resource->Child() != nullptr)
			DestroyResourceTypeRecurse(type, resource->Child());
		if (!resource->IsDying() && resource->IsA(type))
			DestroyResource(resource);
		resource = next;
	}
}

void TRenderInterface::DestroyAllResources()
{
	DestroyResourceRecurse(m_oResources.Attached());
	FlushDyingResources();
}

void TRenderInterface::DestroySystemResources()
{
	TCString("  Destroying all left over resources\n").Print();
	DestroyAllResources();
}

void TRenderInterface::FlushDyingResources()
{
	while (m_bHasDyingResources) // deleting one may destroy others
	{
		m_bHasDyingResources = false;
		DestroyDyingResources(m_oResources.Attached());
	}
}

void TRenderInterface::DestroyDyingResources(TResource* first)
{
	for (TResource* resource = first; resource != nullptr;)
	{
		TResource* next = resource->Next() == first ? nullptr : resource->Next();
		if (resource->IsDying())
		{
			if (resource == first)
				first = next;
			DeleteResource(resource);
		}
		else if (resource->Child() != nullptr)
		{
			DestroyDyingResources(resource->Child());
		}
		resource = next;
	}
}

void TRenderInterface::DeleteResource(TResource* resource)
{
	DeleteResourceRecurse(resource->Child());
	DeleteResourceAtomic(resource);
}

void TRenderInterface::DeleteResourceRecurse(TResource* resource)
{
	while (resource != nullptr)
	{
		TResource* next = resource->Next() == resource ? nullptr : resource->Next();
		DeleteResourceAtomic(resource);
		resource = next;
	}
}

void TRenderInterface::DeleteResourceAtomic(TResource* resource)
{
	if (resource == nullptr)
		return;
	if (resource->Child() != nullptr)
		DeleteResourceRecurse(resource->Child());
	if (resource->IsCreated())
		resource->OnDestroy();
	m_oResources.Remove(resource, false);
	if ((resource->m_uiFlags & TResource::FLAG_IN_PLACE) != 0)
		resource->~TResource();
	else
		delete resource;
}

} // namespace Toshi
