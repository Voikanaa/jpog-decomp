#pragma once

#include <atomic>
#include <string>

namespace jpog::shell
{

// Shared with the thread that runs ImportGame.
struct ImportProgress
{
	std::atomic<int> percent = 0;
	std::atomic<bool> cancel = false;
};

// True if `disc` is the user's own game disc: an ISO file, or the folder of a disc in the drive.
bool IsGameDisc(const std::string& disc);

// Unpacks the folder Data of the disc's installer to `folder`/Data; nothing else, no program. `folder`
// is replaced as a whole, and only once everything is unpacked. Returns what went wrong, or "".
std::string ImportGame(const std::string& disc, const std::string& folder, ImportProgress& progress);

} // namespace jpog::shell
