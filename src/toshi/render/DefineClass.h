#pragma once

// The definitions every Toshi class with run-time type information repeats (private to the engine's libraries).

#include "toshi/kernel/TObject.h"

#include <new>

#define JPOG_DEFINE_CLASS_COMMON(Class, Parent) JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(Class, Parent, 0x10000)

#define JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(Class, Parent, version) \
	TClass Class::m_sClass(#Class, &Parent::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic, \
	                       DeinitialiseStatic, version); \
	TClass& Class::GetClass() const \
	{ \
		return m_sClass; \
	}

#define JPOG_DEFINE_NO_STATICS(Class) \
	void Class::InitialiseStatic() \
	{ \
	} \
	void Class::DeinitialiseStatic() \
	{ \
	}

#define JPOG_DEFINE_CLASS(Class, Parent) \
	JPOG_DEFINE_NO_STATICS(Class) \
	JPOG_DEFINE_CLASS_WITH_STATICS(Class, Parent)

// For classes that define InitialiseStatic and DeinitialiseStatic themselves.
#define JPOG_DEFINE_CLASS_WITH_STATICS(Class, Parent) \
	JPOG_DEFINE_CLASS_COMMON(Class, Parent) \
	JPOG_DEFINE_CREATE_FUNCTIONS(Class)

#define JPOG_DEFINE_CLASS_WITH_VERSION(Class, Parent, version) \
	JPOG_DEFINE_NO_STATICS(Class) \
	JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(Class, Parent, version) \
	JPOG_DEFINE_CREATE_FUNCTIONS(Class)

#define JPOG_DEFINE_CREATE_FUNCTIONS(Class) \
	TObject* Class::CreateObject() \
	{ \
		return new Class(); \
	} \
	TObject* Class::CreateObjectInPlace(void* memory) \
	{ \
		return memory == nullptr ? nullptr : ::new (memory) Class(); \
	}

// For classes with pure virtual functions, which can't be created by name.
#define JPOG_DEFINE_ABSTRACT_CLASS(Class, Parent) \
	JPOG_DEFINE_NO_STATICS(Class) \
	JPOG_DEFINE_CLASS_COMMON(Class, Parent) \
	TObject* Class::CreateObject() \
	{ \
		return nullptr; \
	} \
	TObject* Class::CreateObjectInPlace(void*) \
	{ \
		return nullptr; \
	}
