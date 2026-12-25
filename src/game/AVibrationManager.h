#pragma once

#include "common/abi.h"

namespace Toshi
{
class TVector4;
} // namespace Toshi

// Shakes the controllers (SimJP.exe). Not written yet: only what finished code uses.
class AVibrationManager
{
public:
	static AVibrationManager* TSTDCALL GetVibrationManager();
	void SetFeelerPosition(const Toshi::TVector4& position); // where the player feels them from
};
