#pragma once

#include "common/abi.h"
#include "toshi/kernel/strings/TCString.h"

// The names of the game's material libraries and the choice of their `.tml` files (SimJP.exe, there
// part of ARootTask; separate here so that it can be tested without the engine).
class AMaterialLibraryFiles
{
public:
	static constexpr int COUNT = 26;

	static const char* TSTDCALL GetName(int library);
	// The index of a library by name (case-sensitive), or COUNT.
	static int TSTDCALL Find(const char* name);
	// Whether ARootTask loads the library's `.tml` (not for particles, terrain and decals).
	static bool TSTDCALL IsManaged(int library);
	// The library's file in data/matlibs, preferring the model quality's variant (0 `_lo`, 1 `_md`,
	// 2 `_hi`, anything else none) and, for 16-bit textures, the "16" variants: name+quality+"16",
	// name+"16", name+quality, name. The last one is returned even if it does not exist.
	static Toshi::TCString TSTDCALL Choose(int library, int modelQuality, bool use16, bool (*exists)(const char* path));
};
