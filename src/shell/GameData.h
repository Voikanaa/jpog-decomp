#pragma once

#include <string>

// The folder of the user's own installed game. The shell only reads it. Paths are UTF-8; on Windows
// the file layer takes them as they are because jpog.manifest makes UTF-8 the program's code page.
namespace jpog::shell
{

// True if `folder` holds the game: it has a Data/Constant.ini.
bool HasGameData(const std::string& folder);

// The folder the user chose earlier, or "" if there is none or it no longer holds the game. It is
// kept in game_folder.txt in `userFolder`, which ends with a separator (SDL_GetPrefPath).
std::string LoadGameFolder(const std::string& userFolder);
bool SaveGameFolder(const std::string& userFolder, const std::string& folder);

// Makes the kernel open the game's paths ("Data/...") in `folder`. Needs a TKernelInterface.
void UseGameFolder(const std::string& folder);

// The number of settings in Data/Constant.ini, read through the kernel's file system; 0 on failure.
int CountGameSettings();

} // namespace jpog::shell
