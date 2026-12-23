#pragma once

#include "common/abi.h"

namespace Toshi
{

class TFreeList;

// A texture in Direct3D 8 (TRenderD3DInterface.dll). Declaration only so far: the free list the game sizes at
// startup.
class TTextureResourceHAL
{
public:
	static TFreeList& TSTDCALL GetFreeList();
};

} // namespace Toshi
