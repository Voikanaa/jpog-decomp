#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TTask;
class TVector3;
} // namespace Toshi

class AUnit;
class AUnitManager;

// A unit in a square of the hash. A unit has a chain of them, one for each square that it touches.
class AUnitHashRef : public Toshi::TNodeList<AUnitHashRef>::TNode
{
public:
	AUnit* m_pUnit;
	AUnitHashRef* m_pNext;
};

JPOG_ASSERT_SIZE(AUnitHashRef, 0x14);

// A unit that the hash found.
class AProxUnit
{
public:
	AUnit* m_pUnit;
	float m_fReach; // Quirk `hash-distance`: from both radii only: the original forgets the distance
};

// Finds the units near a place (SimJP.exe). The park is a grid of squares that repeats every 64.
class AUnitHash : public Toshi::TObject
{
public:
	using Filter = bool(TSTDCALL*)(AUnit* unit); // our name

	static constexpr int GRID_SIZE = 64; // our names
	static constexpr int MAX_RESULTS = 500;

	AUnitHash();
	AUnitHash(const AUnitHash&) = delete;
	AUnitHash& operator=(const AUnitHash&) = delete;
	~AUnitHash() override;

	Toshi::TClass& GetClass() const override;

	void Create(AUnitManager& manager, float width, float depth, int columns, int rows);

	// Puts a unit where it is now. Gives its chain. The flag isn't used.
	AUnitHashRef* UnitHash(AUnit& unit, bool isException);
	void UnitRelease(AUnit& unit);
	AUnitHashRef* CreateHashUnitRef(AUnit& unit, AUnitHashRef* next);

	// The units within a radius, or near a unit; at most `max`, and only those that `filter` wants, if it isn't null.
	// The result is valid until the next call. `isExplicit` looks at all units instead of the grid.
	AProxUnit* VicinityHashCompare(const Toshi::TVector3& position, float radius, unsigned int& count, bool is3D,
	                               unsigned int max, bool isExplicit, Filter filter);
	AProxUnit* UnitHashCompare(AUnit& unit, unsigned int& count, bool is3D, unsigned int max, Filter filter);

	JPOG_CONST_RESULT unsigned int UpdateTimeStamp();
	JPOG_CONST_RESULT unsigned int GetTimeStamp() const;

	// The square of a place, and where it is in the repeating grid.
	JPOG_CONST_RESULT int InitHashMapX(float x) const;
	JPOG_CONST_RESULT int InitHashMapY(float z) const;
	JPOG_CONST_RESULT int HashMapX(int column);
	JPOG_CONST_RESULT int HashMapY(int row);

	static bool TSTDCALL AllUnitsValid(AUnit* unit); // a filter

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// Adds the unit to the results if it is near enough and new. False when they are full.
	bool UnitHashCompareUnit(AUnit* unit, const Toshi::TVector3& position, float radius, bool is3D, unsigned int& count,
	                         unsigned int max);
	void UnitHashCompareExplicit(const Toshi::TVector3& position, float radius, unsigned int& count, bool is3D,
	                             unsigned int max, Filter filter);
	void UnitHashCompareExplicitR(Toshi::TTask* task); // does nothing

	static unsigned int m_uCurrentTimeStamp; // of the last search; the units that it saw have it

	// Of UnitHashCompareExplicit; nothing else uses them.
	unsigned int* m_pCount;
	bool m_b3D;
	unsigned int m_uiMax;
	float m_afPosition[3];
	float m_fRadius;
	bool m_bIsFull;

	AUnitManager* m_pManager;
	Toshi::TNodeList<AUnitHashRef> m_oFree;
	Toshi::TNodeList<AUnitHashRef> m_oExceptions; // every search looks at these units; always empty
	float m_fWidth;
	float m_fDepth;
	int m_iColumns;
	int m_iRows;
	float m_fSquareWidth;
	float m_fSquareDepth;
	float m_fInverseSquareWidth;
	float m_fInverseSquareDepth;
	Toshi::TNodeList<AUnitHashRef> m_aSquares[GRID_SIZE][GRID_SIZE];
	AProxUnit m_aResults[MAX_RESULTS];
};

JPOG_ASSERT_SIZE(AUnitHash, 0x11008);
