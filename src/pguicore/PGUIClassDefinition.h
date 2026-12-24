#pragma once

// The definitions that go with PGUIClass.h (private to PGUICore.dll).

#include "pguicore/PGUIClass.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <span>
#include <type_traits>

namespace jpog::pguicore
{

using PropertySet = Toshi::TArray<Toshi::TGUIPropertySpec*>;
using OrderedPropertySet = Toshi::TSortedArray<Toshi::TGUIPropertySpec*, Toshi::TGUIPropertySpec::Comparator>;

inline Toshi::TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

// Makes the property lists of a class.
template <class Class> class PropertyLists
{
public:
	using Set = void (Class::*)(const PPropertyValue&);
	using Get = PPropertyValue (Class::*)() const;

	// Starts with copies of the parent class's properties, if there are any.
	PropertyLists(PropertySet*& set, OrderedPropertySet*& ordered, const PropertySet* inherited)
	    : m_pSet(new PropertySet(4, 0)), m_pOrdered(new OrderedPropertySet(4))
	{
		set = m_pSet;
		ordered = m_pOrdered;
		for (int i = 0; inherited != nullptr && i < inherited->GetNumElements(); ++i)
			AddSpec((*inherited)[i]->Clone());
	}

	void Add(const char* name, Set set, Get get, const Toshi::TClass* type)
	{
		AddSpec(new Simple(Name(name), static_cast<Simple::SetFunction>(set), static_cast<Simple::GetFunction>(get),
		                   type, true, &Class::m_sClass, m_iSortHint++));
	}
	// Integers that have names in files.
	void AddEnum(const char* name, Set set, Get get, std::span<const char* const> names)
	{
		AddSpec(new Simple(Name(name), static_cast<Simple::SetFunction>(set), static_cast<Simple::GetFunction>(get),
		                   PPropertyValue::TYPE_INT, true, &Class::m_sClass, m_iSortHint++,
		                   static_cast<int>(names.size()), names.data()));
	}

private:
	using Simple = Toshi::TGUIPropertySpecSimple;

	void AddSpec(Toshi::TGUIPropertySpec* spec)
	{
		m_pSet->Push(spec);
		m_pOrdered->Insert(spec);
	}

	PropertySet* m_pSet;
	OrderedPropertySet* m_pOrdered;
	int m_iSortHint = 0;
};

// Members as property values: bool, float, and everything else as integers.
template <class T> const Toshi::TClass* GetPropertyType()
{
	if constexpr (std::is_same_v<T, bool>)
		return PPropertyValue::TYPE_BOOL;
	else if constexpr (std::is_same_v<T, float>)
		return PPropertyValue::TYPE_FLOAT;
	else
		return PPropertyValue::TYPE_INT;
}

template <class T> PPropertyValue ToPropertyValue(T member)
{
	if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, float>)
		return PPropertyValue(member);
	else
		return PPropertyValue(static_cast<int>(member));
}

template <class T> void SetFromPropertyValue(T& member, const PPropertyValue& value)
{
	if constexpr (std::is_same_v<T, bool>)
		member = value.GetBoolean();
	else if constexpr (std::is_same_v<T, float>)
		member = value.GetFloat();
	else
		member = static_cast<T>(value.GetInteger());
}

} // namespace jpog::pguicore

#define PGUI_DEFINE_CLASS(Class, Parent, Info, info) \
	JPOG_DEFINE_CLASS_WITH_STATICS(Class, Parent) \
	JPOG_DEFINE_PROPERTY_LISTS(Class, Info, info)

#define JPOG_DEFINE_PROPERTY_LISTS(Class, Info, info) \
	jpog::pguicore::PropertySet* Class::ms_oPropertySet = nullptr; \
	jpog::pguicore::OrderedPropertySet* Class::ms_oPropertySetOrdered = nullptr; \
	Info* Class::info = nullptr; \
	const jpog::pguicore::PropertySet* Class::GetPropertyInfoSet() const \
	{ \
		return ms_oPropertySet; \
	} \
	const jpog::pguicore::OrderedPropertySet* Class::GetPropertyInfoOrderedSet() const \
	{ \
		return ms_oPropertySetOrdered; \
	} \
	void Class::DeinitialiseStatic() \
	{ \
		delete info; \
		info = nullptr; \
		if (ms_oPropertySet != nullptr) \
			for (int i = 0; i < ms_oPropertySet->GetNumElements(); ++i) \
				delete (*ms_oPropertySet)[i]; \
		delete ms_oPropertySet; \
		delete ms_oPropertySetOrdered; \
		ms_oPropertySet = nullptr; \
		ms_oPropertySetOrdered = nullptr; \
	}

// A property that is a member as it is.
#define PGUI_DEFINE_PROPERTY(Class, name, member) \
	PGUI_DEFINE_PROPERTY_ACCESS(Class, name, member) \
	bool Class::Val_##name##_property(const PPropertyValue& value) \
	{ \
		return value.CanBeType(jpog::pguicore::GetPropertyType<decltype(member)>()); \
	}

// Integers from `minimum` to `maximum`.
#define PGUI_DEFINE_PROPERTY_IN_RANGE(Class, name, member, minimum, maximum) \
	PGUI_DEFINE_PROPERTY_ACCESS(Class, name, member) \
	bool Class::Val_##name##_property(const PPropertyValue& value) \
	{ \
		return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() >= (minimum) && \
		       value.GetInteger() <= (maximum); \
	}

#define PGUI_DEFINE_PROPERTY_ACCESS(Class, name, member) \
	PPropertyValue Class::Get_##name##_property() const \
	{ \
		return jpog::pguicore::ToPropertyValue(member); \
	} \
	void Class::Set_##name##_property(const PPropertyValue& value) \
	{ \
		jpog::pguicore::SetFromPropertyValue(member, value); \
	}
