#pragma once

#include "common/abi.h"
#include "game/ABlockPath.h"

enum eBlockDirEnum : int; // as eWallDirEnum

// The way that a new fence takes over the terrain (SimJP.exe): straight parts of 24 with right angles.
class AWallBlockPath : public ABlockPath
{
public:
	AWallBlockPath();
	~AWallBlockPath() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// Where fences can start and end.
	const Toshi::TVector2& GetMaxPos();
	const Toshi::TVector2& GetMinPos();

	bool IsPositionObstructed(Toshi::TVector2& position, unsigned int from, unsigned int to,
	                          bool ignoreDirections) override;
	bool IsDiagonalPositionValid(Toshi::TVector2& position) override;

	static const unsigned int sm_uiWallBlockSize;

protected:
	float SteepnessMultiplier() override; // none: fences go up any slope
	float StraightLineDistance(const Toshi::TVector2& from, const Toshi::TVector2& to) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned int GetExits(eBlockDirEnum direction); // as bits, see AWallUnitNode::GetExits

	static const float sm_WallSteepnessMultiplier;

	Toshi::TVector2 m_oMin;
	Toshi::TVector2 m_oMax;
};

JPOG_ASSERT_SIZE(AWallBlockPath, 0x50);
