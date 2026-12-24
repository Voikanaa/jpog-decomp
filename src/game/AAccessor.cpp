#include "game/AAccessor.h"

#include "toshi/kernel/TSystem.h"

using Toshi::TObject;
using Toshi::TPCString;

ABaseAccessor::ABaseAccessor(const char* name) : m_sName(Toshi::TSystem::GetCStringPool()->Get(name))
{
}

ABaseAccessor::ABaseAccessor(const TPCString& name) : m_sName(name)
{
}

ABaseAccessor::ABaseAccessor(const ABaseAccessor& other) = default;
ABaseAccessor& ABaseAccessor::operator=(const ABaseAccessor& other) = default;
ABaseAccessor::~ABaseAccessor() = default;

bool ABaseAccessor::CallAccessGet(TObject*, PPropertyValue&)
{
	return false;
}

bool ABaseAccessor::CallAccessSet(TObject*, const PPropertyValue&)
{
	return false;
}

bool ABaseAccessor::CallAccessCanModify(TObject*, bool&, bool&)
{
	return false;
}

bool ABaseAccessor::CallAccessModify(TObject*, const PPropertyValue&)
{
	return false;
}

ABaseAccessor* ABaseAccessor::Clone()
{
	return nullptr;
}

const TPCString& ABaseAccessor::GetName() const
{
	return m_sName;
}

AAccessor::AAccessor(const char* name, GetMethod get, SetMethod set, CanModifyMethod canModify, SetMethod modify)
    : ABaseAccessor(name), m_pGet(get), m_pSet(set), m_pCanModify(canModify), m_pModify(modify)
{
}

AAccessor::AAccessor(const AAccessor& other) = default;
AAccessor& AAccessor::operator=(const AAccessor& other) = default;
AAccessor::~AAccessor() = default;

bool AAccessor::CallAccessGet(TObject* object, PPropertyValue& value)
{
	if (m_pGet == nullptr)
		return false;
	(object->*m_pGet)(value);
	return true;
}

bool AAccessor::CallAccessSet(TObject* object, const PPropertyValue& value)
{
	if (m_pSet == nullptr)
		return false;
	(object->*m_pSet)(value);
	return true;
}

bool AAccessor::CallAccessCanModify(TObject* object, bool& canDecrease, bool& canIncrease)
{
	if (m_pCanModify == nullptr)
		return false;
	(object->*m_pCanModify)(canDecrease, canIncrease);
	return true;
}

bool AAccessor::CallAccessModify(TObject* object, const PPropertyValue& value)
{
	if (m_pModify == nullptr)
		return false;
	(object->*m_pModify)(value);
	return true;
}

ABaseAccessor* AAccessor::Clone()
{
	return new AAccessor(GetName().GetCString().GetString(0), m_pGet, m_pSet, m_pCanModify, m_pModify);
}

AIndexedAccessor::AIndexedAccessor(const char* name, int* const indices, int count, GetMethod get, SetMethod set,
                                   CanModifyMethod canModify, SetMethod modify)
    : ABaseAccessor(name), m_aIndices{},
      m_iCount(count < MAX_INDICES ? count : MAX_INDICES), // the original doesn't limit them
      m_pGet(get), m_pSet(set), m_pCanModify(canModify), m_pModify(modify)
{
	for (int i = 0; i < m_iCount; ++i)
		m_aIndices[i] = indices[i];
}

AIndexedAccessor::AIndexedAccessor(const char* name, int index, GetMethod get, SetMethod set, CanModifyMethod canModify,
                                   SetMethod modify)
    : ABaseAccessor(name), m_aIndices{index}, m_iCount(1), m_pGet(get), m_pSet(set), m_pCanModify(canModify),
      m_pModify(modify)
{
}

AIndexedAccessor::AIndexedAccessor(const AIndexedAccessor& other) = default;
AIndexedAccessor& AIndexedAccessor::operator=(const AIndexedAccessor& other) = default;
AIndexedAccessor::~AIndexedAccessor() = default;

bool AIndexedAccessor::CallAccessGet(TObject* object, PPropertyValue& value)
{
	if (m_pGet == nullptr)
		return false;
	(object->*m_pGet)(m_aIndices, m_iCount, value);
	return true;
}

bool AIndexedAccessor::CallAccessSet(TObject* object, const PPropertyValue& value)
{
	if (m_pSet == nullptr)
		return false;
	(object->*m_pSet)(m_aIndices, m_iCount, value);
	return true;
}

bool AIndexedAccessor::CallAccessCanModify(TObject* object, bool& canDecrease, bool& canIncrease)
{
	if (m_pCanModify == nullptr)
		return false;
	(object->*m_pCanModify)(m_aIndices, m_iCount, canDecrease, canIncrease);
	return true;
}

bool AIndexedAccessor::CallAccessModify(TObject* object, const PPropertyValue& value)
{
	if (m_pModify == nullptr)
		return false;
	(object->*m_pModify)(m_aIndices, m_iCount, value);
	return true;
}

ABaseAccessor* AIndexedAccessor::Clone()
{
	return new AIndexedAccessor(GetName().GetCString().GetString(0), m_aIndices, m_iCount, m_pGet, m_pSet, m_pCanModify,
	                            m_pModify);
}

AAccessorTable::AAccessorTable() : m_oAccessors(10)
{
}

AAccessorTable::~AAccessorTable()
{
	for (int i = 0; i < m_oAccessors.GetNumElements(); ++i)
		delete m_oAccessors[i];
}

void AAccessorTable::Initialise(AAccessorTable* other)
{
	if (other == nullptr)
		return;
	if (other->IsEmpty())
	{
		// The original forgets ours without deleting them.
		for (int i = 0; i < m_oAccessors.GetNumElements(); ++i)
			delete m_oAccessors[i];
		m_oAccessors = Toshi::TSortedArray<ABaseAccessor*, jpog::AccessorNameComparator>(10);
		return;
	}
	const int count = other->m_oAccessors.GetNumElements();
	for (int i = 0; i < count; ++i)
		m_oAccessors.Insert(other->m_oAccessors[i]->Clone());
}

ABaseAccessor* AAccessorTable::FindAccessor(const TPCString& name)
{
	ABaseAccessor wanted(name);
	const int index = m_oAccessors.Find(&wanted);
	return index == -1 ? nullptr : m_oAccessors[index];
}

void AAccessorTable::AddAccessor(ABaseAccessor* accessor)
{
	m_oAccessors.Insert(accessor);
}

void AAccessorTable::AddAccessor(const char* name, AAccessor::GetMethod get, AAccessor::SetMethod set,
                                 AAccessor::CanModifyMethod canModify, AAccessor::SetMethod modify)
{
	AddAccessor(new AAccessor(name, get, set, canModify, modify));
}

bool AAccessorTable::IsEmpty()
{
	return m_oAccessors.GetNumElements() == 0;
}

AAccessorCollection::AAccessorTableRef& AAccessorCollection::AAccessorTableRef::operator=(
    const AAccessorTableRef& other) = default;

AAccessorCollection::AAccessorCollection() : m_iCount(0), m_aTables{}
{
}

AAccessorCollection& AAccessorCollection::operator=(const AAccessorCollection& other) = default;
AAccessorCollection::~AAccessorCollection() = default;

void AAccessorCollection::AddTable(AAccessorTable* table, TObject* object)
{
	if (table == nullptr || m_iCount == MAX_TABLES) // the original writes past the end
		return;
	m_aTables[m_iCount].m_pTable = table;
	m_aTables[m_iCount].m_pObject = object;
	++m_iCount;
}

void AAccessorCollection::Clear()
{
	m_iCount = 0;
}

bool AAccessorCollection::AccessGet(const TPCString& name, PPropertyValue& value)
{
	ABaseAccessor* accessor = nullptr;
	TObject* object = nullptr;
	return FindAccessor(name, accessor, object) && accessor->CallAccessGet(object, value);
}

bool AAccessorCollection::AccessSet(const TPCString& name, const PPropertyValue& value)
{
	ABaseAccessor* accessor = nullptr;
	TObject* object = nullptr;
	return FindAccessor(name, accessor, object) && accessor->CallAccessSet(object, value);
}

bool AAccessorCollection::AccessCanModify(const TPCString& name, bool& canDecrease, bool& canIncrease)
{
	canDecrease = true;
	canIncrease = true;
	ABaseAccessor* accessor = nullptr;
	TObject* object = nullptr;
	return FindAccessor(name, accessor, object) && accessor->CallAccessCanModify(object, canDecrease, canIncrease);
}

bool AAccessorCollection::AccessModify(const TPCString& name, const PPropertyValue& value)
{
	ABaseAccessor* accessor = nullptr;
	TObject* object = nullptr;
	return FindAccessor(name, accessor, object) && accessor->CallAccessModify(object, value);
}

bool AAccessorCollection::FindAccessor(const TPCString& name, ABaseAccessor*& accessor, TObject*& object)
{
	for (int i = 0; i < m_iCount; ++i)
	{
		ABaseAccessor* found = m_aTables[i].m_pTable->FindAccessor(name);
		if (found != nullptr)
		{
			accessor = found;
			object = m_aTables[i].m_pObject;
			return true;
		}
	}
	return false;
}
