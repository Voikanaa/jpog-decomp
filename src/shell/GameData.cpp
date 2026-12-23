#include "shell/GameData.h"

#include "platform/System.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"

namespace jpog::shell
{

namespace
{

constexpr const char* kFolderFile = "game_folder.txt";

} // namespace

bool HasGameData(const std::string& folder)
{
	if (folder.empty())
		return false;
	void* file = platform::FileOpen((folder + "/Data/Constant.ini").c_str(), platform::FileAccess::Read, false);
	if (file == platform::FileInvalid())
		return false;
	platform::FileClose(file);
	return true;
}

std::string LoadGameFolder(const std::string& userFolder)
{
	void* file = platform::FileOpen((userFolder + kFolderFile).c_str(), platform::FileAccess::Read, false);
	if (file == platform::FileInvalid())
		return {};
	std::string folder;
	char buffer[512];
	int size = 0;
	while (platform::FileRead(file, buffer, sizeof(buffer), size) && size > 0)
		folder.append(buffer, static_cast<std::size_t>(size));
	platform::FileClose(file);
	return HasGameData(folder) ? folder : std::string();
}

bool SaveGameFolder(const std::string& userFolder, const std::string& folder)
{
	void* file = platform::FileOpen((userFolder + kFolderFile).c_str(), platform::FileAccess::Write, true);
	if (file == platform::FileInvalid())
		return false;
	const int size = static_cast<int>(folder.size());
	int written = 0;
	const bool ok = platform::FileWrite(file, folder.data(), size, written) && written == size;
	platform::FileClose(file);
	return ok;
}

void UseGameFolder(const std::string& folder)
{
	Toshi::TFileManager::GetFileManager()->FindFileSystem("local")->SetPrefix(folder.c_str());
}

int CountGameSettings()
{
	PPropertyReader reader;
	PProperties groups;
	if (!reader.Load("Data/Constant.ini", groups))
		return 0;
	int count = 0;
	for (auto group = groups.Begin(); group != groups.End(); ++group)
		if (const PProperties* settings = group->GetValue()->GetProperties())
			count += settings->GetPropertyCount();
	return count;
}

} // namespace jpog::shell
