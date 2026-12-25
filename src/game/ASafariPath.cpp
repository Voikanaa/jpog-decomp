#include "game/ASafariPath.h"

#include "game/AParkManager.h"
#include "game/ASafariSteer.h"
#include "game/AWallManager.h"
#include "game/AWallUnitNode.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <array>
#include <cmath>
#include <utility>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ASafariPath, ABlockPath)

const float ASafariPath::m_fGradientTolernace = 4.0f;

namespace
{

constexpr unsigned int NUM_DIRECTIONS = 8;
constexpr unsigned int NO_DIRECTION = 99;
constexpr int MAX_TRIES = 2500;
constexpr int MAX_DEPTH = 100;
constexpr int TOO_DEEP = 999999; // ends the search
constexpr float NO_CHOICE_COST = 100000.0f;

unsigned int Round(float value)
{
	return static_cast<unsigned int>(TMath::RoundToInt(value));
}

unsigned int GetOpposite(unsigned int direction)
{
	return (direction + 4) % NUM_DIRECTIONS;
}

// From one place to another over cells.
float GetEstimate(const TVector2& from, const TVector2& to)
{
	const float x = std::fabs(from.x - to.x);
	const float z = std::fabs(from.y - to.y);
	const float smaller = z > x ? x : z;
	const float straight = z > x ? z - x : x - z;
	return (1.41421354f * smaller + straight) * 1.1f;
}

} // namespace

struct ASafariPath::_PathIterationData
{
	TVector2 oEnd;
	float fDistance; // from the start to the end
	unsigned int uiEndDirection;
	bool bHasEndDirection;
};

class ASafariPath::SafariGateNode
{
public:
	TVector2 m_oPosition;
	bool m_bIsNew;
};

// A place on the way and the three that a car can go to from there.
class ASafariPath::ASafariPathNode
{
public:
	explicit ASafariPathNode(const TVector2& position) : m_oPosition(position) {}

	// `previous` is null at the start.
	void FindChoices(const ASafariPathNode* previous, unsigned int direction, const TVector2& end, float distance)
	{
		const unsigned int directions[] = {direction, direction + 1 < NUM_DIRECTIONS ? direction + 1 : 0,
		                                   direction == 0 ? NUM_DIRECTIONS - 1 : direction - 1};
		for (std::size_t i = 0; i < m_aChoices.size(); ++i)
		{
			Choice& choice = m_aChoices[i];
			const TVector2 step =
			    ABlockPath::m_avDir[directions[i]] * static_cast<float>(ASimJPTerrain::s_uiTerrainUIBlockSize);
			TVector2 position = m_oPosition + step;
			choice.bIsAllowed = !IsPosObstructed(position, directions[i], false);
			if (AParkManager::GetTerrain()->ClampPositionToTerrain(position))
				choice.bIsAllowed = false;
			if (!choice.bIsAllowed)
				continue;
			MakePositionValid(position, sm_uiBlockSize);

			const float gradient = GetGradient(m_oPosition, position);
			const float length = directions[i] % 2 != 0 ? 11.3120003f : 8.0f;
			choice.fCost = gradient + length + (previous ? previous->GetChoice().fCost : 0.0f);
			choice.fTotal = choice.fCost + GetEstimate(position, end);
			// The original also asks whether the place is on the terrain, but in a way that is always true.
			choice.bIsAllowed = gradient < m_fGradientTolernace && choice.fCost <= distance * 1.79999995f;
			choice.oPosition = position;
			choice.uiDirection = directions[i];
		}
	}

	// Chooses the most promising place that is left; false if there is none.
	bool Choose()
	{
		m_iChoice = 0;
		bool hasChoice = false;
		float best = NO_CHOICE_COST;
		for (int i = 0; i < static_cast<int>(m_aChoices.size()); ++i)
		{
			const Choice& choice = m_aChoices[i];
			if (!choice.bIsAllowed)
				continue;
			hasChoice = true;
			if (choice.fTotal < best)
			{
				best = choice.fTotal;
				m_iChoice = i;
			}
		}
		return hasChoice;
	}

	struct Choice
	{
		TVector2 oPosition{0.0f, 0.0f};
		float fCost = 0.0f;  // of the way so far
		float fTotal = 0.0f; // with the estimate for the rest
		bool bIsAllowed = false;
		unsigned int uiDirection = 0;
	};
	Choice& GetChoice() { return m_aChoices[m_iChoice]; }
	const Choice& GetChoice() const { return m_aChoices[m_iChoice]; }

	TVector2 m_oPosition;
	std::array<Choice, 3> m_aChoices;
	int m_iChoice = 0;
};

ASafariPath::ASafariPath()
    : m_uiLastDirection(0), m_uiCurrent(0), m_uiCurrentGate(0), m_oGate(0.0f, 0.0f), m_oGateExit(0.0f, 0.0f),
      m_iTries(0), m_iDepth(0)
{
}

ASafariPath::~ASafariPath() = default;

// The way

void ASafariPath::Reset()
{
	m_uiCurrent = 0;
}

bool ASafariPath::Pop()
{
	if (IsLast())
		return true;
	++m_uiCurrent;
	return false;
}

bool ASafariPath::IsLast() const
{
	return m_uiCurrent + 1 >= m_aPlaces.size();
}

TVector2& ASafariPath::GetCurrent()
{
	return m_aPlaces[m_uiCurrent];
}

TVector3 ASafariPath::GetCurrent(const TVector3&)
{
	return m_aPlaces[m_uiCurrent].GetVector3XZ();
}

// The original reads something else at the last place.
TVector2& ASafariPath::GetNext()
{
	return m_aPlaces[IsLast() ? m_uiCurrent : m_uiCurrent + 1];
}

int ASafariPath::GetLengthInUIBlocks()
{
	return static_cast<int>(m_aPlaces.size());
}

float ASafariPath::GetLengthInMeters()
{
	float length = 0.0f;
	for (std::size_t i = m_aPlaces.size(); i > 1; --i)
		length = TVector2::Distance(m_aPlaces[i - 1], m_aPlaces[i - 2]) + length;
	return length;
}

unsigned int ASafariPath::GetLastKnownDirection()
{
	return m_uiLastDirection;
}

// Gates

void ASafariPath::GateList_Reset()
{
	m_uiCurrentGate = 0;
}

bool ASafariPath::GateList_IsEmpty()
{
	return m_aGates.empty();
}

bool ASafariPath::GateList_Pop()
{
	return ++m_uiCurrentGate >= m_aGates.size();
}

TVector2 ASafariPath::GateList_GetCurrent()
{
	return m_aGates[m_uiCurrentGate];
}

bool ASafariPath::MustCreateGate()
{
	return false;
}

const TVector2& ASafariPath::GetGatePosition()
{
	return m_oGate;
}

const TVector2& ASafariPath::GetGateExitPosition()
{
	return m_oGateExit;
}

// Looks for a gate here, but then says that there is none.
bool ASafariPath::IsGate(unsigned int, unsigned int)
{
	return false;
}

ASafariPath::SafariGateNode* ASafariPath::CheckFenceObstruction(const TVector2& position, ASafariPathNode* node,
                                                                const int& direction, const int& choice,
                                                                bool& isPossible)
{
	isPossible = false;
	const unsigned int x = Round(position.x);
	const unsigned int z = Round(position.y);
	if (!AParkManager::GetTerrain()->IsFence(x, z) || !MoveToFenceValid(node, direction, choice) ||
	    !CanPlaceGate(GetWall(x, z)))
		return nullptr;
	isPossible = true;
	return new SafariGateNode{position, !GateExists(position)};
}

bool ASafariPath::MoveToFenceValid(ASafariPathNode* node, const int& direction, const int& choice)
{
	const ASafariPathNode::Choice& place = node->m_aChoices[choice];
	const auto placeDirection = static_cast<int>(place.uiDirection);
	return DirectionIsNonDiagonal(placeDirection) &&
	       placeDirection == GetDirectionPerpendicularToFence(place.oPosition, place.oPosition - node->m_oPosition) &&
	       placeDirection == direction;
}

AWallUnitNode* ASafariPath::GateExists(const TVector2& position)
{
	return AParkManager::GetWallManager()->GetAddonAtPos(TMath::RoundToInt(position.x), TMath::RoundToInt(position.y));
}

AWallUnitNode* ASafariPath::GetWall(unsigned int x, unsigned int z)
{
	return AParkManager::GetWallManager()->GetWall(static_cast<int>(x), static_cast<int>(z), WALLDIR_POSZ, true);
}

// Only where the fence goes straight on and has nothing in it yet.
bool ASafariPath::CanPlaceGate(AWallUnitNode* post)
{
	int numExits = 0;
	unsigned int last = 0;
	for (unsigned int i = 0; i < NUM_DIRECTIONS; ++i)
		if (post->GetExits() & 1u << i)
		{
			++numExits;
			last = i;
		}
	if (numExits == 1 || numExits > 2 || (numExits == 2 && !(post->GetExits() & 1u << GetOpposite(last))))
		return false;
	return !AParkManager::GetWallManager()->GetAddonConnectedToPost(post);
}

// Directions

// The side of a fence to which someone goes who has this heading.
int ASafariPath::GetDirectionPerpendicularToFence(const TVector2& fence, const TVector2& heading)
{
	const TVector3& facing = GetWall(Round(fence.x), Round(fence.y))->GetFacing();
	TVector2 side(facing.x, facing.z);
	side.SetPerpendicular();
	side.Negate();
	const unsigned int direction = DetermineDirectionFromFacing(side);
	return static_cast<int>(TVector2::DotProduct(side, heading) < 0.0f ? GetOpposite(direction) : direction);
}

unsigned int TSTDCALL ASafariPath::DetermineDirectionFromFacing(const TVector2& facing)
{
	constexpr float DIAGONAL = 0.699999988f; // of a direction with the length 1
	TVector2 direction = facing;
	direction.Normalise();
	const float x = std::fabs(direction.x);
	const float z = std::fabs(direction.y);
	if (x > DIAGONAL && z > DIAGONAL)
	{
		if (direction.x > 0.0f)
			return direction.y > 0.0f ? 7 : 5;
		return direction.y > 0.0f ? 1 : 3;
	}
	if (x > z)
		return direction.x >= 0.0f ? 6 : 2;
	if (x <= z)
		return direction.y >= 0.0f ? 0 : 4;
	return NO_DIRECTION;
}

TVector2 TSTDCALL ASafariPath::HeadingFromDirection(const int& direction)
{
	return m_avDir[direction];
}

bool TSTDCALL ASafariPath::DirectionIsNonDiagonal(const int& direction)
{
	return direction != 1 && direction != 3 && direction != 5 && direction != 7;
}

bool ASafariPath::ValidateDirection(unsigned int from, unsigned int to)
{
	if (from >= NUM_DIRECTIONS || from == to)
		return true;
	return to == (from + 1) % NUM_DIRECTIONS || to == (from + NUM_DIRECTIONS - 1) % NUM_DIRECTIONS;
}

// The terrain

float TSTDCALL ASafariPath::GetGradient(const TVector2& from, const TVector2& to)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	TVector3 start = from.GetVector3XZ();
	TVector3 end = to.GetVector3XZ();
	terrain.ClampPositionToTerrain(start);
	terrain.ClampPositionToTerrain(end);
	return terrain.GetHeightField()->GetHeight(end.x, end.z) - terrain.GetHeightField()->GetHeight(start.x, start.z);
}

void TSTDCALL ASafariPath::MakePositionValid(TVector2& position, unsigned int blockSize)
{
	const unsigned int x = Round(position.x);
	const unsigned int z = Round(position.y);
	position.Set(static_cast<float>(x - x % blockSize), static_cast<float>(z - z % blockSize));
}

bool ASafariPath::IsDiagonalPositionValid(TVector2& position)
{
	return (Round(position.y) - Round(position.x)) % (2 * ASimJPTerrain::s_uiTerrainUIBlockSize) == 0;
}

bool TSTDCALL ASafariPath::IsPosObstructed(TVector2& position, unsigned int direction, bool ignoreFences)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const unsigned int x = Round(position.x);
	const unsigned int z = Round(position.y);
	if (terrain.IsBuilding(x, z))
		return !(ignoreFences && terrain.IsFence(x, z));

	TVector3 ground(static_cast<float>(x), 0.0f, static_cast<float>(z));
	const bool isWater = terrain.IsWater(x, z);
	terrain.SafeGetHeight(ground);
	if (isWater ? ground.y > ASafariSteer::ImpassableWaterDepth() : ground.y < ASafariSteer::ImpassableMountainHeight())
		return true;

	if (direction >= NUM_DIRECTIONS)
		return false;
	// The points are at the corners of the terrain's cells: also what is on the other sides counts.
	static const std::pair<int, int> SIDES[NUM_DIRECTIONS] = {{-1, 0}, {-1, 1}, {0, -1}, {-1, -1},
	                                                          {-1, 0}, {1, -1}, {0, -1}, {1, 1}};
	const unsigned int sideX = x + static_cast<unsigned int>(SIDES[direction].first);
	const unsigned int sideZ = z + static_cast<unsigned int>(SIDES[direction].second);
	return terrain.IsBuilding(sideX, z) || terrain.IsBuilding(x, sideZ) || terrain.IsFence(sideX, z) ||
	       terrain.IsFence(x, sideZ);
}

// The search

bool ASafariPath::Initialise(const TVector2& start, const TVector2& end, TVector2& unused, float maxLengthScale,
                             unsigned int startDirection, unsigned int endDirection, bool hasEndDirection)
{
	return FindPath(start, end, unused, maxLengthScale, startDirection, endDirection, hasEndDirection);
}

bool ASafariPath::FindPath(const TVector2& start, const TVector2& end, TVector2&, float, unsigned int startDirection,
                           unsigned int endDirection, bool hasEndDirection)
{
	TVector2 last = end;
	if (IsPosObstructed(last, 0, false) || start.IsEqual(end))
		return false;
	m_iTries = 0;
	m_iDepth = 0;
	m_aPlaces.clear();
	m_aGates.clear();

	const _PathIterationData data{end, TVector2::Distance(start, end), endDirection, hasEndDirection};
	ASafariPathNode node(start);
	node.FindChoices(nullptr, startDirection, end, data.fDistance);
	while (node.Choose())
	{
		const TVector2& next = node.GetChoice().oPosition;
		if (!next.IsEqual(node.m_oPosition) && !AParkManager::GetTerrain()->IsFence(Round(next.x), Round(next.y)) &&
		    IteratePathNode(&node, node.m_iChoice, data, false, false))
		{
			m_aPlaces.push_back(start);
			return true;
		}
		node.GetChoice().bIsAllowed = false;
	}
	return false;
}

bool ASafariPath::IteratePathNode(ASafariPathNode* parent, const int& choice, const _PathIterationData& data,
                                  bool isStraight, bool ignoreEnd)
{
	constexpr float CLOSE_ENOUGH = 2.0f;
	if (++m_iTries > MAX_TRIES)
		return false;
	if (m_iDepth + 1 > MAX_DEPTH)
	{
		m_iDepth = TOO_DEEP;
		return false;
	}
	++m_iDepth;

	ASafariPathNode node(parent->m_aChoices[choice].oPosition);
	const unsigned int direction = parent->GetChoice().uiDirection;
	if (std::fabs(node.m_oPosition.x - data.oEnd.x) <= CLOSE_ENOUGH &&
	    std::fabs(node.m_oPosition.y - data.oEnd.y) <= CLOSE_ENOUGH && !ignoreEnd &&
	    (!data.bHasEndDirection || direction == data.uiEndDirection))
	{
		m_uiLastDirection = direction;
		m_aPlaces.push_back(node.m_oPosition);
		--m_iDepth;
		return true;
	}

	node.FindChoices(parent, direction, data.oEnd, data.fDistance);
	while (node.Choose())
	{
		const ASafariPathNode::Choice& next = node.GetChoice();
		if (!(isStraight && next.uiDirection != direction) && !next.oPosition.IsEqual(node.m_oPosition) &&
		    !AParkManager::GetTerrain()->IsFence(Round(next.oPosition.x), Round(next.oPosition.y)) &&
		    IteratePathNode(&node, node.m_iChoice, data, false, isStraight))
		{
			m_aPlaces.push_back(node.m_oPosition);
			--m_iDepth;
			return true;
		}
		node.GetChoice().bIsAllowed = false;
	}
	--m_iDepth;
	return false;
}
