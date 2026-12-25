#pragma once

#include "game/ARoadSegment.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

class ARoadIntersection;
class AUnitBuilding;
class AVisitorTemptation;
class AVisitorTemptationRef;

// One of the segments at a point.
class ARoadSegmentRefNode : public Toshi::TNodeList<ARoadSegmentRefNode>::TNode
{
public:
	explicit ARoadSegmentRefNode(ARoadSegment* segment) : m_pSegment(segment) {}

	Toshi::TManagedPtr<ARoadSegment> m_pSegment;
};

// A place on a road (SimJP.exe). Not written yet: only what finished code uses.
class ARoadPoint : public Toshi::TObject, public Toshi::TNodeList<ARoadPoint>::TNode
{
public:
	struct RoadPosition
	{
		short m_sX; // our names
		short m_sZ;
	};

	Toshi::TVector3 GetPosition3D() const;
	Toshi::TVector2 GetPosition2D() const;
	const RoadPosition& GetPosition() const;
	bool IsIntersection() const;
	int GetNumSegments() const;
	const Toshi::TNodeList<ARoadSegmentRefNode>& GetSegments() const;
	ARoadSegment* GetRandomSegment(const ARoadPoint* except) const;
	ARoadSegment* GetRandomNonFullSegment(const ARoadSegment* last, bool onlyDirty) const;
	ARoadSegment* GetOtherSegment(const ARoadSegment& segment) const; // null for an intersection
	ARoadIntersection* GetRoadIntersection() const;
	void AddBuilding(AUnitBuilding* building, bool isNew);
	void RemoveBuilding(AUnitBuilding& building);
	void BuildDecals();
	void SafeDirtyTemptation();
	bool IsConnected(ARoadPoint* other) const;       // by a segment
	const AVisitorTemptation* GetTemptation() const; // null without an intersection
	void GetDecisionTemptations(AVisitorTemptationRef* const buildings, int& numBuildings,
	                            AVisitorTemptationRef* const roads, int& numRoads) const;
};
