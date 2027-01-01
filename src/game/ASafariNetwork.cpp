#include "game/ASafariNetwork.h"

#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASafariPath.h"
#include "game/ASafariPoint.h"
#include "game/ASafariSteer.h"
#include "game/ASaveData.h"
#include "game/ATerrainSelection.h"
#include "game/AWallManager.h"
#include "game/Ground.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <ranges>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;

JPOG_DEFINE_CLASS(ASafariNetwork, APathfindingNetwork)

const float ASafariNetwork::s_fMaxLengthScale = 1.79999995f;

namespace
{

constexpr unsigned int NO_DIRECTION = 99;
constexpr int MAX_LENGTH = 1000;

void ReleasePoint(ASafariPoint* point, Toshi::TNodeList<ASafariPoint>& points,
                  Toshi::TNodeList<ASafariPoint>& freePoints)
{
	point->RemoveFromTerrain();
	points.Remove(point);
	freePoints.InsertTail(point);
}

// The gates that a network owns are forgotten with it.
void ForgetGates(ASafariNetwork* network)
{
	if (ASafariNetworkManager* manager = AParkManager::GetSafariNetworkManager())
		manager->RemoveOwnersReferencedGates(network);
}

} // namespace

ASafariNetwork::ASafariNetwork()
    : m_uiLastDirection(NO_DIRECTION), m_pCurrent(nullptr), m_iCurrentIndex(0), m_bIsComplete(false), m_iLength(0)
{
}

ASafariNetwork::~ASafariNetwork()
{
	ForgetGates(this);
}

void ASafariNetwork::Recompute()
{
}

void ASafariNetwork::Draw()
{
}

void ASafariNetwork::StepRecompute()
{
}

void ASafariNetwork::AddObstacle(TVector2*, int, bool)
{
}

void ASafariNetwork::AddObstacle(AZone&)
{
}

void ASafariNetwork::BuildBaseZone()
{
}

bool ASafariNetwork::Serialise(ASaveData& data)
{
	data.PutValue("LastDirection", m_uiLastDirection);
	data.PutValue("BlockCount", m_oPoints.Count());
	data.PutValue("NetworkComplete", m_bIsComplete);
	for (ASafariPoint* point = m_oPoints.Begin(); point != m_oPoints.End(); point = point->Next())
	{
		data.StartSubSection("ASafariPoint");
		point->Serialise(data);
		data.EndSubSection("ASafariPoint");
	}
	data.PutValue("IteratorPosition", m_iCurrentIndex);
	return true;
}

bool ASafariNetwork::Deserialise(ASaveData& data)
{
	int count = 0;
	data.GetValue("LastDirection", m_uiLastDirection);
	data.GetValue("BlockCount", count);
	data.GetValue("NetworkComplete", m_bIsComplete);
	for (int i = 0; i < count; ++i)
	{
		ASafariPoint* point = nullptr;
		if (m_oFreePoints.IsEmpty())
			point = new ASafariPoint;
		else
		{
			point = m_oFreePoints.Last();
			m_oFreePoints.Remove(point);
		}
		data.StartSubSection("ASafariPoint");
		point->Deserialise(data);
		data.EndSubSection("ASafariPoint");
		point->BuildDecals();
		m_oPoints.InsertTail(point);
	}
	if (m_bIsComplete)
		CreateAllSegments();
	data.GetValue("IteratorPosition", m_iCurrentIndex);
	m_pCurrent = m_oPoints.Begin();
	for (int i = 0; i < m_iCurrentIndex && m_pCurrent != m_oPoints.End(); ++i)
		m_pCurrent = m_pCurrent->Next();
	return true;
}

// Building the way

bool ASafariNetwork::CreateRoad(TVector2& start, TVector2& end, TVector2& unused, unsigned int startDirection,
                                unsigned int endDirection, bool isLast)
{
	ASafariPath path;
	m_bIsComplete = false;
	if (!ValidatePoint(start) || !ValidatePoint(end) ||
	    !path.Initialise(start, end, unused, s_fMaxLengthScale, startDirection, endDirection, isLast))
		return false;
	m_iLength += path.GetLengthInUIBlocks();
	m_uiLastDirection = path.GetLastKnownDirection();
	ASafariUndoNode* undo = GetFreeUndoNode();
	undo->m_oStart = start;
	undo->m_uiDirection = startDirection;
	m_oUndo.InsertTail(undo);

	std::vector<TVector2> places;
	path.Reset();
	do
		places.push_back(path.GetCurrent());
	while (!path.Pop());
	for (TVector2& place : std::views::reverse(places))
		CreateRoadPoint(place, false);
	if (isLast)
	{
		m_oFreePoints.DeleteAll();
		CreateAllSegments();
	}
	return true;
}

void ASafariNetwork::AddPoint(TVector2& position)
{
	ValidatePoint(position); // the original ignores the result
	CreateRoadPoint(position, false);
}

void ASafariNetwork::AddSegment(TVector2& start, TVector2& end)
{
	ValidatePoint(start);
	ValidatePoint(end);
	CreateRoadPoint(start, false);
	CreateRoadPoint(end, false);
	RemoveTrees(start, end);
}

ASafariPoint* ASafariNetwork::CreateRoadPoint(TVector2& position, bool)
{
	if (!m_oPoints.IsEmpty() && m_oPoints.Last()->GetPosition().IsEqual(position))
		return nullptr;
	m_bIsComplete = false;
	ASafariPoint* point = nullptr;
	if (m_oFreePoints.IsEmpty())
		point = new ASafariPoint(position);
	else
	{
		point = m_oFreePoints.Last();
		m_oFreePoints.Remove(point);
		point->SetPos(position);
	}
	point->BuildDecals();
	m_oPoints.InsertTail(point);
	if (!m_oUndo.IsEmpty())
		++m_oUndo.Last()->m_iNumPoints;
	return point;
}

bool ASafariNetwork::ValidatePoint(TVector2& position)
{
	const auto x = static_cast<unsigned int>(TMath::RoundToInt(position.x));
	const auto z = static_cast<unsigned int>(TMath::RoundToInt(position.y));
	float height = 0.0f;
	return !AParkManager::GetTerrain()->IsWater(x, z) || !ASafariSteer::IsDeepWater(x, z, height);
}

void ASafariNetwork::RemoveTrees(TVector2&, TVector2&)
{
}

void ASafariNetwork::ResetNetwork()
{
	m_bIsComplete = false;
	if (m_oPoints.IsEmpty())
		return;
	while (!m_oPoints.IsEmpty())
		ReleasePoint(m_oPoints.Begin(), m_oPoints, m_oFreePoints);
	RemoveUndoList();
	RemoveAllSegments();
	ForgetGates(this);
	m_iLength = 0;
}

bool ASafariNetwork::IsNetworkComplete(TVector2 start, TVector2 end)
{
	constexpr float CLOSE_ENOUGH = 0.5f;
	const auto isClose = [](const TVector2& a, const TVector2& b)
	{ return std::fabs(a.x - b.x) <= CLOSE_ENOUGH && std::fabs(a.y - b.y) <= CLOSE_ENOUGH; };
	if (!m_bIsComplete && !m_oPoints.IsEmpty() && isClose(m_oPoints.Begin()->GetPosition(), start) &&
	    isClose(m_oPoints.Last()->GetPosition(), end))
		m_bIsComplete = true;
	return m_bIsComplete;
}

void ASafariNetwork::CreateAllSegments()
{
	for (ASafariPoint* point = m_oPoints.Begin(); point != m_oPoints.End(); point = point->Next())
		point->SetDecalVisible(false);
}

void ASafariNetwork::RemoveAllSegments()
{
}

void ASafariNetwork::RemoveRoadDecal(unsigned int, unsigned int)
{
}

void ASafariNetwork::RefreshTerrainFlags()
{
	for (ASafariPoint* point = m_oPoints.Begin(); point != m_oPoints.End(); point = point->Next())
		point->RefreshFlags();
}

void ASafariNetwork::RenderNetwork()
{
	for (ASafariPoint* point = m_oPoints.Begin(); point != m_oPoints.End(); point = point->Next())
		AParkManager::GetTerrainSelection()->AddUIFootPrint(
		    static_cast<unsigned int>(static_cast<int>(point->GetPosition().x)),
		    static_cast<unsigned int>(static_cast<int>(point->GetPosition().y)), ATerrainSelection::UIROT_0,
		    AConstants::GetFloatConstant(AConstantTypes::DecalSafariPointPlacingHalfWidth),
		    AConstants::GetVector3Constant(AConstantTypes::DecalColourSafariPointSingular),
		    jpog::GetSafariPointMaterial());
}

// Undoing

bool ASafariNetwork::UndoLastSegment(TVector2& start, unsigned int& direction)
{
	if (m_oUndo.IsEmpty())
	{
		ResetNetwork();
		return false;
	}
	ASafariUndoNode* undo = m_oUndo.Last();
	m_oUndo.Remove(undo);
	for (; undo->m_iNumPoints > 0; --undo->m_iNumPoints)
	{
		ReleasePoint(m_oPoints.Last(), m_oPoints, m_oFreePoints);
		--m_iLength;
	}
	m_iLength = std::clamp(m_iLength - 1, 0, MAX_LENGTH);
	for (; undo->m_iNumGates > 0; --undo->m_iNumGates)
	{
		const TVector2 gate = m_aUndoGates.back();
		AParkManager::GetSafariNetworkManager()->RemoveReferencedGate(gate, this);
		AWallManager& walls = *AParkManager::GetWallManager();
		walls.DestroyWall(walls.GetAddonAtPos(TMath::RoundToInt(gate.x), TMath::RoundToInt(gate.y)), true, false);
		m_aUndoGates.pop_back();
	}
	start = undo->m_oStart;
	direction = undo->m_uiDirection;
	if (m_oUndo.IsEmpty())
		ResetNetwork();
	InsertFreeUndoNode(undo);
	return true;
}

void ASafariNetwork::RemoveUndoList()
{
	m_oUndo.DeleteAll();
	m_aUndoGates.clear();
}

ASafariNetwork::ASafariUndoNode* ASafariNetwork::GetFreeUndoNode()
{
	if (m_oFreeUndo.IsEmpty())
		return new ASafariUndoNode;
	ASafariUndoNode* node = m_oFreeUndo.Last();
	m_oFreeUndo.Remove(node);
	return node;
}

void ASafariNetwork::InsertFreeUndoNode(ASafariUndoNode* node)
{
	node->m_iNumPoints = 0;
	node->m_iNumGates = 0;
	m_oFreeUndo.InsertTail(node);
}

void ASafariNetwork::AddGateToUndoList(const TVector2& position)
{
	m_aUndoGates.push_back(position);
	++m_oUndo.Last()->m_iNumGates;
}

// Gates

bool ASafariNetwork::CanPlaceGate(unsigned int x, unsigned int z, TVector2 direction)
{
	const TVector2 position(static_cast<float>(x), static_cast<float>(z));
	ASafariPoint* point = m_oPoints.Begin();
	while (point != m_oPoints.End() && !point->GetPosition().IsEqual(position))
		point = point->Next();
	// Neither at the ends of the way nor next to them.
	if (point == m_oPoints.End() || point == m_oPoints.Begin() || point == m_oPoints.Last() ||
	    point->Prev() == m_oPoints.Begin() || point->Next() == m_oPoints.Last())
		return false;
	const bool isAlongX = std::fabs(direction.x) > std::fabs(direction.y);
	return CompareAxis(point->Next(), point, isAlongX) && CompareAxis(point->Prev(), point, isAlongX);
}

bool ASafariNetwork::CompareAxis(ASafariPoint* a, ASafariPoint* b, bool isAlongX)
{
	return isAlongX ? a->GetPosition().y == b->GetPosition().y : a->GetPosition().x == b->GetPosition().x;
}

// CanPlaceGate has to be true: then there are two points on each side.
TVector2 ASafariNetwork::ModifyNetworkToFitGate(const TVector2& position, const TVector2& gatePosition, AUnit* gate)
{
	ASafariPoint* point = m_oPoints.Begin();
	while (point != m_oPoints.End() && !point->GetPosition().IsEqual(position))
		point = point->Next();
	ASafariPoint* before = point->Prev();
	ASafariPoint* after = point->Next();
	ASafariPoint* behind = after->Next();

	TVector2 offset(0.0f, 0.0f);
	if (std::fabs(before->GetPosition().y - after->GetPosition().y) > TMath::FLOATEPSILON)
		offset.x = gatePosition.x - before->GetPosition().x;
	else
		offset.y = gatePosition.y - before->GetPosition().y;
	TVector2 beforePosition = before->GetPosition() + offset;
	TVector2 afterPosition = after->GetPosition() + offset;

	before->RemoveFromTerrain();
	before->SetPos(beforePosition);
	before->BuildDecals();
	before->AddAnimationLink(gate, TCString("door1_up"), 0.0f);
	before->AddAnimationLink(gate, TCString("door2_up"), 0.0f);
	before->SetLinkedToGate(true);
	before->SetVehicleShouldReduceSpeed(true);
	after->RemoveFromTerrain();
	after->SetPos(afterPosition);
	after->BuildDecals();
	after->SetVehicleShouldReduceSpeed(true);
	behind->AddAnimationLink(gate, TCString("door1_dn"), 0.0f);
	behind->AddAnimationLink(gate, TCString("door2_dn"), 0.0f);

	const TVector2 moved = point->GetPosition() + offset;
	m_oPoints.Remove(point);
	point->Destroy();
	if (!m_oUndo.IsEmpty())
		--m_oUndo.Last()->m_iNumPoints;
	return moved;
}

// Asking for the points

int ASafariNetwork::GetPathLength()
{
	return m_iLength;
}

int ASafariNetwork::GetWaypointCount()
{
	return m_oPoints.Count();
}

float ASafariNetwork::GetPathLengthInMeters()
{
	float length = 0.0f;
	if (m_oPoints.IsEmpty())
		return length;
	for (ASafariPoint* point = m_oPoints.Begin(); point != m_oPoints.Last(); point = point->Next())
		length = TVector2::Distance(point->GetPosition(), point->Next()->GetPosition()) + length;
	return length;
}

unsigned int ASafariNetwork::GetLastKnownDir()
{
	return m_uiLastDirection;
}

int ASafariNetwork::GetIteratorIndex()
{
	return m_iCurrentIndex;
}

ASafariPoint* ASafariNetwork::GetStartPoint()
{
	m_iCurrentIndex = 0;
	m_pCurrent = m_oPoints.Begin();
	return m_pCurrent;
}

// After the end it begins again.
ASafariPoint* ASafariNetwork::GetNextRoadPoint(bool& isEnd)
{
	if (m_pCurrent)
		m_pCurrent = m_pCurrent == m_oPoints.End() ? m_oPoints.Begin() : m_pCurrent->Next();
	++m_iCurrentIndex;
	isEnd = m_pCurrent == m_oPoints.End();
	return m_pCurrent;
}

ASafariPoint* ASafariNetwork::GetPreviousPoint()
{
	if (m_pCurrent == m_oPoints.Begin() || m_oPoints.IsEmpty() || !m_pCurrent)
		return nullptr;
	return m_pCurrent == m_oPoints.End() ? m_oPoints.Last() : m_pCurrent->Prev();
}

ASafariPoint* ASafariNetwork::GetCurrentPoint()
{
	return m_oPoints.IsEmpty() ? nullptr : m_pCurrent;
}

bool ASafariNetwork::IsNextPointEnd()
{
	if (m_oPoints.IsEmpty())
		return m_pCurrent == m_oPoints.End();
	return m_pCurrent == m_oPoints.Last();
}

ASafariPoint* ASafariNetwork::GetRoadPoint(TVector2 position, bool)
{
	for (ASafariPoint* point = m_oPoints.Begin(); point != m_oPoints.End(); point = point->Next())
		if (std::fabs(point->GetPosition().x - position.x) <= TMath::FLOATEPSILON &&
		    std::fabs(point->GetPosition().y - position.y) <= TMath::FLOATEPSILON)
			return point;
	return nullptr;
}

ASafariPoint* ASafariNetwork::GetSafariPoint(int index, bool& isEnd)
{
	isEnd = false;
	for (ASafariPoint* point = m_oPoints.Begin(); point != m_oPoints.End(); point = point->Next())
		if (index-- == 0)
			return point;
	isEnd = true;
	return nullptr;
}

ASafariPoint* ASafariNetwork::GetSafariPoint(int index)
{
	bool isEnd = false;
	return GetSafariPoint(index, isEnd);
}
