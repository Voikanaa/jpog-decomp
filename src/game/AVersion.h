#pragma once

#include "common/abi.h"

// The version of the game (SimJP.exe).
namespace AVersion
{

unsigned int TSTDCALL GetVersionNumber();
const char* TSTDCALL GetVersionString();

} // namespace AVersion
