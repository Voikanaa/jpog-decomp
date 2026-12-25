#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

class ARoadPoint;
class ARoadSegment;
class ASaveData;

namespace jpog
{

struct RoadPathSearch;

struct RoadPathPoint : Toshi::TNodeList<RoadPathPoint>::TNode
{
	explicit RoadPathPoint(const ARoadPoint* point) : point(point) {}

	const ARoadPoint* point;
};

} // namespace jpog

// A point that ARoadPath has looked at. Our names for the members.
class ARoadPathNode : public Toshi::TNodeList<ARoadPathNode>::TNode
{
public:
	ARoadPathNode(const ARoadPoint* point, float cost) : m_pPoint(point), m_fCost(cost) {}

	ARoadPathNode* m_pPrevious = nullptr; // the way here
	ARoadSegment* m_pSegment = nullptr;
	const ARoadPoint* m_pPoint;
	float m_fCost;
};

// The shortest way along the roads from one point to another (SimJP.exe).
class ARoadPath : public Toshi::TObject
{
public:
	ARoadPath();
	ARoadPath(const ARoadPath&) = delete;
	ARoadPath& operator=(const ARoadPath&) = delete;
	~ARoadPath() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void DrawPath(const Toshi::TVector3& colour); // empty in the original
	virtual bool Pop();                                   // removes the first point; true if none is left
	virtual bool IsLast() const;
	virtual Toshi::TVector3 GetCurrent(const Toshi::TVector3&);
	virtual const ARoadPoint* GetCurrentRoadPoint();
	virtual const ARoadPoint* GetLastRoadPoint();

	// False if there is no way. The first one looks for a point that satisfies a drive, which none does.
	bool Initialise(const ARoadPoint& start, unsigned char drive);
	bool Initialise(const ARoadPoint& start, const ARoadPoint& end);
	bool DoesContainRoadPoint(const ARoadPoint* point) const;
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data); // adds the points

private:
	friend struct jpog::RoadPathSearch;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void InsertIntoOpenList(ARoadPathNode* node, Toshi::TNodeList<ARoadPathNode>& open);
	Toshi::TNodeList<ARoadPathNode>::Iterator IsInOpen(const ARoadPoint* point, Toshi::TNodeList<ARoadPathNode>& open);
	Toshi::TNodeList<ARoadPathNode>::Iterator IsInClosed(const ARoadPoint* point,
	                                                     Toshi::TNodeList<ARoadPathNode>& closed);
	void CreatePath(ARoadPathNode& end);
	void Push(const ARoadPoint& point); // as the first one

	Toshi::TNodeList<jpog::RoadPathPoint> m_oPoints;
};

JPOG_ASSERT_SIZE(ARoadPath, 0x14);
