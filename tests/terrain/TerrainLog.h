#pragma once

#include <string>
#include <vector>

namespace jpog::test
{

// The results of the terrain comparison: many numbers become one line with a hash.
void Log(const char* format, ...);
void LogValue(const char* name, float value);
void LogValues(const char* name, const std::vector<float>& values);
void LogFile(const char* name, const std::string& path);

} // namespace jpog::test
