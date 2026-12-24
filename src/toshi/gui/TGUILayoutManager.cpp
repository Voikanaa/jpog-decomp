#include "toshi/gui/TGUILayoutManager.h"

#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_CLASS_COMMON(TGUILayoutManager, TGUIDeserialisable)

TArray<TGUIPropertySpec*>* TGUILayoutManager::ms_oPropertySet = nullptr;
TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUILayoutManager::ms_oPropertySetOrdered = nullptr;

TGUILayoutInfo::TGUILayoutInfo(const TPCString& name, const TPCString& label, TArray<TGUIPropertySpec*>* properties)
    : m_oName(name), m_oLabel(label), m_pClass(TClass::Find(name.GetCString().GetString(0), nullptr)),
      m_pProperties(properties)
{
}

// The copy isn't in the list; the original copies the links too.
TGUILayoutInfo::TGUILayoutInfo(const TGUILayoutInfo& other)
    : TNode(), m_oName(other.m_oName), m_oLabel(other.m_oLabel), m_pClass(other.m_pClass),
      m_pProperties(other.m_pProperties)
{
}

TGUILayoutInfo::~TGUILayoutInfo()
{
	if (List() != nullptr)
		List()->Remove(this);
}

TGUILayoutInfo& TGUILayoutInfo::operator=(const TGUILayoutInfo& other)
{
	m_oName = other.m_oName;
	m_oLabel = other.m_oLabel;
	m_pClass = other.m_pClass;
	m_pProperties = other.m_pProperties;
	return *this;
}

const TPCString& TGUILayoutInfo::GetLayoutName() const
{
	return m_oName;
}

const TPCString& TGUILayoutInfo::GetLayoutLabel() const
{
	return m_oLabel;
}

const TClass* TGUILayoutInfo::GetTClass() const
{
	return m_pClass;
}

int TGUILayoutInfo::GetPropertyCount() const
{
	return m_pProperties->GetNumElements();
}

const TGUIPropertySpec* TGUILayoutInfo::GetPropertyInfo(int index) const
{
	return (*m_pProperties)[index];
}

TObject* TGUILayoutManager::CreateObject()
{
	return nullptr;
}

TObject* TGUILayoutManager::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TGUILayoutManager::InitialiseStatic()
{
	ms_oPropertySet = new PropertySet(4, 0);
	ms_oPropertySetOrdered = new OrderedPropertySet(4);
}

void TGUILayoutManager::DeinitialiseStatic()
{
	delete ms_oPropertySet;
	delete ms_oPropertySetOrdered;
	ms_oPropertySet = nullptr;
	ms_oPropertySetOrdered = nullptr;
}

TGUILayoutManager::TGUILayoutManager()
{
}

TGUILayoutManager::TGUILayoutManager(const TGUILayoutManager& other)
    : TGUIDeserialisable(other), m_pInterface(other.m_pInterface), m_pLayoutInfo(other.m_pLayoutInfo)
{
}

TGUILayoutManager::~TGUILayoutManager()
{
}

bool TGUILayoutManager::Deserialise(const PProperties* properties)
{
	return TGUIDeserialisable::Deserialise(properties);
}

bool TGUILayoutManager::Serialise(PProperties* properties)
{
	return TGUIDeserialisable::Serialise(properties);
}

void TGUILayoutManager::SetInterface(TGUIInterface* interface_)
{
	m_pInterface = interface_;
}

TGUIInterface* TGUILayoutManager::GetInterface() const
{
	return m_pInterface;
}

const TArray<TGUIPropertySpec*>* TGUILayoutManager::GetPropertyInfoSet() const
{
	return ms_oPropertySet;
}

const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUILayoutManager::GetPropertyInfoOrderedSet()
    const
{
	return ms_oPropertySetOrdered;
}

const TGUILayoutInfo* TGUILayoutManager::GetLayoutInfo() const
{
	return m_pLayoutInfo;
}

} // namespace Toshi
