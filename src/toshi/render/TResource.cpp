#include "toshi/render/TResource.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/render/TRenderInterface.h"

#include <cstring>
#include <new>

namespace Toshi
{

TClass TResource::m_sClass("TResource", &TObject::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                           DeinitialiseStatic, 0x10000);
TClass TNullResource::m_sClass("TNullResource", &TResource::m_sClass, CreateObject, CreateObjectInPlace,
                               InitialiseStatic, DeinitialiseStatic, 0x10000);

// --- TResource ---------------------------------------------------------------------------------

TResource::TResource() : m_pRenderer(nullptr), m_szName(), m_uiFlags(0), m_uiUId(0)
{
}

TResource::TResource(const TResource& other) = default;

TResource::~TResource()
{
	m_uiFlags |= FLAG_DESTRUCTED;
}

TClass& TResource::GetClass() const
{
	return m_sClass;
}

bool TResource::Create()
{
	m_uiFlags |= FLAG_CREATED;
	return true;
}

bool TResource::Validate()
{
	if (IsDying())
		return false;
	m_uiFlags |= FLAG_VALID;
	return true;
}

void TResource::Invalidate()
{
	m_uiFlags &= ~FLAG_VALID;
}

void TResource::DestroyResource()
{
	GetRenderer()->DestroyResource(this);
}

bool TResource::OnLostDevice()
{
	return true;
}

bool TResource::OnResetDevice()
{
	return true;
}

void TResource::OnDestroy()
{
	m_uiFlags = static_cast<unsigned char>((m_uiFlags & ~FLAG_CREATED) | FLAG_DYING);
}

bool TResource::IsCreated()
{
	return (m_uiFlags & FLAG_CREATED) != 0;
}

bool TResource::IsValid()
{
	return IsCreated() && (m_uiFlags & FLAG_VALID) != 0;
}

bool TResource::IsDying()
{
	return (m_uiFlags & FLAG_DYING) != 0;
}

bool TResource::IsSceneObject()
{
	return (m_uiFlags & FLAG_SCENE_OBJECT) != 0;
}

void TResource::MarkAsSceneObject()
{
	m_uiFlags |= FLAG_SCENE_OBJECT;
}

TRenderInterface* TResource::GetRenderer() const
{
	return m_pRenderer;
}

unsigned int TResource::GetUId() const
{
	return m_uiUId;
}

const char* TResource::GetName() const
{
	return m_szName;
}

void TResource::SetName(const char* name)
{
	char number[16] = "res:";
	if (name == nullptr)
	{
		TSystem::StringIntToString(static_cast<int>(GetUId()), number + 4, 10);
		name = number;
	}
	const std::size_t length = std::strlen(name);
	const std::size_t count = length < sizeof(m_szName) ? length : sizeof(m_szName) - 1;
	std::memmove(m_szName, name, count);
	m_szName[count] = '\0';
}

TResource* TResource::Next() const
{
	return TNode::Next();
}

TResource* TResource::Child() const
{
	return TNode::Attached();
}

TResource* TResource::Parent() const
{
	TResource* parent = TNode::Parent();
	return parent == nullptr || parent == Tree()->Root() ? nullptr : parent;
}

void TResource::SetParent(TResource* parent)
{
	TNodeTree<TResource>* tree = Tree();
	tree->InsertTail(parent == nullptr ? tree->Root() : parent, this);
}

void TResource::RecurseSimple(RecurseCallback callback, TResource* start, void* data)
{
	if (start != nullptr)
		TNodeTree<TResource>::Recurse(callback, start, false, data);
	else
		TNodeTree<TResource>::Recurse(callback, Tree()->Attached(), true, data);
}

const char* TResource::GetDebugInfo()
{
	return "";
}

const char* TResource::GetDebugDyingInfo()
{
	return "";
}

TObject* TResource::CreateObject()
{
	return new TResource();
}

TObject* TResource::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) TResource();
}

void TResource::InitialiseStatic()
{
}

void TResource::DeinitialiseStatic()
{
}

// --- TNullResource -----------------------------------------------------------------------------

TNullResource::TNullResource() = default;
TNullResource::TNullResource(const TNullResource& other) = default;
TNullResource::~TNullResource() = default;

TClass& TNullResource::GetClass() const
{
	return m_sClass;
}

TObject* TNullResource::CreateObject()
{
	return new TNullResource();
}

TObject* TNullResource::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) TNullResource();
}

void TNullResource::InitialiseStatic()
{
}

void TNullResource::DeinitialiseStatic()
{
}

} // namespace Toshi
