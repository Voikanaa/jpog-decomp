#pragma once

namespace Toshi
{
class TKernelInterface;
}

namespace jpog
{

// The kernel the game runs on. The original asks g_oTheApp; the portable game code can't, so each program that uses it
// (jpog.exe, the tests) defines this function.
Toshi::TKernelInterface* GetGameKernel();

} // namespace jpog
