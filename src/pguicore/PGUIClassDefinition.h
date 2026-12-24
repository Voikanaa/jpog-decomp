#pragma once

// The definitions that go with PGUIClass.h (private to PGUICore.dll).

#include "pguicore/PGUIClass.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIWidgetInfo.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <initializer_list>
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

inline void DeletePropertyLists(PropertySet*& set, OrderedPropertySet*& ordered)
{
	for (int i = 0; set != nullptr && i < set->GetNumElements(); ++i)
		delete (*set)[i];
	delete set;
	delete ordered;
	set = nullptr;
	ordered = nullptr;
}

struct StateName
{
	const char* m_szName;
	unsigned int m_uiMask;
};

// Describes a class of widgets, with the states of its parent class, and makes it known to the GUI interface. A style
// says how the `parts` look; `actions` are the buttons the widget reacts to.
inline Toshi::TGUIWidgetInfo* RegisterWidgetClass(const char* name, const char* label, OrderedPropertySet* properties,
                                                  const Toshi::TGUIWidgetInfo* parent, bool concrete,
                                                  unsigned int actions, std::initializer_list<const char*> parts,
                                                  std::initializer_list<StateName> states = {})
{
	auto* info = new Toshi::TGUIWidgetInfo();
	for (const char* part : parts)
		info->GetComponentNameSet().Push(Name(part));
	info->AddInputAction(actions);
	info->SetWidgetName(Name(name));
	info->SetWidgetLabel(Name(label));
	info->SetProperties(properties);
	info->AddStateVars(const_cast<Toshi::TGUIWidgetInfo*>(parent)->GetStateVarSet());
	for (const StateName& state : states)
	{
		Toshi::TGUIStateVarInfo variable;
		variable.m_oName = Name(state.m_szName);
		variable.m_uiMask = state.m_uiMask;
		info->GetStateVarSet().Insert(variable);
	}
	info->SetConcrete(concrete);
	Toshi::TGUIInterface::AddWidgetClass(*info);
	return info;
}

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
	PGUI_DEFINE_STATICS(Class, Info, info)

#define PGUI_DEFINE_STATICS(Class, Info, info) \
	PGUI_DEFINE_PROPERTY_LISTS(Class) \
	Info* Class::info = nullptr; \
	void Class::DeinitialiseStatic() \
	{ \
		delete info; \
		info = nullptr; \
		jpog::pguicore::DeletePropertyLists(ms_oPropertySet, ms_oPropertySetOrdered); \
	}

#define PGUI_DEFINE_PROPERTY_LISTS(Class) \
	jpog::pguicore::PropertySet* Class::ms_oPropertySet = nullptr; \
	jpog::pguicore::OrderedPropertySet* Class::ms_oPropertySetOrdered = nullptr; \
	const jpog::pguicore::PropertySet* Class::GetPropertyInfoSet() const \
	{ \
		return ms_oPropertySet; \
	} \
	const jpog::pguicore::OrderedPropertySet* Class::GetPropertyInfoOrderedSet() const \
	{ \
		return ms_oPropertySetOrdered; \
	}

// For widgets that have nothing of their own in files besides properties.
#define PGUI_DEFINE_WIDGET(Class, Parent) \
	PGUI_DEFINE_CLASS(Class, Parent, Toshi::TGUIWidgetInfo, ms_widget_info) \
	PGUI_DEFINE_WIDGET_FUNCTIONS(Class, Parent)

#define PGUI_DEFINE_WIDGET_FUNCTIONS(Class, Parent) \
	Class::~Class() \
	{ \
	} \
	PGUI_DEFINE_WIDGET_FILE_FUNCTIONS(Class, Parent)

#define PGUI_DEFINE_WIDGET_FILE_FUNCTIONS(Class, Parent) \
	bool Class::Deserialise(const PProperties* properties) \
	{ \
		return Parent::Deserialise(properties); \
	} \
	bool Class::Serialise(PProperties* properties) \
	{ \
		return Parent::Serialise(properties); \
	} \
	PGUI_DEFINE_STATIC_WIDGET_INFO(Class)

#define PGUI_DEFINE_STATIC_WIDGET_INFO(Class) \
	const Toshi::TGUIWidgetInfo* Class::GetStaticWidgetInfo() \
	{ \
		return ms_widget_info; \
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

// A float that a function of the class sets.
#define PGUI_DEFINE_PROPERTY_WITH_SETTER(Class, name, member, setter) \
	PPropertyValue Class::Get_##name##_property() const \
	{ \
		return PPropertyValue(member); \
	} \
	void Class::Set_##name##_property(const PPropertyValue& value) \
	{ \
		setter(value.GetFloat()); \
	} \
	bool Class::Val_##name##_property(const PPropertyValue& value) \
	{ \
		return value.CanBeType(PPropertyValue::TYPE_FLOAT); \
	}

// A style, by its name or as an object.
#define PGUI_DEFINE_STYLE_PROPERTY(Class, name, member, setter) \
	PPropertyValue Class::Get_##name##_property() const \
	{ \
		return PPropertyValue((member) != nullptr ? (member)->GetName() : Toshi::TPCString()); \
	} \
	void Class::Set_##name##_property(const PPropertyValue& value) \
	{ \
		if (value.IsType(&Toshi::TGUIStyle::m_sClass)) \
			setter(static_cast<Toshi::TGUIStyle*>(value.GetTObject())); \
		else if (value.IsType(PPropertyValue::TYPE_TPCSTRING)) \
			setter(value.GetTPCString()); \
	} \
	bool Class::Val_##name##_property(const PPropertyValue& value) \
	{ \
		return value.CanBeType(&Toshi::TGUIStyle::m_sClass) || value.CanBeType(PPropertyValue::TYPE_TPCSTRING); \
	}

// Floats that aren't negative.
#define PGUI_DEFINE_PROPERTY_FROM_ZERO(Class, name, member) \
	PGUI_DEFINE_PROPERTY_ACCESS(Class, name, member) \
	bool Class::Val_##name##_property(const PPropertyValue& value) \
	{ \
		return value.CanBeType(PPropertyValue::TYPE_FLOAT) && value.GetFloat() >= 0.0f; \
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
