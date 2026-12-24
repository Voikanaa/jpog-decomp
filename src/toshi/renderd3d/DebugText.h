#pragma once

#include "toshi/render/TDebugText.h"

namespace Toshi
{
class TRenderD3DInterface;
}

namespace jpog
{

// The debug text of the Direct3D renderer: white Arial, drawn over everything. Strings of AddString are listed from
// the top. Release it with Destroy.
Toshi::TDebugText* CreateDebugText(Toshi::TRenderD3DInterface& renderer);

} // namespace jpog
