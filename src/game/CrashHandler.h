#pragma once

#include <filesystem>
#include <optional>

// What happens when the game crashes. Not part of the original.
namespace jpog
{

// From now on a crash writes a report to the folder "crashes" in the working directory: a text with the exception,
// the calls that led to it, the system and the DLLs, and a memory dump for a debugger. Only the newest reports are
// kept. Then the program ends, and starts again only to tell the player (GetCrashToReport).
void InstallCrashHandler();

// The text of the crash that this program was started to tell about; nothing if it was started normally. Waits until
// the program that crashed has ended, as its picture may still fill the screen.
std::optional<std::filesystem::path> GetCrashToReport();
void ShowCrashMessage(const std::filesystem::path& report);

} // namespace jpog
