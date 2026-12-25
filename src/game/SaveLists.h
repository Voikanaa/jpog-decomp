#pragma once

// How saved games keep objects of any class: the class of each one, then its values. The original has templates for
// that, which are inline.

#include "game/ASaveData.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"

#include <vector>

namespace jpog
{

template <class T> void SaveList(ASaveData& data, const Toshi::TNodeList<T>& objects)
{
	data.StartSubSection("List");
	data.PutValue("ListLength", objects.Count());
	for (T* object = objects.Begin(); object != objects.End(); object = object->Next())
	{
		const char* className = object->GetClass().GetName();
		data.PutValue("IsClassIndex", false); // the original looks for the number, but never remembers a class
		data.PutValue("ClassName", Toshi::TCString(className));
		data.StartSubSection(className);
		object->Serialise(data);
		data.EndSubSection(className);
	}
	data.EndSubSection("List");
}

// Adds the objects to the list. A class can also be given by its number among those before. The original crashes if it
// doesn't know a class; we stop there.
template <class T> void LoadList(ASaveData& data, Toshi::TNodeList<T>& objects)
{
	std::vector<const Toshi::TClass*> classes;
	data.StartSubSection("List");
	int count = 0;
	data.GetValue("ListLength", count);
	for (int i = 0; i < count; ++i)
	{
		bool isKnown = false;
		data.GetValue("IsClassIndex", isKnown);
		const Toshi::TClass* type = nullptr;
		if (isKnown)
		{
			int index = 0;
			data.GetValue("ClassIndex", index);
			if (index >= 0 && index < static_cast<int>(classes.size()))
				type = classes[index];
		}
		else
		{
			Toshi::TCString name;
			data.GetValue("ClassName", name);
			type = Toshi::TClass::Find(name.GetString(0), &Toshi::TObject::m_sClass);
			classes.push_back(type);
		}
		if (!type)
			break;
		auto* object = static_cast<T*>(type->CreateObject());
		data.StartSubSection(type->GetName());
		object->Deserialise(data);
		data.EndSubSection(type->GetName());
		objects.InsertTail(object);
	}
	data.EndSubSection("List");
}

template <class T> void SaveObject(ASaveData& data, T* object)
{
	data.PutValue("IsNull", object == nullptr);
	if (!object)
		return;
	const char* className = object->GetClass().GetName();
	data.PutValue("ClassName", Toshi::TCString(className));
	data.StartSubSection(className);
	object->Serialise(data);
	data.EndSubSection(className);
}

// The caller owns the new object. The original crashes if it doesn't know the class; we give null.
template <class T> T* LoadObject(ASaveData& data)
{
	bool isNull = false;
	data.GetValue("IsNull", isNull);
	if (isNull)
		return nullptr;
	Toshi::TCString className;
	data.GetValue("ClassName", className);
	const Toshi::TClass* type = Toshi::TClass::Find(className.GetString(0), &T::m_sClass);
	if (!type)
		return nullptr;
	T* object = static_cast<T*>(type->CreateObject());
	if (!object)
		return nullptr;
	data.StartSubSection(type->GetName());
	object->Deserialise(data);
	data.EndSubSection(type->GetName());
	return object;
}

template <class T> void SaveObjects(ASaveData& data, const Toshi::TArray<T*>& objects)
{
	data.StartSubSection("PtrArray");
	data.PutValue("ArrayLength", objects.GetNumElements());
	for (int i = 0; i < objects.GetNumElements(); ++i)
		SaveObject(data, objects[i]);
	data.EndSubSection("PtrArray");
}

// Adds the objects to the array.
template <class T> void LoadObjects(ASaveData& data, Toshi::TArray<T*>& objects)
{
	data.StartSubSection("PtrArray");
	int count = 0;
	data.GetValue("ArrayLength", count);
	for (int i = 0; i < count; ++i)
		objects.Push(LoadObject<T>(data));
	data.EndSubSection("PtrArray");
}

template <class T> void DeleteObjects(Toshi::TArray<T*>& objects)
{
	for (int i = 0; i < objects.GetNumElements(); ++i)
		delete objects[i];
	objects.Resize(0);
}

} // namespace jpog
