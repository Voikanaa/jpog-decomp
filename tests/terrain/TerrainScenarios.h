#pragma once

#include <string>

namespace Toshi
{
class TKernelInterface;
}

namespace jpog::test
{

// Uses all functions of the terrain and its height field and logs the results. `folder` is the kernel's working
// folder.
void LogTerrain(Toshi::TKernelInterface& kernel, const std::string& folder);

} // namespace jpog::test
