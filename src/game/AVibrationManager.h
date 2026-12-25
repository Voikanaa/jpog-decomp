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
	// Something shakes at a place. The names of the parameters are ours.
	void AddVibration(const Toshi::TVector4& position, float strength, float duration, float innerRadius,
	                  float outerRadius, int type);
	void SetFeelerPosition(const Toshi::TVector4& position); // where the player feels them from
};
