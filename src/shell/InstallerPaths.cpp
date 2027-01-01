#include "shell/InstallerPaths.h"

#include <compoundfilereader.h>
#include <cstdint>
#include <stdexcept>

// An .msi file is a database in a compound file (a small file system): each table is a stream, and all
// text is in the streams _StringPool (lengths) and _StringData. docs/formats/installer.md describes it.
namespace jpog::shell
{

namespace
{

constexpr int kMaxFolderDepth = 64;
constexpr std::size_t kMaxSectorSize = 4096;

// Column types.
constexpr unsigned kStringColumn = 0x0800;
constexpr unsigned kBinaryColumn = 0x0900;
constexpr unsigned kNullable = 0x1000;
constexpr unsigned kColumnSize = 0x00FF;

std::uint32_t ReadNumber(const std::vector<char>& data, std::size_t offset, std::size_t size)
{
	if (offset + size > data.size())
		throw std::runtime_error("the installer's tables are damaged");
	std::uint32_t value = 0;
	for (std::size_t i = 0; i < size; ++i)
		value |= static_cast<std::uint32_t>(static_cast<unsigned char>(data[offset + i])) << (8 * i);
	return value;
}

// Stream names hold two characters in one; tables start with a mark, here "!".
std::string DecodeStreamName(const CFB::COMPOUND_FILE_ENTRY& entry)
{
	constexpr char kLetters[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._";
	std::string name;
	for (const std::uint16_t letter : entry.name)
	{
		if (letter == 0)
			break;
		if (letter == 0x4840)
			name += '!';
		else if (letter >= 0x3800 && letter < 0x4800)
		{
			name += kLetters[(letter - 0x3800) & 0x3F];
			name += kLetters[(letter - 0x3800) >> 6];
		}
		else if (letter >= 0x4800 && letter < 0x4840)
			name += kLetters[letter - 0x4800];
		else
			name += letter < 0x80 ? static_cast<char>(letter) : '?';
	}
	return name;
}

class InstallerDatabase
{
public:
	explicit InstallerDatabase(std::vector<char> msi)
	{
		// The reader only checks where an entry begins, so a file that ends within one needs whole sectors.
		msi.resize((msi.size() + kMaxSectorSize - 1) / kMaxSectorSize * kMaxSectorSize);
		const CFB::CompoundFileReader reader(msi.data(), msi.size());
		ReadStreams(reader, msi.size());
		ReadStrings();
		const Table columns =
		    ReadRows("_Columns", {{"Table", kStringColumn}, {"Number", 2}, {"Name", kStringColumn}, {"Type", 2}});
		// The rows are in the order of the columns. Numbers are stored with their highest bit flipped.
		for (const auto& row : columns)
			m_columns[row[0].text].push_back({row[2].text, row[3].number ^ 0x8000});
	}

	// The text in `columns` of each row.
	std::vector<std::vector<std::string>> Read(const std::string& table, const std::vector<std::string>& columns) const
	{
		const auto found = m_columns.find(table);
		if (found == m_columns.end())
			throw std::runtime_error("the installer has no table " + table);
		std::vector<std::size_t> places;
		for (const std::string& name : columns)
		{
			std::size_t place = 0;
			while (place < found->second.size() && found->second[place].name != name)
				++place;
			if (place == found->second.size())
				throw std::runtime_error("the installer's table " + table + " has no column " + name);
			places.push_back(place);
		}
		std::vector<std::vector<std::string>> result;
		for (const auto& row : ReadRows(table, found->second))
		{
			std::vector<std::string> texts;
			for (const std::size_t place : places)
				texts.push_back(row[place].text);
			result.push_back(std::move(texts));
		}
		return result;
	}

private:
	struct Column
	{
		std::string name;
		unsigned type;
	};
	struct Cell
	{
		std::uint32_t number = 0;
		std::string text;
	};
	using Table = std::vector<std::vector<Cell>>;

	void ReadStreams(const CFB::CompoundFileReader& reader, std::size_t fileSize)
	{
		// All streams of a database are in the root, so a walk through the entries finds them. The
		// reader throws after the last one.
		const std::size_t count = fileSize / sizeof(CFB::COMPOUND_FILE_ENTRY);
		for (std::size_t i = 1; i < count; ++i)
		{
			const CFB::COMPOUND_FILE_ENTRY* entry = nullptr;
			try
			{
				entry = reader.GetEntry(i);
			}
			catch (const CFB::CFBException&)
			{
				break;
			}
			if (!reader.IsStream(entry))
				continue;
			const std::string name = DecodeStreamName(*entry);
			// Only tables: the other streams are pictures and programs of the installer.
			if (name.empty() || name[0] != '!' || entry->size > fileSize)
				continue;
			std::vector<char> data(static_cast<std::size_t>(entry->size));
			if (!data.empty())
				reader.ReadFile(entry, 0, data.data(), data.size());
			m_streams[name.substr(1)] = std::move(data);
		}
	}

	const std::vector<char>& Stream(const std::string& name) const
	{
		const auto found = m_streams.find(name);
		if (found == m_streams.end())
			throw std::runtime_error("the installer has no stream " + name);
		return found->second;
	}

	void ReadStrings()
	{
		const std::vector<char>& pool = Stream("_StringPool");
		const std::vector<char>& data = Stream("_StringData");
		// The first entry is the code page, and in the highest bit the size of a reference to a string.
		m_referenceSize = (ReadNumber(pool, 0, 4) & 0x80000000) != 0 ? 3 : 2;
		m_strings.emplace_back();
		std::size_t position = 0;
		for (std::size_t offset = 4; offset + 4 <= pool.size(); offset += 4)
		{
			std::size_t length = ReadNumber(pool, offset, 2);
			const std::uint32_t uses = ReadNumber(pool, offset + 2, 2);
			if (length == 0 && uses != 0)
			{
				// Text of 64 KB or more: the length is in the next entry, its upper half here.
				offset += 4;
				length = uses << 16 | ReadNumber(pool, offset, 2);
			}
			if (length > data.size() - position)
				throw std::runtime_error("the installer's text is damaged");
			m_strings.emplace_back(data.data() + position, length);
			position += length;
		}
	}

	std::size_t SizeOf(const Column& column) const
	{
		if ((column.type & ~kNullable) == kBinaryColumn)
			return 2;
		if ((column.type & kStringColumn) != 0)
			return m_referenceSize;
		return (column.type & kColumnSize) <= 2 ? 2 : 4;
	}

	// A table holds all rows of its first column, then all of the second, and so on.
	Table ReadRows(const std::string& name, const std::vector<Column>& columns) const
	{
		const std::vector<char>& data = Stream(name);
		std::size_t rowSize = 0;
		for (const Column& column : columns)
			rowSize += SizeOf(column);
		const std::size_t count = data.size() / rowSize;
		Table rows(count, std::vector<Cell>(columns.size()));
		std::size_t offset = 0;
		for (std::size_t place = 0; place < columns.size(); ++place)
		{
			const std::size_t size = SizeOf(columns[place]);
			const bool isText =
			    (columns[place].type & kStringColumn) != 0 && (columns[place].type & ~kNullable) != kBinaryColumn;
			for (std::size_t row = 0; row < count; ++row, offset += size)
			{
				Cell& cell = rows[row][place];
				cell.number = ReadNumber(data, offset, size);
				if (!isText)
					continue;
				if (cell.number >= m_strings.size())
					throw std::runtime_error("the installer's tables are damaged");
				cell.text = m_strings[cell.number];
			}
		}
		return rows;
	}

	std::map<std::string, std::vector<char>> m_streams;
	std::vector<std::string> m_strings;
	std::size_t m_referenceSize = 2;
	std::map<std::string, std::vector<Column>> m_columns;
};

// Names are "short|long"; folders also "target:source".
std::string LongName(const std::string& names)
{
	const std::string target = names.substr(0, names.find(':'));
	const std::string name = target.substr(target.find('|') + 1);
	// The name becomes a part of a path: it must not lead out of its folder.
	if (name == ".." || name.find_first_of("/\\") != std::string::npos)
		throw std::runtime_error("the installer has the unusable name " + name);
	return name;
}

} // namespace

std::map<std::string, std::string> ReadInstallerPaths(const std::vector<char>& msi)
{
	const InstallerDatabase database(msi);

	struct Folder
	{
		std::string parent;
		std::string name;
	};
	std::map<std::string, Folder> folders;
	for (const auto& row : database.Read("Directory", {"Directory", "Directory_Parent", "DefaultDir"}))
		folders[row[0]] = {row[1], LongName(row[2])};
	std::map<std::string, std::string> folderOfComponent;
	for (const auto& row : database.Read("Component", {"Component", "Directory_"}))
		folderOfComponent[row[0]] = row[1];

	std::map<std::string, std::string> paths;
	for (const auto& row : database.Read("File", {"File", "Component_", "FileName"}))
	{
		std::string path = LongName(row[2]);
		std::string folder = folderOfComponent[row[1]];
		for (int depth = 0; !folder.empty(); ++depth)
		{
			const auto found = folders.find(folder);
			if (found == folders.end() || depth == kMaxFolderDepth)
				throw std::runtime_error("the installer's folders are damaged");
			// "." is the parent folder itself.
			if (found->second.name != ".")
				path = found->second.name + "/" + path;
			folder = found->second.parent == folder ? std::string() : found->second.parent;
		}
		paths[row[0]] = path;
	}
	return paths;
}

} // namespace jpog::shell
