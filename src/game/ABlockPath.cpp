#include "game/ABlockPath.h"

#include "game/AParkManager.h"
#include "game/ARoadNetwork.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <cmath>
#include <memory>

using Toshi::TClass;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(ABlockPath, TObject, 0x10000)

const TVector2 ABlockPath::m_avDir[8] = {{0.0f, 1.0f},  {-1.0f, 1.0f}, {-1.0f, 0.0f}, {-1.0f, -1.0f},
                                         {0.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 0.0f},  {1.0f, 1.0f}};
const unsigned int ABlockPath::sm_uiRoadBlockSize = 8; // ASimJPTerrain::s_uiTerrainUIBlockSize
const unsigned char ABlockPath::BLOCKPATH_INOPENLIST = 1;
const unsigned char ABlockPath::BLOCKPATH_INOCLOSEDLIST = 2;
const float ABlockPath::ms_fRootTwo = 1.41421354f;
unsigned int ABlockPath::sm_uiBlockSize = 8;
const float ABlockPath::sm_SteepnessMultiplier = 20.0f;

namespace
{

constexpr unsigned int NUM_DIRECTIONS = 8;
constexpr unsigned int CELL_SIZE = 8; // ASimJPTerrain::s_uiTerrainUIBlockSize
constexpr float HIGH_GROUND = 3.0f;
constexpr float MAX_STEEPNESS = 8.0f;

bool IsDiagonal(unsigned int direction)
{
	return direction % 2 != 0;
}

bool IsOnTerrain(const TVector2& position)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	return position.x >= 0.0f && position.y >= 0.0f && position.x < static_cast<float>(terrain.GetSizeX()) &&
	       position.y < static_cast<float>(terrain.GetSizeZ());
}

float GetHeight(const TVector2& position)
{
	return AParkManager::GetTerrain()->GetLODHeight(static_cast<float>(static_cast<int>(position.x)),
	                                                static_cast<float>(static_cast<int>(position.y)));
}

// Also if there is a road on the building's ground.
bool IsBlockedByBuilding(int x, int z)
{
	return AParkManager::GetTerrain()->IsBuilding(x, z) && !ARoadNetwork::GetRoadNetwork()->GetRoadPoint(x, z);
}

} // namespace

ABlockPath::ABlockPath()
    : m_oStart(0.0f, 0.0f), m_oEnd(0.0f, 0.0f), m_pCurrent(nullptr), m_pFirst(nullptr), m_bAllow45DegreeTurns(false),
      m_bNoIntersections(false)
{
	sm_uiBlockSize = sm_uiRoadBlockSize;
}

ABlockPath::~ABlockPath() = default;

void ABlockPath::DrawPath(const TVector3&)
{
}

void ABlockPath::Reset()
{
	m_pCurrent = m_pFirst;
}

bool ABlockPath::Pop()
{
	if (!m_pCurrent->m_pPrevious)
		return true;
	m_pCurrent = m_pCurrent->m_pPrevious;
	return false;
}

bool ABlockPath::IsLast() const
{
	return !m_pCurrent->m_pPrevious;
}

TVector2& ABlockPath::GetCurrent()
{
	return m_pCurrent->m_oPosition;
}

TVector3 ABlockPath::GetCurrent(const TVector3&)
{
	return TVector3(m_pCurrent->m_oPosition.x, 0.0f, m_pCurrent->m_oPosition.y);
}

TVector2& ABlockPath::GetNext()
{
	return m_pCurrent->m_pPrevious ? m_pCurrent->m_pPrevious->m_oPosition : m_pCurrent->m_oPosition;
}

void ABlockPath::Allow45DegreeTurns(bool isAllowed)
{
	m_bAllow45DegreeTurns = isAllowed;
}

void ABlockPath::NoIntersections(bool isSet)
{
	m_bNoIntersections = isSet;
}

// A search with an estimate of the distance that is left (A*).
bool ABlockPath::Initialise(const TVector2& start, const TVector2& end, float maxLengthScale)
{
	m_oStart = start;
	m_oEnd = end;
	m_oOpen.DeleteAll();
	m_oClosed.DeleteAll();
	MakePositionValid(m_oStart, sm_uiBlockSize);
	MakePositionValid(m_oEnd, sm_uiBlockSize);
	const float maxLength = maxLengthScale * StraightLineDistance(m_oStart, m_oEnd);
	if (IsPositionObstructed(m_oStart, 0, 0, true) || IsPositionObstructed(m_oEnd, 0, 0, true))
		return false;
	TVector2 way = m_oStart - m_oEnd;
	way.Abs();
	if (way.x <= Toshi::TMath::FLOATEPSILON && way.y <= Toshi::TMath::FLOATEPSILON)
		return false;

	const unsigned int directionStep = m_bAllow45DegreeTurns ? 1 : 2;
	const int maxClosed = static_cast<int>(30 * directionStep);
	const float blockSize = static_cast<float>(sm_uiBlockSize);
	for (unsigned int direction = 0; direction < NUM_DIRECTIONS; direction += directionStep)
	{
		if (IsPositionObstructed(m_oStart, direction, direction, false))
			continue;
		auto* node = new ABlockPathNode;
		node->m_oPosition = m_oStart;
		node->m_fEstimate = AStarHeuristic(m_oStart);
		node->m_fTotal = node->m_fEstimate;
		node->m_uiDirection = direction;
		m_oOpen.InsertTail(node);
	}

	while (!m_oOpen.IsEmpty())
	{
		std::unique_ptr<ABlockPathNode> node(m_oOpen.Begin());
		m_oOpen.Remove(node.get());
		if (node->m_oPosition.IsEqual(m_oEnd))
		{
			// The way back has to be free, too.
			const unsigned int back = (node->m_uiDirection + 4) % NUM_DIRECTIONS;
			if (IsPositionObstructed(node->m_oPosition, back, back, false))
				continue;
			TVector2 direction = node->m_oPosition - node->m_pPrevious->m_oPosition;
			direction.Normalise();
			TVector2 position = node->m_oPosition;
			bool isObstructed = false;
			for (unsigned int i = CELL_SIZE; i < sm_uiBlockSize && !isObstructed; i += CELL_SIZE)
			{
				position -= direction * static_cast<float>(i);
				isObstructed = IsPositionObstructed(position, back, back, true);
			}
			if (isObstructed)
				continue;
			m_pFirst = node.get();
			m_pCurrent = node.get();
			m_oClosed.InsertTail(node.release());
			return true;
		}
		if (m_oClosed.Count() > maxClosed)
			return false;
		if (node->m_fCost >= maxLength)
		{
			m_oClosed.InsertTail(node.release());
			continue;
		}

		for (unsigned int direction = 0; direction < NUM_DIRECTIONS; direction += directionStep)
		{
			const TVector2 step = m_avDir[direction] * blockSize;
			const TVector2 neighbour = node->m_oPosition + step;
			if (!IsOnTerrain(neighbour) ||
			    IsPositionObstructed(node->m_oPosition, node->m_uiDirection, direction, false))
				continue;
			TVector2 position = node->m_oPosition;
			bool isObstructed = false;
			for (unsigned int i = CELL_SIZE; i <= sm_uiBlockSize && !isObstructed; i += CELL_SIZE)
			{
				position += m_avDir[direction] * static_cast<float>(i);
				isObstructed = IsPositionObstructed(position, direction, direction, false);
			}
			if (isObstructed || (IsDiagonal(direction) && !IsDiagonalPositionValid(node->m_oPosition)))
				continue;

			// Steep ground costs more, above all high up. The original looks at the slope behind the neighbour.
			float extraCost = IsDiagonal(direction) ? ms_fRootTwo : 1.0f;
			const TVector2 behind = neighbour + step;
			if (IsOnTerrain(behind))
			{
				const float height = GetHeight(behind);
				float steepness = std::fabs(-height + GetHeight(neighbour));
				if (height > HIGH_GROUND)
					steepness = SteepnessMultiplier() * steepness;
				if (steepness > MAX_STEEPNESS)
					continue;
				extraCost = steepness + extraCost;
			}
			const float cost = extraCost + node->m_fCost + (IsDiagonal(direction) ? 11.3120003f : 8.0f);

			// As in the original: a cheaper way to an open place is ignored, and one to a closed place doesn't change
			// its cost.
			if (IsInOpen(neighbour) != m_oOpen.End())
				continue;
			ABlockPathNode* next = IsInClosed(neighbour);
			if (next != m_oClosed.End())
			{
				if (cost >= next->m_fCost)
					continue;
				m_oClosed.Remove(next);
			}
			else
			{
				next = new ABlockPathNode;
				next->m_oPosition = neighbour;
				next->m_fCost = cost;
				next->m_fEstimate = AStarHeuristic(neighbour);
				next->m_fTotal = next->m_fEstimate + cost;
				next->m_uiDirection = direction;
			}
			next->m_pPrevious = node.get();
			InsertIntoOpenList(next);
		}
		m_oClosed.InsertTail(node.release());
	}
	return false;
}

bool ABlockPath::IsObstructed(TVector2& position)
{
	return IsPositionObstructed(position, NUM_DIRECTIONS, NUM_DIRECTIONS, false);
}

void ABlockPath::MakePositionValid(TVector2& position, unsigned int blockSize)
{
	const auto getMiddle = [blockSize](float value)
	{
		const unsigned int whole = static_cast<unsigned int>(static_cast<int>(value));
		return static_cast<float>(whole - whole % blockSize) + static_cast<float>(CELL_SIZE / 2);
	};
	position.x = getMiddle(position.x);
	position.y = getMiddle(position.y);
}

unsigned int ABlockPath::BlockSize()
{
	return sm_uiBlockSize;
}

float ABlockPath::AStarHeuristic(const TVector2& position)
{
	TVector2 way = position - m_oEnd;
	way.Abs();
	const float shorter = way.y > way.x ? way.x : way.y;
	const float rest = way.y > way.x ? way.y + -way.x : way.x + -way.y;
	return (rest + shorter * ms_fRootTwo) * 1.1f;
}

bool ABlockPath::IsPositionObstructed(TVector2& position, unsigned int from, unsigned int to, bool)
{
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.y);
	if (IsBlockedByBuilding(x, z))
		return true;
	if (to < NUM_DIRECTIONS && IsDiagonal(to))
	{
		// As in the original: one step is much shorter than a cell, so any building here is in the way.
		const int sideX = x + static_cast<int>(m_avDir[to].x);
		const int sideZ = z + static_cast<int>(m_avDir[to].y);
		if (IsBlockedByBuilding(x, sideZ) && IsBlockedByBuilding(sideX, z))
			return true;
	}
	const unsigned int content = AParkManager::GetTerrain()->GetUIFlags(x, z);
	return content == ASimJPTerrain::s_uiFence || (content == ASimJPTerrain::s_uiWater && from != to) ||
	       (content == ASimJPTerrain::s_uiRoad && m_bNoIntersections);
}

bool ABlockPath::IsDiagonalPositionValid(TVector2& position)
{
	return m_bAllow45DegreeTurns &&
	       static_cast<unsigned int>(static_cast<int>(position.y) - static_cast<int>(position.x)) %
	               (sm_uiBlockSize * 2) ==
	           0;
}

float ABlockPath::SteepnessMultiplier()
{
	return sm_SteepnessMultiplier;
}

float ABlockPath::StraightLineDistance(const TVector2&, const TVector2&)
{
	TVector2 way = m_oEnd - m_oStart;
	way.Abs();
	return way.x + way.y;
}

void ABlockPath::InsertIntoOpenList(ABlockPathNode* node)
{
	ABlockPathNode* other = m_oOpen.Begin();
	while (other != m_oOpen.End() && other->m_fTotal <= node->m_fTotal)
		other = other->Next();
	if (other == m_oOpen.End())
		m_oOpen.InsertTail(node);
	else
		m_oOpen.InsertBefore(node, other);
}

TNodeList<ABlockPathNode>::Iterator ABlockPath::IsInOpen(const TVector2& position)
{
	ABlockPathNode* node = m_oOpen.Begin();
	while (node != m_oOpen.End() && !node->m_oPosition.IsEqual(position))
		node = node->Next();
	return node;
}

TNodeList<ABlockPathNode>::Iterator ABlockPath::IsInClosed(const TVector2& position)
{
	ABlockPathNode* node = m_oClosed.Last();
	while (node != m_oClosed.End() && !node->m_oPosition.IsEqual(position))
		node = node->Prev();
	return node;
}
