#include "shell/DiscFiles.h"
#include "shell/GameData.h"
#include "shell/GameImport.h"
#include "shell/InstallerPaths.h"

#include <algorithm>
#include <cstdint>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace jpog::shell;
namespace fs = std::filesystem;

namespace
{

// A made-up game disc: an ISO with an .msi installer and a cabinet, each in its simplest form.

void Put(std::string& data, std::uint32_t value, int size)
{
	for (int i = 0; i < size; ++i)
		data += static_cast<char>(value >> (8 * i) & 0xFF);
}

void Set(std::string& data, std::size_t offset, std::uint32_t value, int size)
{
	std::string bytes;
	Put(bytes, value, size);
	data.replace(offset, bytes.size(), bytes);
}

void Pad(std::string& data, std::size_t unit)
{
	data.resize((data.size() + unit - 1) / unit * unit);
}

using Row = std::vector<std::string>;

// The tables of an installer as streams. All columns hold text.
class Installer
{
public:
	void AddTable(const std::string& name, const Row& columns, const std::vector<Row>& rows)
	{
		int number = 1;
		for (const std::string& column : columns)
			m_columns.push_back({name, number++, column});
		std::string data;
		for (std::size_t column = 0; column < columns.size(); ++column)
			for (const Row& row : rows)
				Put(data, Text(row[column]), 2);
		m_streams[name] = data;
	}

	// A compound file. All streams are in normal sectors: it says that none counts as small.
	std::string Build()
	{
		AddColumns();
		m_streams["_StringPool"] = m_pool;
		m_streams["_StringData"] = m_text;

		constexpr std::size_t kSector = 512;
		constexpr std::uint32_t kEnd = 0xFFFFFFFE;
		constexpr std::uint32_t kNone = 0xFFFFFFFF;
		std::string table; // the sector that follows each sector
		std::string content(kSector, '\0');
		Put(table, 0xFFFFFFFD, 4);
		const auto store = [&](std::string data)
		{
			Pad(data, kSector);
			const auto first = static_cast<std::uint32_t>(content.size() / kSector);
			const auto count = static_cast<std::uint32_t>(data.size() / kSector);
			for (std::uint32_t i = 0; i < count; ++i)
				Put(table, i + 1 == count ? kEnd : first + i + 1, 4);
			content += data;
			return count == 0 ? kEnd : first;
		};

		std::string entries;
		const auto addEntry =
		    [&](const std::vector<std::uint32_t>& name, int type, std::uint32_t first, std::size_t size)
		{
			std::string entry;
			for (const std::uint32_t letter : name)
				Put(entry, letter, 2);
			entry.resize(64);
			Put(entry, static_cast<std::uint32_t>(name.size() + 1) * 2, 2);
			Put(entry, static_cast<std::uint32_t>(type), 1);
			Put(entry, 1, 1);
			for (int i = 0; i < 3; ++i)
				Put(entry, kNone, 4);
			entry.resize(116);
			Put(entry, first, 4);
			Put(entry, static_cast<std::uint32_t>(size), 4);
			entry.resize(128);
			entries += entry;
		};
		addEntry({'R'}, 5, kEnd, 0);
		for (const auto& [name, data] : m_streams)
			addEntry(EncodeName(name), 2, store(data), data.size());
		addEntry({'I', 'c', 'o', 'n'}, 2, kEnd, 0);
		const std::uint32_t directory = store(entries);

		REQUIRE(table.size() <= kSector);
		while (table.size() < kSector)
			Put(table, kNone, 4);
		content.replace(0, kSector, table);

		std::string header = "\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1";
		header.resize(24);
		for (const std::uint32_t value : {0x3Eu, 3u, 0xFFFEu, 9u, 6u})
			Put(header, value, 2);
		header.resize(44);
		for (const std::uint32_t value : {1u, directory, 0u, 0u, kEnd, 0u, kEnd, 0u, 0u})
			Put(header, value, 4);
		while (header.size() < kSector)
			Put(header, kNone, 4);
		return header + content;
	}

private:
	struct Column
	{
		std::string table;
		int number;
		std::string name;
	};

	std::uint32_t Text(const std::string& text)
	{
		if (text.empty())
			return 0;
		const auto [place, added] = m_ids.try_emplace(text, static_cast<std::uint32_t>(m_ids.size() + 1));
		if (added)
		{
			Put(m_pool, static_cast<std::uint32_t>(text.size()), 2);
			Put(m_pool, 1, 2);
			m_text += text;
		}
		return place->second;
	}

	void AddColumns()
	{
		std::string data;
		for (const Column& column : m_columns)
			Put(data, Text(column.table), 2);
		for (const Column& column : m_columns)
			Put(data, static_cast<std::uint32_t>(column.number) | 0x8000, 2);
		for (const Column& column : m_columns)
			Put(data, Text(column.name), 2);
		for (std::size_t i = 0; i < m_columns.size(); ++i)
			Put(data, 0x0D48 ^ 0x8000, 2);
		m_streams["_Columns"] = data;
	}

	// Two letters in one, after the mark of a table.
	static std::vector<std::uint32_t> EncodeName(const std::string& name)
	{
		const std::string letters = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._";
		std::vector<std::uint32_t> result = {0x4840};
		for (std::size_t i = 0; i < name.size(); i += 2)
		{
			const auto first = static_cast<std::uint32_t>(letters.find(name[i]));
			if (i + 1 == name.size())
				result.push_back(0x4800 + first);
			else
				result.push_back(0x3800 + first + (static_cast<std::uint32_t>(letters.find(name[i + 1])) << 6));
		}
		return result;
	}

	std::vector<Column> m_columns;
	std::map<std::string, std::string> m_streams;
	std::map<std::string, std::uint32_t> m_ids;
	std::string m_pool = std::string("\xE4\x04\0\0", 4); // code page 1252
	std::string m_text;
};

using Files = std::vector<std::pair<std::string, std::string>>;

// The files one after another, not compressed.
std::string MakeCabinet(const Files& files)
{
	std::string entries;
	std::string content;
	for (const auto& [name, data] : files)
	{
		Put(entries, static_cast<std::uint32_t>(data.size()), 4);
		Put(entries, static_cast<std::uint32_t>(content.size()), 4);
		Put(entries, 0, 2); // folder
		Put(entries, 0, 4); // date, time
		Put(entries, 0x20, 2);
		entries += name + '\0';
		content += data;
	}
	std::string blocks;
	std::uint32_t count = 0;
	for (std::size_t offset = 0; offset < content.size(); offset += 0x8000, ++count)
	{
		const std::string block = content.substr(offset, 0x8000);
		Put(blocks, 0, 4); // no checksum
		Put(blocks, static_cast<std::uint32_t>(block.size()), 2);
		Put(blocks, static_cast<std::uint32_t>(block.size()), 2);
		blocks += block;
	}
	constexpr std::uint32_t kHeaders = 36 + 8;
	std::string cabinet = "MSCF";
	Put(cabinet, 0, 4);
	Put(cabinet, static_cast<std::uint32_t>(kHeaders + entries.size() + blocks.size()), 4);
	Put(cabinet, 0, 4);
	Put(cabinet, kHeaders, 4);
	Put(cabinet, 0, 4);
	Put(cabinet, 0x0103, 2); // version 1.3
	Put(cabinet, 1, 2);
	Put(cabinet, static_cast<std::uint32_t>(files.size()), 2);
	Put(cabinet, 0, 2);
	Put(cabinet, 0, 4);
	Put(cabinet, static_cast<std::uint32_t>(kHeaders + entries.size()), 4);
	Put(cabinet, count, 2);
	Put(cabinet, 0, 2);
	return cabinet + entries + blocks;
}

std::string MakeImage(const Files& files)
{
	constexpr std::size_t kSector = 2048;
	constexpr std::uint32_t kFolder = 18;
	std::string folder;
	std::string content;
	const auto addRecord = [&](const std::string& name, std::uint32_t sector, std::size_t size, int flags)
	{
		std::string record(33, '\0');
		record += name;
		Pad(record, 2);
		Set(record, 0, static_cast<std::uint32_t>(record.size()), 1);
		Set(record, 2, sector, 4);
		Set(record, 10, static_cast<std::uint32_t>(size), 4);
		Set(record, 25, static_cast<std::uint32_t>(flags), 1);
		Set(record, 32, static_cast<std::uint32_t>(name.size()), 1);
		folder += record;
	};
	addRecord(std::string(1, '\0'), kFolder, kSector * 2, 2);
	addRecord("MANUAL", kFolder, kSector * 2, 2);
	Pad(folder, kSector); // the files are in the second sector of the folder
	for (const auto& [name, data] : files)
	{
		addRecord(name + ";1", kFolder + 2 + static_cast<std::uint32_t>(content.size() / kSector), data.size(), 0);
		content += data;
		Pad(content, kSector);
	}
	Pad(folder, kSector);

	std::string image(kSector * kFolder, '\0');
	image.replace(16 * kSector, 6,
	              "\x01"
	              "CD001");
	Set(image, 16 * kSector + 156 + 2, kFolder, 4);
	Set(image, 16 * kSector + 156 + 10, kSector * 2, 4);
	image.replace(17 * kSector, 6,
	              "\xFF"
	              "CD001");
	return image + folder + content;
}

std::string MakeInstaller(const std::string& constantName = "Constant.ini")
{
	Installer installer;
	installer.AddTable("Directory", {"Directory", "Directory_Parent", "DefaultDir"},
	                   {{"TARGETDIR", "", "SourceDir"},
	                    {"INSTALLDIR", "TARGETDIR", "THEGAM~1|The Game:."},
	                    {"Here", "INSTALLDIR", "."},
	                    {"Data", "Here", "Data"},
	                    {"Models", "Data", "MODELS~1|Big Models"}});
	installer.AddTable("Component", {"Component", "ComponentId", "Directory_"},
	                   {{"Main", "{1}", "INSTALLDIR"}, {"Settings", "{2}", "Data"}, {"Art", "{3}", "Models"}});
	installer.AddTable("File", {"File", "Component_", "FileName"},
	                   {{"Game.exe", "Main", "Game.exe"},
	                    {"_Constant", "Settings", constantName},
	                    {"Model1", "Art", "TREXMO~1.TMD|T-Rex model.tmd"}});
	return installer.Build();
}

const std::string kSettings = "IntConstants {\n  A = 1;\n}\n";

std::string BigFile()
{
	std::string data(100000, '\0');
	for (std::size_t i = 0; i < data.size(); ++i)
		data[i] = static_cast<char>(i * 7 + i / 251);
	return data;
}

Files CabinetFiles()
{
	return {{"Model1", BigFile()}, {"Game.exe", "program"}, {"_Constant", kSettings}};
}

std::string ReadAll(const fs::path& path)
{
	std::ifstream stream(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(stream), {}};
}

void WriteAll(const fs::path& path, const std::string& data)
{
	std::ofstream(path, std::ios::binary) << data;
}

struct TemporaryFolder
{
	TemporaryFolder() : path(fs::temp_directory_path() / "jpog_game_import_test")
	{
		fs::remove_all(path);
		fs::create_directories(path);
	}
	~TemporaryFolder() { fs::remove_all(path); }

	fs::path path;
};

// Everything in `folder`, sorted.
std::vector<std::string> List(const fs::path& folder)
{
	std::vector<std::string> files;
	if (fs::exists(folder))
		for (const auto& entry : fs::recursive_directory_iterator(folder))
			if (entry.is_regular_file())
				files.push_back(entry.path().lexically_relative(folder).generic_string());
	std::sort(files.begin(), files.end());
	return files;
}

} // namespace

TEST_SUITE("GameImport")
{
	TEST_CASE("the installer names the folder of each file")
	{
		const std::string msi = MakeInstaller();
		const auto paths = ReadInstallerPaths({msi.begin(), msi.end()});
		CHECK(paths.size() == 3);
		CHECK(paths.at("Game.exe") == "SourceDir/The Game/Game.exe");
		CHECK(paths.at("_Constant") == "SourceDir/The Game/Data/Constant.ini");
		CHECK(paths.at("Model1") == "SourceDir/The Game/Data/Big Models/T-Rex model.tmd");
	}

	TEST_CASE("a damaged installer is refused")
	{
		for (const char* name : {"..", "a/b", "a\\b"})
		{
			const std::string msi = MakeInstaller(name);
			CHECK_THROWS_AS(ReadInstallerPaths({msi.begin(), msi.end()}), std::runtime_error);
		}
		const std::string msi = MakeInstaller();
		// Without the last sector, which ends with entries that nothing needs.
		for (std::size_t size = 1; size < msi.size() - 512; size += 97)
			CHECK_THROWS(ReadInstallerPaths({msi.begin(), msi.begin() + static_cast<std::ptrdiff_t>(size)}));
	}

	TEST_CASE("the files of an image and of a folder")
	{
		const TemporaryFolder temporary;
		const std::string image = (temporary.path / "disc.iso").string();
		WriteAll(image, MakeImage({{"DATA1.CAB", "cabinet"}, {"SETUP.MSI", "installer"}}));
		const auto files = ListDiscFiles(image);
		REQUIRE(files.size() == 2);
		CHECK(files[0].name == "DATA1.CAB");
		CHECK(files[0].HasExtension(".cab"));
		CHECK_FALSE(files[0].HasExtension(".msi"));
		const auto data = ReadDiscFile(files[1]);
		CHECK(std::string(data.begin(), data.end()) == "installer");

		const auto inFolder = ListDiscFiles(temporary.path.string());
		REQUIRE(inFolder.size() == 1);
		CHECK(inFolder[0].name == "disc.iso");
		CHECK(inFolder[0].size == fs::file_size(image));

		CHECK(ListDiscFiles((temporary.path / "missing").string()).empty());
		WriteAll(temporary.path / "text", std::string(100000, 'x'));
		CHECK(ListDiscFiles((temporary.path / "text").string()).empty());
		CHECK_FALSE(IsGameDisc(temporary.path.string()));
	}

	TEST_CASE("only the folder Data is unpacked")
	{
		const TemporaryFolder temporary;
		const fs::path game = temporary.path / "game";
		const fs::path disc = temporary.path / "disc";
		fs::create_directories(disc);
		WriteAll(disc / "Data1.cab", MakeCabinet(CabinetFiles()));
		WriteAll(disc / "The Game.msi", MakeInstaller());
		const std::string image = (temporary.path / "disc.iso").string();
		WriteAll(image, MakeImage({{"DATA1.CAB", MakeCabinet(CabinetFiles())}, {"THEGAME.MSI", MakeInstaller()}}));

		for (const std::string& source : {image, disc.string()})
		{
			CAPTURE(source);
			// What is there is replaced.
			fs::create_directories(game / "Data");
			WriteAll(game / "Data" / "old", "old");
			CHECK(IsGameDisc(source));
			ImportProgress progress;
			CHECK(ImportGame(source, game.string(), progress) == "");
			CHECK(progress.percent == 100);
			CHECK(List(game) == std::vector<std::string>{"Data/Big Models/T-Rex model.tmd", "Data/Constant.ini"});
			CHECK(ReadAll(game / "Data/Constant.ini") == kSettings);
			CHECK(ReadAll(game / "Data/Big Models/T-Rex model.tmd") == BigFile());
			CHECK(HasGameData(game.string()));
			CHECK_FALSE(fs::exists(temporary.path / "game.unfinished"));
		}
	}

	TEST_CASE("a failed import leaves everything as it was")
	{
		const TemporaryFolder temporary;
		const fs::path game = temporary.path / "game";
		fs::create_directories(game / "Data");
		WriteAll(game / "Data" / "Constant.ini", "old");
		const std::string image = (temporary.path / "disc.iso").string();
		const auto check = [&](const std::string& content, bool cancel = false)
		{
			WriteAll(image, content);
			ImportProgress progress;
			progress.cancel = cancel;
			const std::string problem = ImportGame(image, game.string(), progress);
			CHECK(problem != "");
			CHECK(ReadAll(game / "Data/Constant.ini") == "old");
			CHECK(List(game).size() == 1);
			CHECK_FALSE(fs::exists(temporary.path / "game.unfinished"));
			return problem;
		};

		const std::string good = MakeImage({{"DATA1.CAB", MakeCabinet(CabinetFiles())}, {"A.MSI", MakeInstaller()}});
		CHECK(check(good, true) == "cancelled");
		Files incomplete = CabinetFiles();
		incomplete.erase(incomplete.begin());
		CHECK(check(MakeImage({{"DATA1.CAB", MakeCabinet(incomplete)}, {"A.MSI", MakeInstaller()}})) ==
		      "the disc is incomplete: 1 files are missing");
		check(MakeImage({{"DATA1.CAB", "no cabinet"}, {"A.MSI", MakeInstaller()}}));
		check(MakeImage({{"DATA1.CAB", MakeCabinet(CabinetFiles())}, {"A.MSI", "no installer"}}));
		check(MakeImage({{"DATA1.CAB", MakeCabinet(CabinetFiles())}}));
		// The image ends early; its last bytes are padding.
		for (std::size_t size = 0; size < good.size() - 2048; size += 9973)
			check(good.substr(0, size));
	}

	TEST_CASE("an image with wrong bytes is refused or unpacked, but never does harm")
	{
		const TemporaryFolder temporary;
		const fs::path game = temporary.path / "game";
		const std::string image = (temporary.path / "disc.iso").string();
		const std::string good = MakeImage({{"A.MSI", MakeInstaller()}, {"DATA1.CAB", MakeCabinet(CabinetFiles())}});
		// The folder, the installer and the headers of the cabinet.
		const std::size_t start = 16 * 2048;
		const std::size_t end = good.find("MSCF") + 300;
		std::mt19937 random(68);
		for (int round = 0; round < 300; ++round)
		{
			CAPTURE(round);
			std::string bad = good;
			for (int i = 0; i < 4; ++i)
				bad[start + random() % (end - start)] = static_cast<char>(random());
			WriteAll(image, bad);
			ImportProgress progress;
			ImportGame(image, game.string(), progress);
			for (const auto& entry : fs::directory_iterator(temporary.path))
				CHECK((entry.path() == game || entry.path() == image));
		}
	}

	// By hand, as it writes 490 MB: jpog_tests --no-skip --test-case="*the real disc*"
	TEST_CASE("the real disc gives the same files as its installer" * doctest::skip())
	{
		const fs::path original = JPOG_ORIGINAL_DIR;
		std::string image;
		if (fs::exists(original))
			for (const auto& entry : fs::directory_iterator(original))
				if (entry.path().extension() == ".iso")
					image = entry.path().string();
		if (image.empty())
		{
			MESSAGE("no disc image in original_game");
			return;
		}
		const TemporaryFolder temporary;
		const fs::path game = temporary.path / "game";
		ImportProgress progress;
		REQUIRE(ImportGame(image, game.string(), progress) == "");
		const auto files = List(game / "Data");
		CHECK(files.size() == 2368);
		CHECK(files == List(original / "Data"));
		std::size_t different = 0;
		for (const std::string& file : files)
			different += ReadAll(game / "Data" / file) != ReadAll(original / "Data" / file);
		CHECK(different == 0);
	}
}
