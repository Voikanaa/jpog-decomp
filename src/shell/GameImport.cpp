#include "shell/GameImport.h"

#include "shell/DiscFiles.h"
#include "shell/GameData.h"
#include "shell/InstallerPaths.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <mspack/mspack.h>
#include <stdexcept>

namespace jpog::shell
{

namespace
{

namespace fs = std::filesystem;

// libmspack's access to files. It reads only the cabinet, where it lies on the disc (in the middle of
// an ISO), and writes the unpacked files.
struct CabinetSystem : mspack_system
{
	explicit CabinetSystem(const DiscFile& cabinet);

	const DiscFile& cabinet;
	bool writeFailed = false;
};

struct CabinetStream
{
	CabinetSystem& system;
	std::fstream stream;
	bool writing;
	std::int64_t position = 0;
};

CabinetStream& ToStream(mspack_file* file)
{
	return *reinterpret_cast<CabinetStream*>(file);
}

mspack_file* Open(mspack_system* self, const char* name, int mode)
{
	auto& system = static_cast<CabinetSystem&>(*self);
	const bool writing = mode == MSPACK_SYS_OPEN_WRITE;
	if (!writing && mode != MSPACK_SYS_OPEN_READ)
		return nullptr;
	auto file = std::make_unique<CabinetStream>(CabinetStream{system, {}, writing});
	file->stream.open(fs::path(writing ? std::string(name) : system.cabinet.path),
	                  std::ios::binary | (writing ? std::ios::out | std::ios::trunc : std::ios::in));
	if (!writing)
		file->stream.seekg(static_cast<std::streamoff>(system.cabinet.offset));
	if (!file->stream)
		return nullptr;
	return reinterpret_cast<mspack_file*>(file.release());
}

void Close(mspack_file* file)
{
	const std::unique_ptr<CabinetStream> stream(&ToStream(file));
	if (stream->writing && !stream->stream.flush())
		stream->system.writeFailed = true;
}

int Read(mspack_file* file, void* buffer, int size)
{
	CabinetStream& stream = ToStream(file);
	const std::int64_t left = static_cast<std::int64_t>(stream.system.cabinet.size) - stream.position;
	const std::int64_t wanted = std::clamp<std::int64_t>(size, 0, std::max<std::int64_t>(left, 0));
	stream.stream.read(static_cast<char*>(buffer), static_cast<std::streamsize>(wanted));
	if (stream.stream.gcount() != wanted)
		return -1;
	stream.position += wanted;
	return static_cast<int>(wanted);
}

int Write(mspack_file* file, void* buffer, int size)
{
	CabinetStream& stream = ToStream(file);
	if (!stream.stream.write(static_cast<const char*>(buffer), size))
		return -1;
	stream.position += size;
	return size;
}

int Seek(mspack_file* file, off_t offset, int mode)
{
	CabinetStream& stream = ToStream(file);
	const auto size = static_cast<std::int64_t>(stream.system.cabinet.size);
	std::int64_t target = offset;
	if (mode == MSPACK_SYS_SEEK_CUR)
		target += stream.position;
	else if (mode == MSPACK_SYS_SEEK_END)
		target += size;
	if (stream.writing || target < 0 || target > size)
		return -1;
	stream.stream.clear();
	stream.stream.seekg(static_cast<std::streamoff>(stream.system.cabinet.offset) + target);
	stream.position = target;
	return stream.stream ? 0 : -1;
}

off_t Tell(mspack_file* file)
{
	return static_cast<off_t>(ToStream(file).position);
}

// What it has to say also comes back as an error code.
void Message(mspack_file*, const char*, ...)
{
}

void* Allocate(mspack_system*, std::size_t size)
{
	return std::malloc(size);
}

void Free(void* memory)
{
	std::free(memory);
}

void Copy(void* source, void* target, std::size_t size)
{
	std::memcpy(target, source, size);
}

CabinetSystem::CabinetSystem(const DiscFile& cabinet) : mspack_system{}, cabinet(cabinet)
{
	open = &Open;
	close = &Close;
	read = &Read;
	write = &Write;
	seek = &Seek;
	tell = &Tell;
	message = &Message;
	alloc = &Allocate;
	free = &Free;
	copy = &Copy;
	null_ptr = nullptr;
}

// An open cabinet.
class Cabinet
{
public:
	explicit Cabinet(const DiscFile& file) : m_system(file)
	{
		if (file.size > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()))
			throw std::runtime_error(file.name + " is too large");
		m_reader = mspack_create_cab_decompressor(&m_system);
		if (m_reader == nullptr)
			throw std::runtime_error("no memory for reading " + file.name);
		m_content = m_reader->open(m_reader, file.name.c_str());
		if (m_content == nullptr)
		{
			mspack_destroy_cab_decompressor(m_reader);
			throw std::runtime_error("can't read " + file.name);
		}
	}
	~Cabinet()
	{
		m_reader->close(m_reader, m_content);
		mspack_destroy_cab_decompressor(m_reader);
	}
	Cabinet(const Cabinet&) = delete;
	Cabinet& operator=(const Cabinet&) = delete;

	mscabd_file* Files() const { return m_content->files; }

	void Unpack(mscabd_file* file, const std::string& path)
	{
		const int error = m_reader->extract(m_reader, file, path.c_str());
		if (error == MSPACK_ERR_OPEN || error == MSPACK_ERR_WRITE || m_system.writeFailed)
			throw std::runtime_error("can't write " + path + " (is the disk full?)");
		if (error != MSPACK_ERR_OK)
			throw std::runtime_error("the disc is damaged: can't unpack " + fs::path(path).filename().string());
	}

private:
	CabinetSystem m_system;
	mscab_decompressor* m_reader = nullptr;
	mscabd_cabinet* m_content = nullptr;
};

// The path from the folder Data on, or "" for a file outside it.
std::string PathInData(const std::string& path)
{
	const std::size_t data = path.find("/Data/");
	return data == std::string::npos ? std::string() : path.substr(data + 1);
}

// The installer and the cabinets on the disc.
struct DiscContent
{
	DiscFile installer;
	std::vector<DiscFile> cabinets;
};

DiscContent FindInstaller(const std::string& disc)
{
	DiscContent content;
	for (const DiscFile& file : ListDiscFiles(disc))
	{
		if (file.HasExtension(".msi"))
			content.installer = file;
		else if (file.HasExtension(".cab"))
			content.cabinets.push_back(file);
	}
	return content;
}

// Returns false if the user cancelled.
bool Unpack(const std::string& disc, const std::string& folder, ImportProgress& progress)
{
	const DiscContent content = FindInstaller(disc);
	if (content.installer.path.empty() || content.cabinets.empty())
		throw std::runtime_error("no installer of the game in " + disc);
	const std::vector<char> installer = ReadDiscFile(content.installer);
	if (installer.empty())
		throw std::runtime_error("can't read " + content.installer.name);

	std::map<std::string, std::string> wanted;
	for (const auto& [name, path] : ReadInstallerPaths(installer))
	{
		const std::string inData = PathInData(path);
		if (!inData.empty())
			wanted[name] = inData;
	}

	std::vector<std::unique_ptr<Cabinet>> cabinets;
	std::uint64_t total = 0;
	for (const DiscFile& file : content.cabinets)
	{
		cabinets.push_back(std::make_unique<Cabinet>(file));
		for (const mscabd_file* entry = cabinets.back()->Files(); entry != nullptr; entry = entry->next)
			if (wanted.contains(entry->filename))
				total += entry->length;
	}

	std::uint64_t done = 0;
	for (const auto& cabinet : cabinets)
		for (mscabd_file* entry = cabinet->Files(); entry != nullptr; entry = entry->next)
		{
			const auto found = wanted.find(entry->filename);
			if (found == wanted.end())
				continue;
			if (progress.cancel)
				return false;
			const std::string path = folder + "/" + found->second;
			std::error_code error;
			fs::create_directories(fs::path(path).parent_path(), error);
			cabinet->Unpack(entry, path);
			done += entry->length;
			progress.percent = total == 0 ? 0 : static_cast<int>(done * 100 / total);
			wanted.erase(found);
		}
	if (!wanted.empty())
		throw std::runtime_error("the disc is incomplete: " + std::to_string(wanted.size()) + " files are missing");
	if (!HasGameData(folder))
		throw std::runtime_error("the disc holds no Data/Constant.ini");
	return true;
}

} // namespace

bool IsGameDisc(const std::string& disc)
{
	const DiscContent content = FindInstaller(disc);
	return !content.installer.path.empty() && !content.cabinets.empty();
}

std::string ImportGame(const std::string& disc, const std::string& folder, ImportProgress& progress)
{
	const std::string unfinished = folder + ".unfinished";
	std::error_code error;
	fs::remove_all(unfinished, error);
	std::string problem;
	try
	{
		if (Unpack(disc, unfinished, progress))
		{
			fs::remove_all(folder);
			fs::rename(unfinished, folder);
			return {};
		}
		problem = "cancelled";
	}
	catch (const std::exception& exception)
	{
		problem = exception.what();
	}
	fs::remove_all(unfinished, error);
	return problem;
}

} // namespace jpog::shell
