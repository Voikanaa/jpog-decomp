#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace jpog::test
{

// The results of the terrain comparison: many numbers become one line with a hash.
void Log(const char* format, ...);
void LogValue(const char* name, float value);
void LogValues(const char* name, const std::vector<float>& values);
void LogBytes(const char* name, const void* data, std::size_t size);
// With `undefinedAt`, the four bytes there count as 0: the original writes whatever its memory had.
void LogFile(const char* name, const std::string& path, std::size_t undefinedAt = std::string::npos);

} // namespace jpog::test
