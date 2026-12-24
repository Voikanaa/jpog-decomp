// Saves in both formats, and the missions that come with the game.

#include "game/ASaveData.h"
#include "game/TestGameKernel.h"
#include "game/TestParkState.h"
#include "render/GameFiles.h"
#include "support/OriginalModule.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>

using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TPWString;
using Toshi::TWString;

namespace
{

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

TCString Path(const std::filesystem::path& folder)
{
	return TCString(("abs:" + folder.generic_string()).c_str());
}

std::string ReadFile(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(file), {});
}

void Save(const std::filesystem::path& folder, ASaveData::SAVEFILE_TYPE type,
          const std::function<void(ASaveData&)>& put)
{
	ASaveData data(false);
	REQUIRE(data.CreateNew(Path(folder), TCString("test"), TWString(""), type));
	CHECK(data.GetFileType() == type);
	jpog::test::g_fnRootTask = put;
	CHECK(data.Serialise());
}

void Load(const std::filesystem::path& folder, ASaveData::SAVEFILE_TYPE type,
          const std::function<void(ASaveData&)>& get)
{
	ASaveData data(type == ASaveData::SAVEFILE_TEXT);
	REQUIRE(data.Open(Path(folder), TCString("test"), TWString("")));
	jpog::test::g_fnRootTask = get;
	CHECK(data.Deserialise());
}

} // namespace

TEST_CASE("ASaveData: values of all types in both formats")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_save_values");
	for (const auto type : {ASaveData::SAVEFILE_TEXT, ASaveData::SAVEFILE_BINARY})
	{
		CAPTURE(static_cast<int>(type));
		const float floats[] = {1.5f, -2.0f};
		const int ints[] = {3, -4, 5};
		const unsigned int numbers[] = {6, 7};
		const bool bools[] = {true, false, true};
		const TPCString names[] = {Name("one"), Name("two words")};
		Save(folder.Get(), type,
		     [&](ASaveData& data)
		     {
			     data.PutValue("Bool", true);
			     data.PutValue("Char", static_cast<signed char>(-5));
			     data.PutValue("Byte", static_cast<unsigned char>(200));
			     data.PutValue("Short", static_cast<unsigned short>(60000));
			     data.PutValue("Int", -7);
			     data.PutValue("Number", 0x12345678u);
			     data.PutValue("Float", 0.25f);
			     data.PutValue("String", TCString("a string"));
			     data.PutValue("Pooled", names[1]);
			     data.PutValue("Wide", TWString("wide"));
			     data.PutValue("PooledWide", Toshi::TSystem::GetWStringPool()->Get(TWString("pool")));
			     data.PutValue("Vector2", Toshi::TVector2(1.0f, 2.0f));
			     data.PutValue("Vector3", Toshi::TVector3(3.0f, 4.0f, 5.0f));
			     data.PutValue("Rotation", Toshi::TQuaternion(0.0f, 0.5f, 0.0f, 1.0f));
			     data.PutValue("Value", PPropertyValue(2.5f));
			     data.PutValue("Floats", floats, 2);
			     data.PutValue("Ints", ints, 3);
			     data.PutValue("Ints", ints, 3);
			     data.PutValue("Numbers", numbers, 2);
			     data.PutValue("Bools", bools, 3);
			     data.PutValue("Names", names, 2);
			     data.PutValue("None", ints, 0);
		     });
		Load(folder.Get(), type,
		     [&](ASaveData& data)
		     {
			     bool flag = false;
			     signed char character = 0;
			     unsigned char byte = 0;
			     unsigned short word = 0;
			     int integer = 0;
			     unsigned int number = 0;
			     float real = 0.0f;
			     CHECK(data.GetValue("Bool", flag));
			     CHECK(flag);
			     CHECK(data.GetValue("Char", character));
			     CHECK(character == -5);
			     CHECK(data.GetValue("Byte", byte));
			     CHECK(byte == 200);
			     CHECK(data.GetValue("Short", word));
			     CHECK(word == 60000);
			     CHECK(data.GetValue("Int", integer));
			     CHECK(integer == -7);
			     CHECK(data.GetValue("Number", number));
			     CHECK(number == 0x12345678u);
			     CHECK(data.GetValue("Float", real));
			     CHECK(real == 0.25f);

			     TCString string;
			     TPCString pooled;
			     TWString wide;
			     TPWString pooledWide;
			     CHECK(data.GetValue("String", string));
			     CHECK(string == "a string");
			     CHECK(data.GetValue("Pooled", pooled));
			     CHECK(pooled == names[1]);
			     CHECK(data.GetValue("Wide", wide));
			     CHECK(data.GetValue("PooledWide", pooledWide));
			     // Quirk: text files don't say that a string is wide, and the reader takes it for another type.
			     const bool isBinary = type == ASaveData::SAVEFILE_BINARY;
			     CHECK(TCString(wide) == (isBinary ? "wide" : ""));
			     CHECK(TCString(pooledWide.GetWString()) == (isBinary ? "pool" : ""));

			     Toshi::TVector2 vector2;
			     Toshi::TVector3 vector3;
			     Toshi::TQuaternion rotation;
			     PPropertyValue value;
			     CHECK(data.GetValue("Vector2", vector2));
			     CHECK(vector2.y == 2.0f);
			     CHECK(data.GetValue("Vector3", vector3));
			     CHECK(vector3.z == 5.0f);
			     CHECK(data.GetValue("Rotation", rotation));
			     CHECK(rotation.y == 0.5f);
			     CHECK(rotation.w == 1.0f);
			     CHECK(data.GetValue("Value", value));
			     CHECK(value.GetFloat() == 2.5f);

			     float readFloats[2];
			     int readInts[4];
			     unsigned int readNumbers[2];
			     bool readBools[3];
			     TPCString readNames[2];
			     CHECK(data.GetValue("Floats", readFloats, 2));
			     CHECK(readFloats[1] == -2.0f);
			     CHECK(data.GetValue("Ints", readInts, 3));
			     CHECK(readInts[1] == -4);
			     int count = 0;
			     CHECK(data.GetValue("Ints", readInts, 4, count));
			     CHECK(count == 3);
			     CHECK(readInts[2] == 5);
			     CHECK(data.GetValue("Numbers", readNumbers, 2));
			     CHECK(readNumbers[1] == 7);
			     CHECK(data.GetValue("Bools", readBools, 3));
			     CHECK(readBools[0]);
			     CHECK(!readBools[1]);
			     CHECK(data.GetValue("Names", readNames, 2));
			     CHECK(readNames[1] == names[1]);
			     CHECK(!data.GetValue("End", integer));
		     });
	}
}

TEST_CASE("ASaveData: the header and the versions of the classes")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_save_header");
	jpog::test::g_oPark = {Name("Mission_Test"), 5000, 2003, 4, 0.5f};
	for (const auto type : {ASaveData::SAVEFILE_TEXT, ASaveData::SAVEFILE_BINARY})
	{
		CAPTURE(static_cast<int>(type));
		Save(folder.Get(), type, [](ASaveData&) {});
		ASaveData data(type == ASaveData::SAVEFILE_TEXT);
		REQUIRE(data.Open(Path(folder.Get()), TCString("test"), TWString("")));
		CHECK(data.IsASCII() == (type == ASaveData::SAVEFILE_TEXT));
		CHECK(data.IsClassVersionsAvailable());
		CHECK(data.GetHeaderPlayerMoney() == 5000);
		CHECK(data.GetHeaderGameYear() == 2003);
		CHECK(data.GetHeaderGameMonth() == 4);
		CHECK(data.GetHeaderParkRating() == 0.5f);
		CHECK(data.GetHeaderDisplayName().GetWString().Length() == 0);
		CHECK(data.GetHeaderSaveType() == Toshi::TLString()); // there are no texts
		Toshi::TDateTime date{};
		CHECK(data.GetHeaderSaveDate(date));
		CHECK(date.m_usYear > 2000);
		CHECK(data.Deserialise());
		CHECK(data.GetClassVersion(ASaveData::m_sClass) == 0x10001);
		CHECK(data.GetClassVersionMajor(ASaveData::m_sClass) == 1);
		CHECK(data.GetClassVersionMinor(ASaveData::m_sClass) == 1);
		CHECK(data.GetLastError() == ASaveData::SAVEDATA_ERROR_NONE);
	}
	jpog::test::g_oPark = {};
	CHECK(!ASaveData(true).Open(Path(folder.Get()), TCString("missing"), TWString("")));
	CHECK(!ASaveData(false).Open(Path(folder.Get()), TCString("missing"), TWString("")));
}

TEST_CASE("ASaveData: sub-sections of a text file")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_save_sections");
	Save(folder.Get(), ASaveData::SAVEFILE_TEXT,
	     [](ASaveData& data)
	     {
		     data.PutValue("Before", 1);
		     data.StartSubSection("List");
		     for (unsigned int i = 5; i < 7; ++i)
		     {
			     data.StartSubSection("Item", i);
			     data.PutValue("Value", 10 * i);
			     data.EndSubSection("Item");
		     }
		     data.EndSubSection("List");
		     data.PutValue("After", 2);
	     });
	const std::string text = ReadFile(folder.Get() / "test.sav");
	CHECK(text.find("[Header]") < text.find("NumBinarySubFiles = 0;"));
	CHECK(text.find("[Class]") < text.find("ASaveData = 65537u;"));
	CHECK(text.find("[Data]") != std::string::npos);
	CHECK(text.find("ARootTask {") < text.find("Item[5] {"));

	Load(folder.Get(), ASaveData::SAVEFILE_TEXT,
	     [](ASaveData& data)
	     {
		     int value = 0;
		     CHECK(data.IsLabelValid("Before"));
		     CHECK(!data.IsLabelValid("After"));
		     CHECK(data.GetValue("Before", value));
		     data.StartSubSection("List");
		     for (unsigned int i = 5; i < 7; ++i)
		     {
			     CHECK(!data.IsEndOfSubSection());
			     unsigned int index = 0;
			     data.StartSubSection("Item", index);
			     CHECK(index == i);
			     CHECK(data.GetValue("Value", value));
			     CHECK(value == static_cast<int>(10 * i));
			     CHECK(data.IsEndOfSubSection());
			     CHECK(!data.GetValue("Value", value));
			     data.EndSubSection("Item");
		     }
		     CHECK(data.IsEndOfSubSection());
		     data.EndSubSection("List");
		     CHECK(data.GetValue("After", value));
		     CHECK(value == 2);
		     data.StartSubSection("Missing");
		     CHECK(!data.GetValue("Value", value));
		     data.EndSubSection("Missing");
	     });
}

TEST_CASE("ASaveData: the binary format")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_save_binary");
	const int values[] = {8, 9};
	Save(folder.Get(), ASaveData::SAVEFILE_BINARY,
	     [&](ASaveData& data)
	     {
		     data.StartSubSection("Ignored");
		     data.PutValue("Name", Name("ab"));
		     data.PutValue("Values", values, 2);
		     data.PutValue("Wide", TWString("c"));
	     });
	const std::string file = ReadFile(folder.Get() / "test.sav");
	const std::string start("\0\0\0\0\x09\0\0\0"
	                        "00.10.00C",
	                        17); // no name, and the version
	CHECK(file.substr(0, start.size()) == start);
	const std::string end("\2\0\0\0ab\2\0\0\0\x08\0\0\0\x09\0\0\0\2\0\0\0c\0", 24);
	CHECK(file.substr(file.size() - end.size()) == end);

	// Strings and arrays that are longer than the file or the memory for them.
	Load(folder.Get(), ASaveData::SAVEFILE_BINARY,
	     [](ASaveData& data)
	     {
		     TPCString name;
		     CHECK(data.GetValue("Name", name));
		     int one = 0;
		     CHECK(!data.GetValue("Values", &one, 1));
		     CHECK(one == 0);
		     CHECK(data.GetValue("Values", one));
		     CHECK(data.GetValue("Values", one));
		     CHECK(data.GetValue("Size", one));
		     CHECK(!data.GetValue("Text", name)); // only two bytes are left
	     });
}

TEST_CASE("ASaveData: further files, and the size without writing")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_save_files");
	TCString name("terrain");
	const auto put = [&](ASaveData& data)
	{
		Toshi::TFile* file = data.CreateBinarySubFile(name);
		REQUIRE(file != nullptr);
		CHECK(file->Write("12345", 5) == 5);
		data.AddSaveSize(file);
		file->Destroy();
	};
	Save(folder.Get(), ASaveData::SAVEFILE_BINARY, put);
	CHECK(ReadFile(folder.Get() / "test.s00") == "12345");
	Load(folder.Get(), ASaveData::SAVEFILE_BINARY,
	     [&](ASaveData& data)
	     {
		     Toshi::TFile* file = data.OpenBinarySubFile(name);
		     REQUIRE(file != nullptr);
		     CHECK(file->GetSize() == 5);
		     file->Destroy();
	     });

	ASaveData counted(false);
	REQUIRE(counted.CreateNull(1, 2, TCString("test")));
	jpog::test::g_fnRootTask = put;
	counted.Serialise();
	counted.Destroy();
	const auto fileSize = static_cast<int>(std::filesystem::file_size(folder.Get() / "test.sav"));
	CHECK(counted.GetSaveSize() == fileSize + 5);
	counted.Destroy();
	CHECK(counted.GetSaveSize() == fileSize + 5);
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_CASE("ASaveData: the game's missions")
{
	const std::filesystem::path missions = jpog::test::OriginalModuleDirectory() / "Data/Missions/Islands";
	if (!std::filesystem::exists(missions))
	{
		MESSAGE("skipped: no original game");
		return;
	}
	const TestGameKernel kernel;
	int count = 0;
	for (const auto& entry : std::filesystem::directory_iterator(missions))
	{
		if (entry.path().extension() != ".sav")
			continue;
		const std::string mission = entry.path().stem().string();
		CAPTURE(mission);
		ASaveData data(true);
		REQUIRE(data.Open(Path(missions), TCString(mission.c_str()), TWString("")));
		CHECK(data.GetHeaderGameYear() >= 2000);
		bool isRead = false;
		jpog::test::g_fnRootTask = [&](ASaveData& game)
		{
			unsigned int id = 0;
			int state = -1;
			TPCString file;
			CHECK(game.IsLabelValid("AGameController"));
			game.StartSubSection("AGameController");
			CHECK(game.IsLabelValid("CurrentUID"));
			CHECK(game.GetValue("CurrentUID", id));
			CHECK(id > 0);
			game.StartSubSection("AParkManager");
			game.StartSubSection("UIFlags");
			CHECK(game.GetValue("SaveDataBinary", file));
			CHECK(file == Name("terrain"));
			game.EndSubSection("UIFlags");
			CHECK(game.IsLabelValid("ParkState"));
			CHECK(game.GetValue("ParkState", state));
			CHECK(game.IsLabelValid("PlayedOpenMovie"));
			game.EndSubSection("AParkManager");
			isRead = true;
		};
		CHECK(data.Deserialise());
		CHECK(isRead);
		CHECK(data.GetClassVersion(Toshi::TObject::m_sClass) == 0x20000);
		CHECK(data.GetClassVersion(ASaveData::m_sClass) >= 0x10000);
		++count;
	}
	CHECK(count == 19);
}

#endif
