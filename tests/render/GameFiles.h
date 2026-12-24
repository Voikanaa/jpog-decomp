#pragma once

// Made up files, and file managers for tests that load files of a folder as "local:<name>".

#include "render/OriginalRender.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/file/TNativeFile.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <string>
#include <system_error>
#include <vector>

namespace jpog::test
{

using Bytes = std::vector<unsigned char>;

template <class T> void Append(Bytes& bytes, const T& value)
{
	const auto* data = reinterpret_cast<const unsigned char*>(&value);
	bytes.insert(bytes.end(), data, data + sizeof(T));
}

// A folder for made up files that is deleted again.
class TemporaryFolder
{
public:
	explicit TemporaryFolder(const std::string& name)
	    : m_oPath(std::filesystem::temp_directory_path() / (name + "_" + std::to_string(std::random_device()())))
	{
		std::filesystem::create_directories(m_oPath);
	}
	~TemporaryFolder()
	{
		std::error_code error;
		std::filesystem::remove_all(m_oPath, error);
	}
	void Write(const char* name, const Bytes& bytes) const
	{
		std::ofstream file(m_oPath / name, std::ios::binary);
		file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	}
	const std::filesystem::path& Get() const { return m_oPath; }

private:
	std::filesystem::path m_oPath;
};

// Our file manager with one file system, "local".
class LocalFiles
{
public:
	explicit LocalFiles(const std::filesystem::path& folder)
	    : m_pManager(std::make_unique<Toshi::TFileManager>()),
	      m_pLocal(std::make_unique<Toshi::TNativeFileSystem>("local"))
	{
		m_pLocal->SetPrefix(folder.string().c_str());
	}
	~LocalFiles()
	{
		m_pLocal.reset();
		m_pManager.reset();
	}

private:
	std::unique_ptr<Toshi::TFileManager> m_pManager;
	std::unique_ptr<Toshi::TNativeFileSystem> m_pLocal;
};

#if JPOG_HAS_ORIGINAL_MODULES

// The same in the original kernel, which the original DLLs use.
class OriginalLocalFiles
{
public:
	explicit OriginalLocalFiles(const std::filesystem::path& folder)
	{
		const Toshi::TCString prefix(folder.string().c_str());
		Original<Method<void>>("??0TFileManager@Toshi@@QAE@XZ")(m_aManager);
		Original<Method<void, const char*>>("??0TNativeFileSystem@Toshi@@QAE@PBD@Z")(m_aLocal, "local");
		Original<Method<void, const Toshi::TCString*>>("?SetPrefix@TFileSystem@Toshi@@UAEXABVTCString@2@@Z")(m_aLocal,
		                                                                                                     &prefix);
	}
	~OriginalLocalFiles()
	{
		OriginalModule::Kernel().Get<Method<void>>("??1TNativeFileSystem@Toshi@@UAE@XZ")(m_aLocal);
		OriginalModule::Kernel().Get<Method<void>>("??1TFileManager@Toshi@@QAE@XZ")(m_aManager);
	}

	OriginalLocalFiles(const OriginalLocalFiles&) = delete;
	OriginalLocalFiles& operator=(const OriginalLocalFiles&) = delete;

private:
	alignas(void*) unsigned char m_aManager[sizeof(Toshi::TFileManager)];
	alignas(void*) unsigned char m_aLocal[sizeof(Toshi::TNativeFileSystem)];
};

#endif

} // namespace jpog::test
