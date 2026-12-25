#pragma once

#include "common/abi.h"
#include "game/ABlockPath.h"

#include <cstddef>
#include <vector>

class AWallUnitNode;

// The way that a new part of a safari takes (SimJP.exe). A car can only turn by 45 degrees from cell to cell, so unlike
// ABlockPath this tries the most promising of three cells first and goes back if that leads nowhere. It is used from
// the end to the start too.
class ASafariPath : public ABlockPath
{
public:
	ASafariPath();
	~ASafariPath() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Reset() override;
	bool Pop() override; // true if there is no next place
	bool IsLast() const override;
	Toshi::TVector2& GetCurrent() override;
	Toshi::TVector3 GetCurrent(const Toshi::TVector3&) override;
	Toshi::TVector2& GetNext() override;

	// New gates on the way. The original finds none.
	virtual void GateList_Reset();
	virtual bool GateList_IsEmpty();
	virtual bool GateList_Pop(); // true if there is no next one
	virtual Toshi::TVector2 GateList_GetCurrent();

	// The directions are indices of m_avDir: that of the car at the start, and at the end if `hasEndDirection`. The
	// original doesn't use the third place and the length.
	bool Initialise(const Toshi::TVector2& start, const Toshi::TVector2& end, Toshi::TVector2&, float maxLengthScale,
	                unsigned int startDirection, unsigned int endDirection, bool hasEndDirection);

	int GetLengthInUIBlocks(); // the number of places
	float GetLengthInMeters();
	unsigned int GetLastKnownDirection(); // at the end
	bool MustCreateGate();                // never, and the original doesn't set the places
	const Toshi::TVector2& GetGatePosition();
	const Toshi::TVector2& GetGateExitPosition();
	int GetDirectionPerpendicularToFence(const Toshi::TVector2& fence, const Toshi::TVector2& heading);

	static unsigned int TSTDCALL DetermineDirectionFromFacing(const Toshi::TVector2& facing); // 99 if there is none
	static Toshi::TVector2 TSTDCALL HeadingFromDirection(const int& direction);
	static bool TSTDCALL DirectionIsNonDiagonal(const int& direction);
	static float TSTDCALL GetGradient(const Toshi::TVector2& from,
	                                  const Toshi::TVector2& to); // the difference in height
	static void TSTDCALL MakePositionValid(Toshi::TVector2& position, unsigned int blockSize); // rounds before that
	static bool TSTDCALL IsPosObstructed(Toshi::TVector2& position, unsigned int direction, bool ignoreFences);

private:
	class ASafariPathNode;
	class SafariGateNode;
	struct _PathIterationData;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool IsDiagonalPositionValid(Toshi::TVector2& position) override;
	virtual bool FindPath(const Toshi::TVector2& start, const Toshi::TVector2& end, Toshi::TVector2&,
	                      float maxLengthScale, unsigned int startDirection, unsigned int endDirection,
	                      bool hasEndDirection);
	virtual bool IsGate(unsigned int x, unsigned int z); // never

	// Goes on from the place that `parent` has chosen, to the end. `isStraight` allows no turns.
	bool IteratePathNode(ASafariPathNode* parent, const int& choice, const _PathIterationData& data, bool isStraight,
	                     bool ignoreEnd);
	bool ValidateDirection(unsigned int from, unsigned int to); // at most 45 degrees

	// Whether the way can go through a fence. The original doesn't use these.
	SafariGateNode* CheckFenceObstruction(const Toshi::TVector2& position, ASafariPathNode* node, const int& direction,
	                                      const int& choice, bool& isPossible); // the caller owns it; or null
	bool MoveToFenceValid(ASafariPathNode* node, const int& direction, const int& choice);
	AWallUnitNode* GateExists(const Toshi::TVector2& position);
	AWallUnitNode* GetWall(unsigned int x, unsigned int z);
	bool CanPlaceGate(AWallUnitNode* post);

	static const float m_fGradientTolernace; // for one cell

	unsigned int m_uiLastDirection;
	std::vector<Toshi::TVector2> m_aPlaces; // from the end to the start
	std::size_t m_uiCurrent;
	std::vector<Toshi::TVector2> m_aGates;
	std::size_t m_uiCurrentGate;
	Toshi::TVector2 m_oGate;
	Toshi::TVector2 m_oGateExit;
	int m_iTries;
	int m_iDepth;
};
