#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace jpog
{

// Translates a vertex or pixel shader of version 1.0 to 1.4 from text to what Direct3D 8 wants, as D3DX does. The
// shaders in the shader DLLs are written this way: one instruction per line, "vs.1.1" or "ps.1.1" first, comments
// after ";" or "//". Empty if the text has a mistake.
std::vector<std::uint32_t> AssembleShader(std::string_view source);

} // namespace jpog
