#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

// A place that ABlockPath has looked at. Our names for the members.
class ABlockPathNode : public Toshi::TNodeList<ABlockPathNode>::TNode
{
public:
	Toshi::TVector2 m_oPosition;
	ABlockPathNode* m_pPrevious = nullptr; // the way here
	float m_fCost = 0.0f;
	float m_fEstimate = 0.0f; // from here to the end
	float m_fTotal = 0.0f;
	unsigned int m_uiDirection = 0; // from the last place, see m_avDir
	unsigned char m_uiFlags = 0;    // not used
};

// The way that a new road takes over the terrain (SimJP.exe), from cell to cell. It is used from the end to the start.
class ABlockPath : public Toshi::TObject
{
public:
	ABlockPath();
	ABlockPath(const ABlockPath&) = delete;
	ABlockPath& operator=(const ABlockPath&) = delete;
	~ABlockPath() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void DrawPath(const Toshi::TVector3& colour); // empty in the original
	virtual void Reset();                                 // to the first place
	virtual bool Pop();                                   // goes to the next place; true if there is none
	virtual bool IsLast() const;
	virtual Toshi::TVector2& GetCurrent();
	virtual Toshi::TVector3 GetCurrent(const Toshi::TVector3&);
	virtual Toshi::TVector2& GetNext(); // the current one if it is the last
	virtual void Allow45DegreeTurns(bool isAllowed);
	virtual void NoIntersections(bool isSet); // avoids other roads

	// False if there is no way that is at most `maxLengthScale` times as long as the shortest one.
	bool Initialise(const Toshi::TVector2& start, const Toshi::TVector2& end, float maxLengthScale);
	bool IsObstructed(Toshi::TVector2& position);
	static void TSTDCALL MakePositionValid(Toshi::TVector2& position, unsigned int blockSize); // the cell's centre
	static unsigned int TSTDCALL BlockSize();

	static const Toshi::TVector2 m_avDir[8];
	static const unsigned int sm_uiRoadBlockSize;

protected:
	virtual float AStarHeuristic(const Toshi::TVector2& position);
	// `from` and `to` are the directions there and on, so that roads don't cut the corners of buildings.
	virtual bool IsPositionObstructed(Toshi::TVector2& position, unsigned int from, unsigned int to, bool);
	virtual bool IsDiagonalPositionValid(Toshi::TVector2& position);
	virtual float SteepnessMultiplier();
	virtual float StraightLineDistance(const Toshi::TVector2& from, const Toshi::TVector2& to); // ignores both

	void InsertIntoOpenList(ABlockPathNode* node);
	Toshi::TNodeList<ABlockPathNode>::Iterator IsInOpen(const Toshi::TVector2& position); // End() if it isn't
	Toshi::TNodeList<ABlockPathNode>::Iterator IsInClosed(const Toshi::TVector2& position);

	static const unsigned char BLOCKPATH_INOPENLIST;
	static const unsigned char BLOCKPATH_INOCLOSEDLIST;
	static const float ms_fRootTwo;
	static unsigned int sm_uiBlockSize;

	Toshi::TVector2 m_oStart;
	Toshi::TVector2 m_oEnd;

private:
	friend class APathLayingState;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const float sm_SteepnessMultiplier;

	Toshi::TNodeList<ABlockPathNode> m_oOpen; // the most promising first
	Toshi::TNodeList<ABlockPathNode> m_oClosed;
	ABlockPathNode* m_pCurrent;
	ABlockPathNode* m_pFirst;
	bool m_bAllow45DegreeTurns;
	bool m_bNoIntersections;
};

JPOG_ASSERT_SIZE(ABlockPathNode, 0x2C);
JPOG_ASSERT_SIZE(ABlockPath, 0x40);
