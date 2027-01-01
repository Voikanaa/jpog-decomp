#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TSortedArray.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <span>

class PPropertyValue;

// Read and change the values of game objects by name, as missions and the cheats do (SimJP.exe).

// A named value. This one can't do anything.
class ABaseAccessor
{
public:
	explicit ABaseAccessor(const char* name);
	explicit ABaseAccessor(const Toshi::TPCString& name);
	ABaseAccessor(const ABaseAccessor& other);
	ABaseAccessor& operator=(const ABaseAccessor& other);
	virtual ~ABaseAccessor();

	// They return whether the value supports the operation.
	virtual bool CallAccessGet(Toshi::TObject* object, PPropertyValue& value);
	virtual bool CallAccessSet(Toshi::TObject* object, const PPropertyValue& value);
	virtual bool CallAccessCanModify(Toshi::TObject* object, bool& canDecrease, bool& canIncrease); // our names
	virtual bool CallAccessModify(Toshi::TObject* object, const PPropertyValue& value);
	virtual ABaseAccessor* Clone();

	const Toshi::TPCString& GetName() const;

private:
	Toshi::TPCString m_sName;
};

// Uses member functions of the object's class, each of which can be null.
class AAccessor : public ABaseAccessor
{
public:
	// Our names.
	using GetMethod = void (Toshi::TObject::*)(PPropertyValue& value);
	using SetMethod = void (Toshi::TObject::*)(const PPropertyValue& value);
	using CanModifyMethod = void (Toshi::TObject::*)(bool& canDecrease, bool& canIncrease);

	AAccessor(const char* name, GetMethod get, SetMethod set, CanModifyMethod canModify, SetMethod modify);
	AAccessor(const AAccessor& other);
	AAccessor& operator=(const AAccessor& other);
	~AAccessor() override;

	bool CallAccessGet(Toshi::TObject* object, PPropertyValue& value) override;
	bool CallAccessSet(Toshi::TObject* object, const PPropertyValue& value) override;
	bool CallAccessCanModify(Toshi::TObject* object, bool& canDecrease, bool& canIncrease) override;
	bool CallAccessModify(Toshi::TObject* object, const PPropertyValue& value) override;
	ABaseAccessor* Clone() override;

private:
	GetMethod m_pGet;
	SetMethod m_pSet;
	CanModifyMethod m_pCanModify;
	SetMethod m_pModify;
};

// Also passes up to four numbers to the member functions, which say what element of the object is meant.
class AIndexedAccessor : public ABaseAccessor
{
public:
	// Our names.
	using GetMethod = void (Toshi::TObject::*)(int* const indices, int count, PPropertyValue& value);
	using SetMethod = void (Toshi::TObject::*)(int* const indices, int count, const PPropertyValue& value);
	using CanModifyMethod = void (Toshi::TObject::*)(int* const indices, int count, bool& canDecrease,
	                                                 bool& canIncrease);

	AIndexedAccessor(const char* name, int* const indices, int count, GetMethod get, SetMethod set,
	                 CanModifyMethod canModify, SetMethod modify);
	AIndexedAccessor(const char* name, int index, GetMethod get, SetMethod set, CanModifyMethod canModify,
	                 SetMethod modify);
	AIndexedAccessor(const AIndexedAccessor& other);
	AIndexedAccessor& operator=(const AIndexedAccessor& other);
	~AIndexedAccessor() override;

	bool CallAccessGet(Toshi::TObject* object, PPropertyValue& value) override;
	bool CallAccessSet(Toshi::TObject* object, const PPropertyValue& value) override;
	bool CallAccessCanModify(Toshi::TObject* object, bool& canDecrease, bool& canIncrease) override;
	bool CallAccessModify(Toshi::TObject* object, const PPropertyValue& value) override;
	ABaseAccessor* Clone() override;

private:
	static constexpr int MAX_INDICES = 4; // our name

	int m_aIndices[MAX_INDICES];
	int m_iCount;
	GetMethod m_pGet;
	SetMethod m_pSet;
	CanModifyMethod m_pCanModify;
	SetMethod m_pModify;
};

namespace jpog
{

// Only gets a value, with a member function without parameters.
template <class Owner, class Value> class GetAccessor : public ABaseAccessor
{
public:
	using Method = Value (Owner::*)();

	GetAccessor(const char* name, Method get) : ABaseAccessor(name), m_pGet(get) {}

	bool CallAccessGet(Toshi::TObject* object, PPropertyValue& value) override
	{
		value = (static_cast<Owner*>(object)->*m_pGet)();
		return true;
	}
	ABaseAccessor* Clone() override { return new GetAccessor(*this); }

private:
	Method m_pGet;
};

struct AccessorNameComparator
{
	static int Compare(ABaseAccessor* const& a, ABaseAccessor* const& b) { return a->GetName().Compare(b->GetName()); }
};

} // namespace jpog

// The values of a class of objects by name. Owns the accessors.
class AAccessorTable
{
public:
	AAccessorTable();
	AAccessorTable(const AAccessorTable&) = delete;
	AAccessorTable& operator=(const AAccessorTable&) = delete;
	~AAccessorTable();

	// Adds copies of another table's accessors, usually those of the base class. An empty table removes all of ours.
	void Initialise(AAccessorTable* other);
	// If several have the same name, the first is found.
	ABaseAccessor* FindAccessor(const Toshi::TPCString& name);
	void AddAccessor(ABaseAccessor* accessor);
	void AddAccessor(const char* name, AAccessor::GetMethod get, AAccessor::SetMethod set,
	                 AAccessor::CanModifyMethod canModify, AAccessor::SetMethod modify);
	bool IsEmpty();
	const Toshi::TSortedArray<ABaseAccessor*, jpog::AccessorNameComparator>& GetAccessors() const // our name
	{
		return m_oAccessors;
	}

private:
	Toshi::TSortedArray<ABaseAccessor*, jpog::AccessorNameComparator> m_oAccessors;
};

// The values of an object made of several parts: up to ten tables, each with the object it belongs to.
class AAccessorCollection
{
public:
	class AAccessorTableRef
	{
	public:
		AAccessorTableRef() = default;
		AAccessorTableRef(const AAccessorTableRef& other) = default;
		AAccessorTableRef& operator=(const AAccessorTableRef& other);

		AAccessorTable* m_pTable;
		Toshi::TObject* m_pObject;
	};

	AAccessorCollection();
	AAccessorCollection(const AAccessorCollection& other) = default;
	AAccessorCollection& operator=(const AAccessorCollection& other);
	~AAccessorCollection();

	void AddTable(AAccessorTable* table, Toshi::TObject* object); // ignores null
	void Clear();

	// They return false if no table has the name, or if the value doesn't support the operation.
	bool AccessGet(const Toshi::TPCString& name, PPropertyValue& value);
	bool AccessSet(const Toshi::TPCString& name, const PPropertyValue& value);
	bool AccessCanModify(const Toshi::TPCString& name, bool& canDecrease, bool& canIncrease);
	bool AccessModify(const Toshi::TPCString& name, const PPropertyValue& value);

	std::span<const AAccessorTableRef> GetTables() const; // our name

private:
	static constexpr int MAX_TABLES = 10; // our name

	// The first table that has the name.
	bool FindAccessor(const Toshi::TPCString& name, ABaseAccessor*& accessor, Toshi::TObject*& object);

	int m_iCount;
	AAccessorTableRef m_aTables[MAX_TABLES];
};

inline std::span<const AAccessorCollection::AAccessorTableRef> AAccessorCollection::GetTables() const
{
	return {m_aTables, static_cast<std::size_t>(m_iCount)};
}

JPOG_ASSERT_SIZE(ABaseAccessor, 8);
JPOG_ASSERT_SIZE(AAccessor, 0x18);
JPOG_ASSERT_SIZE(AIndexedAccessor, 0x2C);
JPOG_ASSERT_SIZE(AAccessorTable, 0x10);
JPOG_ASSERT_SIZE(AAccessorCollection, 0x54);
