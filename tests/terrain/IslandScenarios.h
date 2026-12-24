#pragma once

#include <string>

namespace jpog::test
{

// Uses all functions of the island generator and logs the results. `folder` is the kernel's
// working folder, which has a folder Data.
void LogIslandGeneration(const std::string& folder);

} // namespace jpog::test
