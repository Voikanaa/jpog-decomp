#pragma once

// The definitions every Toshi class with run-time type information repeats (private to toshi_render).

#include "toshi/kernel/TObject.h"

#include <new>

#define JPOG_DEFINE_CLASS_COMMON(Class, Parent) \
	TClass Class::m_sClass(#Class, &Parent::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic, \
	                       DeinitialiseStatic, 0x10000); \
	TClass& Class::GetClass() const \
	{ \
		return m_sClass; \
	} \
	void Class::InitialiseStatic() \
	{ \
	} \
	void Class::DeinitialiseStatic() \
	{ \
	}

#define JPOG_DEFINE_CLASS(Class, Parent) \
	JPOG_DEFINE_CLASS_COMMON(Class, Parent) \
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
	JPOG_DEFINE_CLASS_COMMON(Class, Parent) \
	TObject* Class::CreateObject() \
	{ \
		return nullptr; \
	} \
	TObject* Class::CreateObjectInPlace(void*) \
	{ \
		return nullptr; \
	}
