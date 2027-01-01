#include "shell/DiscFiles.h"

#include <cstring>
#include <filesystem>
#include <fstream>

namespace jpog::shell
{

namespace
{

constexpr std::size_t kSectorSize = 2048;
// The volume descriptors of ISO 9660 start here, one for each sector.
constexpr std::uint32_t kFirstDescriptor = 16;
constexpr unsigned char kPrimaryDescriptor = 1;
constexpr unsigned char kLastDescriptor = 255;
constexpr std::size_t kRootRecord = 156;
// A folder with more than this is no game disc.
constexpr std::uint32_t kMaxFolderSize = 1024 * 1024;

// A record of a folder: its length, then at these places the first sector, the size, the flags and the name.
constexpr std::size_t kRecordSector = 2;
constexpr std::size_t kRecordSize = 10;
constexpr std::size_t kRecordFlags = 25;
constexpr std::size_t kRecordNameLength = 32;
constexpr std::size_t kRecordName = 33;
constexpr unsigned char kFolderFlag = 2;

std::uint32_t ReadU32(const char* data)
{
	const auto* bytes = reinterpret_cast<const unsigned char*>(data);
	return bytes[0] | bytes[1] << 8 | bytes[2] << 16 | static_cast<std::uint32_t>(bytes[3]) << 24;
}

bool ReadAt(std::ifstream& stream, std::uint64_t offset, char* data, std::size_t size)
{
	stream.clear();
	stream.seekg(static_cast<std::streamoff>(offset));
	stream.read(data, static_cast<std::streamsize>(size));
	return static_cast<std::size_t>(stream.gcount()) == size;
}

std::vector<DiscFile> ListImage(const std::string& image)
{
	std::ifstream stream(std::filesystem::path(image), std::ios::binary);
	char sector[kSectorSize];
	for (std::uint32_t index = kFirstDescriptor;; ++index)
	{
		if (!ReadAt(stream, std::uint64_t{index} * kSectorSize, sector, kSectorSize) ||
		    std::memcmp(sector + 1, "CD001", 5) != 0)
			return {};
		const auto type = static_cast<unsigned char>(sector[0]);
		if (type == kPrimaryDescriptor)
			break;
		if (type == kLastDescriptor)
			return {};
	}

	const std::uint32_t size = ReadU32(sector + kRootRecord + kRecordSize);
	if (size > kMaxFolderSize)
		return {};
	std::vector<char> folder(size);
	if (!ReadAt(stream, std::uint64_t{ReadU32(sector + kRootRecord + kRecordSector)} * kSectorSize, folder.data(),
	            size))
		return {};

	std::vector<DiscFile> files;
	std::size_t position = 0;
	while (position < size)
	{
		const char* record = folder.data() + position;
		const std::size_t length = static_cast<unsigned char>(*record);
		if (length == 0)
		{
			// Records don't cross sectors: the next one starts in the next sector.
			position = (position / kSectorSize + 1) * kSectorSize;
			continue;
		}
		if (length <= kRecordName || length > size - position)
			break;
		const std::size_t nameLength = static_cast<unsigned char>(record[kRecordNameLength]);
		if (kRecordName + nameLength > length)
			break;
		if ((record[kRecordFlags] & kFolderFlag) == 0)
		{
			const std::string name(record + kRecordName, nameLength);
			// Without the version: "DATA1.CAB;1".
			files.push_back({name.substr(0, name.find(';')), image,
			                 std::uint64_t{ReadU32(record + kRecordSector)} * kSectorSize,
			                 ReadU32(record + kRecordSize)});
		}
		position += length;
	}
	return files;
}

} // namespace

bool DiscFile::HasExtension(const std::string& extension) const
{
	if (name.size() < extension.size())
		return false;
	const std::size_t start = name.size() - extension.size();
	for (std::size_t i = 0; i < extension.size(); ++i)
	{
		const char letter = name[start + i];
		if ((letter >= 'A' && letter <= 'Z' ? letter - 'A' + 'a' : letter) != extension[i])
			return false;
	}
	return true;
}

std::vector<DiscFile> ListDiscFiles(const std::string& disc)
{
	namespace fs = std::filesystem;
	std::error_code error;
	if (!fs::is_directory(disc, error))
		return ListImage(disc);

	std::vector<DiscFile> files;
	for (fs::directory_iterator entry(disc, error), end; !error && entry != end; entry.increment(error))
	{
		std::error_code ignored;
		if (entry->is_regular_file(ignored))
			files.push_back({entry->path().filename().string(), entry->path().string(), 0, entry->file_size(ignored)});
	}
	return files;
}

std::vector<char> ReadDiscFile(const DiscFile& file)
{
	std::ifstream stream(std::filesystem::path(file.path), std::ios::binary);
	std::error_code error;
	// A damaged image can claim any size.
	if (!stream || file.offset + file.size > std::filesystem::file_size(file.path, error) || error)
		return {};
	std::vector<char> data(static_cast<std::size_t>(file.size));
	if (!ReadAt(stream, file.offset, data.data(), data.size()))
		return {};
	return data;
}

} // namespace jpog::shell
