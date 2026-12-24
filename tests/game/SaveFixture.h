#pragma once

#include "game/ASaveData.h"
#include "game/TestParkState.h"
#include "render/GameFiles.h"

#include <doctest/doctest.h>
#include <fstream>
#include <functional>
#include <string>

namespace jpog::test
{

// Writes a text save with what `put` puts into it, and gives its text without the time of saving.
inline std::string SaveText(const TemporaryFolder& folder, const std::function<void(ASaveData&)>& put)
{
	const Toshi::TCString directory(("abs:" + folder.Get().generic_string()).c_str());
	{
		ASaveData data(false);
		REQUIRE(data.CreateNew(directory, Toshi::TCString("test"), Toshi::TWString(""), ASaveData::SAVEFILE_TEXT));
		g_fnRootTask = put;
		REQUIRE(data.Serialise());
	}
	std::ifstream file(folder.Get() / "test.sav", std::ios::binary);
	std::string text;
	for (std::string line; std::getline(file, line);)
	{
		if (line.rfind("LocalTime", 0) != 0)
			text += line + '\n';
	}
	return text;
}

// Reads what SaveText wrote last.
inline void LoadText(const TemporaryFolder& folder, const std::function<void(ASaveData&)>& get)
{
	ASaveData data(true);
	REQUIRE(data.Open(Toshi::TCString(("abs:" + folder.Get().generic_string()).c_str()), Toshi::TCString("test"),
	                  Toshi::TWString("")));
	g_fnRootTask = get;
	REQUIRE(data.Deserialise());
}

// Saves `object`, loads it into `other` and expects that this one saves the same.
template <class T> std::string CheckSaved(T& object, T& other)
{
	const TemporaryFolder folder("jpog_save_object");
	const std::string text = SaveText(folder, [&](ASaveData& data) { CHECK(object.Serialise(data)); });
	LoadText(folder, [&](ASaveData& data) { CHECK(other.Deserialise(data)); });
	CHECK(SaveText(folder, [&](ASaveData& data) { CHECK(other.Serialise(data)); }) == text);
	return text;
}

} // namespace jpog::test
