#pragma once

#include "common/abi.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

class AGeom;
class AUnit;

enum eWallDirEnum : int;

// A part of a fence (SimJP.exe). Not written yet: only what finished code uses.
class AWallUnitNode
{
public:
	AUnit* GetWallUnit();
	const Toshi::TVector3& GetPosition() const;
	const Toshi::TVector3& GetFacing() const;
	bool IsElectric();
	void SetElectric(bool isElectric);
	float GetHealth() const;
	void DecrHealth(float amount);
};

// Has all fences (SimJP.exe). Not written yet: only what finished code uses.
class AWallManager
{
public:
	enum WALLADDON_TYPE : int // our names
	{
		WALLADDON_GATE,
		WALLADDON_VENT,
		WALLADDON_SAFARI = 3
	};

	AWallUnitNode* GetWall(AUnit* unit); // or null
	AWallUnitNode* GetWall(int x, int z, eWallDirEnum direction, bool) const;
	AWallUnitNode* ChangeWallIntoAddon(AWallUnitNode* wall, WALLADDON_TYPE type, bool isTurned, AUnit* unit);
	AWallUnitNode* GetClosestDinoBreakWall(const Toshi::TVector3& position, int radius);
	void BreakWall(AUnit& wall, AUnit* breaker);
	void BreakWallSection(const Toshi::TVector3& position, AUnit* breaker);
	void SetFenceExclusionZone(AUnit& wall, bool isSet);
	const AGeom* GetCollisionGeom() const; // of all fences, or null
	void SetRenderBufDirty(unsigned int x, unsigned int z);
};
