#pragma once

// File managers for tests that load files of a folder as "local:<name>".

#include "render/OriginalRender.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/file/TNativeFile.h"

#include <filesystem>
#include <memory>

namespace jpog::test
{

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
