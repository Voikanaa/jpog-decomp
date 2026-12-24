#pragma once

#include "game/ASaveData.h"
#include "toshi/kernel/TObject.h"

namespace jpog
{

// Saves or loads an object in a sub-section with the name of its class. The original has these inline.
template <class T> void SerialiseSection(ASaveData& data, T& object)
{
	const char* name = object.GetClass().GetName();
	data.StartSubSection(name);
	object.Serialise(data);
	data.EndSubSection(name);
}

template <class T> void DeserialiseSection(ASaveData& data, T& object)
{
	const char* name = object.GetClass().GetName();
	data.StartSubSection(name);
	object.Deserialise(data);
	data.EndSubSection(name);
}

} // namespace jpog
