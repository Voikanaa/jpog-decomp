#pragma once

// How saved games keep the objects of a list: the class of each one (the first time by its name, later by its number),
// then its values. The original has templates for that, which are inline.

#include "game/ASaveData.h"
#include "toshi/kernel/containers/TNodeList.h"

#include <algorithm>
#include <vector>

namespace jpog
{

template <class T> void SaveList(ASaveData& data, const Toshi::TNodeList<T>& objects)
{
	std::vector<const Toshi::TClass*> classes;
	data.StartSubSection("List");
	data.PutValue("ListLength", objects.Count());
	for (T* object = objects.Begin(); object != objects.End(); object = object->Next())
	{
		const Toshi::TClass& type = object->GetClass();
		const auto known = std::find(classes.begin(), classes.end(), &type);
		data.PutValue("IsClassIndex", known != classes.end());
		if (known != classes.end())
			data.PutValue("ClassIndex", static_cast<int>(known - classes.begin()));
		else
		{
			data.PutValue("ClassName", Toshi::TCString(type.GetName()));
			classes.push_back(&type);
		}
		data.StartSubSection(type.GetName());
		object->Serialise(data);
		data.EndSubSection(type.GetName());
	}
	data.EndSubSection("List");
}

// Adds the objects to the list. The original crashes if it doesn't know a class; we stop there.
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

} // namespace jpog
