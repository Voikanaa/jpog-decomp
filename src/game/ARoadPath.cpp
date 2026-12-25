#include "game/ARoadPath.h"

#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ASaveData.h"
#include "toshi/render/DefineClass.h"

using jpog::RoadPathPoint;
using Toshi::TClass;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(ARoadPath, TObject, 0x10000)

// Looks at the points in the order of their distance (Dijkstra's algorithm).
struct jpog::RoadPathSearch
{
	template <class IsGoal> static bool Run(ARoadPath& path, const ARoadPoint& start, const IsGoal& isGoal)
	{
		TNodeList<ARoadPathNode> open;
		TNodeList<ARoadPathNode> closed;
		open.InsertTail(new ARoadPathNode(&start, 0.0f));
		while (!open.IsEmpty())
		{
			ARoadPathNode* node = open.Begin();
			open.Remove(node);
			closed.InsertTail(node);
			if (isGoal(*node->m_pPoint))
			{
				path.CreatePath(*node);
				return true;
			}
			const TNodeList<ARoadSegmentRefNode>& segments = node->m_pPoint->GetSegments();
			for (ARoadSegmentRefNode* ref = segments.Begin(); ref != segments.End(); ref = ref->Next())
			{
				// All segments count the same, so the first way to a point is the shortest one.
				const ARoadPoint* other = ref->m_pSegment->GetOtherEnd(node->m_pPoint);
				if (path.IsInOpen(other, open) != open.End() || path.IsInClosed(other, closed) != closed.End())
					continue;
				auto* next = new ARoadPathNode(other, node->m_fCost + 1.0f);
				next->m_pPrevious = node;
				next->m_pSegment = ref->m_pSegment.Get();
				path.InsertIntoOpenList(next, open);
			}
		}
		return false;
	}
};

ARoadPath::ARoadPath() = default;
ARoadPath::~ARoadPath() = default;

void ARoadPath::DrawPath(const TVector3&)
{
}

bool ARoadPath::Pop()
{
	if (!m_oPoints.IsEmpty())
	{
		RoadPathPoint* first = m_oPoints.Begin();
		m_oPoints.Remove(first);
		delete first;
	}
	return m_oPoints.IsEmpty();
}

bool ARoadPath::IsLast() const
{
	return m_oPoints.Count() == 1;
}

TVector3 ARoadPath::GetCurrent(const TVector3&)
{
	return GetCurrentRoadPoint()->GetPosition3D();
}

const ARoadPoint* ARoadPath::GetCurrentRoadPoint()
{
	return m_oPoints.Begin()->point;
}

const ARoadPoint* ARoadPath::GetLastRoadPoint()
{
	return m_oPoints.Last()->point;
}

bool ARoadPath::Initialise(const ARoadPoint& start, unsigned char drive)
{
	return jpog::RoadPathSearch::Run(*this, start,
	                                 [drive](const ARoadPoint& point) { return point.DoesSatisfyDrive(drive); });
}

bool ARoadPath::Initialise(const ARoadPoint& start, const ARoadPoint& end)
{
	return jpog::RoadPathSearch::Run(*this, start, [&end](const ARoadPoint& point) { return &point == &end; });
}

bool ARoadPath::DoesContainRoadPoint(const ARoadPoint* point) const
{
	for (RoadPathPoint* node = m_oPoints.Begin(); node != m_oPoints.End(); node = node->Next())
		if (node->point == point)
			return true;
	return false;
}

bool ARoadPath::Serialise(ASaveData& data)
{
	data.PutValue("PathSize", m_oPoints.Count());
	for (RoadPathPoint* node = m_oPoints.Begin(); node != m_oPoints.End(); node = node->Next())
		ARoadNetwork::GetRoadNetwork()->SerialiseRoadPointPtr(data, node->point);
	return true;
}

bool ARoadPath::Deserialise(ASaveData& data)
{
	int count = 0;
	data.GetValue("PathSize", count);
	for (int i = 0; i < count; ++i)
	{
		ARoadPoint* point;
		ARoadNetwork::GetRoadNetwork()->DeserialiseRoadPointPtr(data, point);
		m_oPoints.InsertTail(new RoadPathPoint(point));
	}
	return true;
}

void ARoadPath::InsertIntoOpenList(ARoadPathNode* node, TNodeList<ARoadPathNode>& open)
{
	ARoadPathNode* other = open.Begin();
	while (other != open.End() && other->m_fCost <= node->m_fCost)
		other = other->Next();
	if (other == open.End())
		open.InsertTail(node);
	else
		open.InsertBefore(node, other);
}

TNodeList<ARoadPathNode>::Iterator ARoadPath::IsInOpen(const ARoadPoint* point, TNodeList<ARoadPathNode>& open)
{
	ARoadPathNode* node = open.Begin();
	while (node != open.End() && node->m_pPoint != point)
		node = node->Next();
	return node;
}

TNodeList<ARoadPathNode>::Iterator ARoadPath::IsInClosed(const ARoadPoint* point, TNodeList<ARoadPathNode>& closed)
{
	ARoadPathNode* node = closed.Last();
	while (node != closed.End() && node->m_pPoint != point)
		node = node->Prev();
	return node;
}

void ARoadPath::CreatePath(ARoadPathNode& end)
{
	for (ARoadPathNode* node = &end; node; node = node->m_pPrevious)
		Push(*node->m_pPoint);
}

void ARoadPath::Push(const ARoadPoint& point)
{
	m_oPoints.InsertHead(new RoadPathPoint(&point));
}
