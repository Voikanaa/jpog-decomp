#pragma once

#include <map>
#include <string>
#include <vector>

namespace jpog::shell
{

// Where the installer (`msi`, the content of an .msi file) puts each file: from the file's name in the
// cabinet to its path, for example "SourceDir/Program Files/.../Data/Constant.ini". Throws
// std::runtime_error if the installer can't be read.
std::map<std::string, std::string> ReadInstallerPaths(const std::vector<char>& msi);

} // namespace jpog::shell
