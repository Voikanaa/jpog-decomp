#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace jpog::shell
{

// A file on the game disc: `size` bytes at `offset` of the file `path`.
struct DiscFile
{
	std::string name;
	std::string path;
	std::uint64_t offset = 0;
	std::uint64_t size = 0;

	// `extension` in lower case, with the dot.
	bool HasExtension(const std::string& extension) const;
};

// The files in the root of the game disc: `disc` is an ISO file, or the folder of a disc in the drive
// or a mounted image. Empty if it is neither. The names of an ISO are its short ones ("DATA1.CAB").
std::vector<DiscFile> ListDiscFiles(const std::string& disc);

// The whole file, or an empty vector on failure.
std::vector<char> ReadDiscFile(const DiscFile& file);

} // namespace jpog::shell
