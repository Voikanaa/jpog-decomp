#pragma once

#include "common/abi.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

class AUnit;

// A part of a fence (SimJP.exe). Not written yet: only what finished code uses.
class AWallUnitNode
{
public:
	AUnit* GetWallUnit();
	const Toshi::TVector3& GetPosition() const;
	bool IsElectric();
	void SetElectric(bool isElectric);
	float GetHealth() const;
	void DecrHealth(float amount);
};

// Has all fences (SimJP.exe). Not written yet: only what finished code uses.
class AWallManager
{
public:
	AWallUnitNode* GetWall(AUnit* unit); // or null
	AWallUnitNode* GetClosestDinoBreakWall(const Toshi::TVector3& position, int radius);
	void BreakWall(AUnit& wall, AUnit* breaker);
	void BreakWallSection(const Toshi::TVector3& position, AUnit* breaker);
	void SetFenceExclusionZone(AUnit& wall, bool isSet);
	void SetRenderBufDirty(unsigned int x, unsigned int z);
};
