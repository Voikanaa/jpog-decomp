#pragma once

// Unit files for the tests, in a folder that looks like the game's. Needs a TestGameKernel.

#include "render/GameFiles.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <filesystem>
#include <string>

namespace jpog::test
{

inline Toshi::TPCString Pooled(const char* text)
{
	return Toshi::TSystem::GetCStringPool()->Get(text);
}

inline void SetGameFolder(const std::filesystem::path& folder)
{
	Toshi::TFileManager::GetFileManager()->FindFileSystem("local")->SetPrefix(folder.string().c_str());
}

inline void WriteUnit(const TemporaryFolder& folder, const char* name, const std::string& text)
{
	std::filesystem::create_directories(folder.Get() / "Data/Units");
	folder.Write((std::string("Data/Units/") + name).c_str(), Bytes(text.begin(), text.end()));
}

} // namespace jpog::test
