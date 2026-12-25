#include "game/ASteerManager.h"

#include "game/ACreatureSteer.h"
#include "game/AParkManager.h"
#include "game/ASteerLines.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

using Toshi::TClass;
using Toshi::TFile;
using Toshi::THeightField;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TTask;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ASteerManager, TTask)

const int ASteerManager::sm_iAStarElementsSize = 1100;
float ASteerManager::ms_fpDefaultDepthTollerances[NUM_LEVELS] = {-1.2f, -3.0f};
float ASteerManager::ms_fpDefaultGradTollerances[NUM_LEVELS] = {0.3f, 0.3f};
float ASteerManager::ms_fpDefaultRadii[NUM_LEVELS] = {4.0f, 6.0f};
bool ASteerManager::ms_bpDefaultUseBuildings[NUM_LEVELS] = {true, true};
bool ASteerManager::ms_bpDefaultUseTreess[NUM_LEVELS] = {false, false};

namespace
{

// What is in a cell of the maps. Lower values are only a preference. Our names.
enum CellValue : unsigned char
{
	CELL_FREE = 0,
	CELL_BLOCKED = 0xFB, // from here on nothing can go there
	CELL_TOO_NARROW = 0xFC,
	CELL_TERRAIN = 0xFD, // too high, too deep, a fence or the edge of the island
	CELL_SOLID = 0xFE,   // the edges of the cell count, rather than its centre
	CELL_BUILDING = 0xFF
};

// Our names.
constexpr float LAND_SCALE = 4.0f;
constexpr float MAX_HEIGHTS[ASteerManager::NUM_LEVELS] = {-6.0f, -4.0f}; // y points down
constexpr int OFFSET_STEPS = 14;                                         // of the places in a cell
constexpr float PASSABILITY_SCALE = 1.0f / 251.0f;
constexpr float DIAGONAL = 1.41421354f;
constexpr int NUM_DIRECTIONS = 8;
constexpr short DIRECTIONS_X[NUM_DIRECTIONS] = {0, 1, 1, 1, 0, -1, -1, -1};
constexpr short DIRECTIONS_Z[NUM_DIRECTIONS] = {1, 1, 0, -1, -1, -1, 0, 1};

bool g_bIsInitialising = false; // for the progress bar

int ToCell(float position, float scale)
{
	return TMath::FloorToInt(position * scale);
}

// Moves the elements of a way, from its end to the first after the start.
void TakePath(TNodeList<APathElement>& path, TNodeList<APathElement>& closed, APathElement* end)
{
	for (APathElement* element = end; element && element->m_pPrevious; element = element->m_pPrevious)
	{
		closed.Remove(element);
		path.InsertHead(element);
	}
}

void Unlink(TNodeList<APathElement>& elements)
{
	while (!elements.IsEmpty())
		elements.Remove(elements.Begin());
}

constexpr int NUM_SECTIONS = 30 * 30; // of the random points

// The first one from `first` on, or -1.
int FindSectionWithPoints(const unsigned int* numPoints, int first)
{
	int section = first;
	while (numPoints[section] == 0)
	{
		section = (section + 1) % NUM_SECTIONS;
		if (section == first)
			return -1;
	}
	return section;
}

// The steps from a cell for a unit that came in a direction: straight on first, then to both sides.
struct Step
{
	unsigned char m_uiDirection;
	float m_fLength;
	float m_fTurn; // 0 for straight on to 1 for back
};

const Step& GetStep(unsigned int from, unsigned int index)
{
	static const auto s_aSteps = []
	{
		std::vector<Step> steps;
		for (int direction = 0; direction < NUM_DIRECTIONS; ++direction)
		{
			TVector2 forwards(DIRECTIONS_X[direction], DIRECTIONS_Z[direction]);
			forwards.Normalise();
			for (int i = 0; i < NUM_DIRECTIONS; ++i)
			{
				const int side = (i & 1) != 0 ? 1 : -1;
				const int next = (direction + side * ((i + 1) / 2) + NUM_DIRECTIONS) & (NUM_DIRECTIONS - 1);
				TVector2 way(DIRECTIONS_X[next], DIRECTIONS_Z[next]);
				const float length = way.Magnitude();
				way.Normalise();
				steps.push_back(
				    {static_cast<unsigned char>(next), length, (1.0f - TVector2::DotProduct(forwards, way)) * 0.5f});
			}
		}
		return steps;
	}();
	return s_aSteps[from * NUM_DIRECTIONS + index];
}

} // namespace

ASteerManager::ASteerManager()
    : m_uiVisitID(0), m_auiPointsPerSection{1, 1}, m_auiNumSections{MAX_SECTIONS, MAX_SECTIONS}
{
}

ASteerManager::~ASteerManager()
{
	// The elements aren't on their own.
	Unlink(m_oFree);
	Unlink(m_oOpen);
	Unlink(m_oClosed);
}

ASteerManager* ASteerManager::GetSteerManager()
{
	return AParkManager::GetSteerManager();
}

bool ASteerManager::OnCreate()
{
	const THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	m_fLandScale = LAND_SCALE;
	m_fOOLandScale = 1.0f / LAND_SCALE;
	m_uiLandSizeX = TMath::RoundToInt(m_fOOLandScale * static_cast<float>(field.GetFieldSizeX()));
	m_uiLandSizeZ = TMath::RoundToInt(static_cast<float>(field.GetFieldSizeZ()) * m_fOOLandScale);

	const std::size_t numCells = std::size_t{m_uiLandSizeX} * m_uiLandSizeZ;
	m_puiVisits = std::make_unique<std::uint32_t[]>(numCells);
	for (int level = 0; level < NUM_LEVELS; ++level)
	{
		m_apCells[level] = std::make_unique<unsigned char[]>(numCells);
		m_apOffsets[level] = std::make_unique<unsigned char[]>(numCells);
		m_afDepthTolerances[level] = ms_fpDefaultDepthTollerances[level];
		m_afGradientTolerances[level] = ms_fpDefaultGradTollerances[level];
		m_afRadii[level] = ms_fpDefaultRadii[level];
		m_abUseBuildings[level] = ms_bpDefaultUseBuildings[level];
		m_abUseTrees[level] = ms_bpDefaultUseTreess[level];
	}

	m_pElements = std::make_unique<APathElement[]>(sm_iAStarElementsSize);
	for (int i = 0; i < sm_iAStarElementsSize; ++i)
		m_oFree.InsertTail(&m_pElements[i]);
	return TTask::OnCreate();
}

bool ASteerManager::OnUpdate(float time)
{
	return TTask::OnUpdate(time);
}

bool ASteerManager::Initialise()
{
	const THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	g_bIsInitialising = true;
	UpdatePathfinding(0, 0, field.GetFieldSizeX(), field.GetFieldSizeZ(), false);
	g_bIsInitialising = false;
	return true;
}

// The original also works out how steep the ground is, but doesn't use it.
void ASteerManager::UpdatePathfinding(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                      bool clearPaths)
{
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const THeightField& field = *terrain.GetHeightField();
	const unsigned int lastX = field.GetFieldSizeX() - 1;
	const unsigned int lastZ = field.GetFieldSizeZ() - 1;
	left = std::min(left, lastX);
	top = std::min(top, lastZ);
	right = std::min(right, lastX);
	bottom = std::min(bottom, lastZ);
	if (left > right)
		std::swap(left, right);
	if (top > bottom)
		std::swap(top, bottom);

	// Large units notice the change from further away.
	const auto border = static_cast<unsigned int>(TMath::CeilToInt(m_afRadii[NUM_LEVELS - 1] * m_fOOLandScale));
	left -= std::min(left, border);
	top -= std::min(top, border);
	right = std::min(right + border, lastX);
	bottom = std::min(bottom + border, lastZ);

	const unsigned int cellLeft = TMath::FloorToInt(static_cast<float>(left) * m_fOOLandScale);
	const unsigned int cellTop = TMath::FloorToInt(m_fOOLandScale * static_cast<float>(top));
	const unsigned int cellRight = TMath::CeilToInt(m_fOOLandScale * static_cast<float>(right));
	const unsigned int cellBottom = TMath::CeilToInt(m_fOOLandScale * static_cast<float>(bottom));
	const unsigned int startX = TMath::RoundToInt(static_cast<float>(cellLeft) * m_fLandScale);
	const unsigned int startZ = TMath::RoundToInt(static_cast<float>(cellTop) * m_fLandScale);
	const unsigned int endX = TMath::RoundToInt(static_cast<float>(cellRight) * m_fLandScale);
	const unsigned int endZ = TMath::RoundToInt(static_cast<float>(cellBottom) * m_fLandScale);
	if (g_bIsInitialising)
		jpog::IncrementLoadingProgress(1.0f);

	for (unsigned int level = 0; level < NUM_LEVELS; ++level)
	{
		unsigned char* cells = m_apCells[level].get();
		for (unsigned int z = cellTop; z < cellBottom; ++z)
			for (unsigned int x = cellLeft; x < cellRight; ++x)
				cells[z * m_uiLandSizeX + x] = CELL_FREE;

		for (unsigned int z = startZ; z < endZ; ++z)
		{
			for (unsigned int x = startX; x < endX; ++x)
			{
				unsigned char& cell = cells[ToCell(static_cast<float>(z), m_fOOLandScale) * m_uiLandSizeX +
				                            ToCell(static_cast<float>(x), m_fOOLandScale)];
				unsigned char value = CELL_FREE;
				if (x <= 1 || x + 1 >= lastX || z <= 1 || z + 1 >= lastZ)
				{
					value = CELL_TERRAIN;
				}
				else
				{
					// The lower one of two neighbours, in steps of 1/256.
					const float lowest = std::max(-field.GetHeight(x + 1, z), -field.GetHeight(x, z + 1));
					const auto steps = static_cast<std::int16_t>(static_cast<int>(256.0f * lowest));
					const float y = static_cast<float>(steps) * (1.0f / 256.0f);
					if (y <= MAX_HEIGHTS[level] || m_afDepthTolerances[level] >= -y)
						value = CELL_TERRAIN;

					if (cell != CELL_SOLID)
					{
						const unsigned int content = terrain.GetUIFlags(x, z);
						if (m_abUseBuildings[level])
						{
							if (content == ASimJPTerrain::s_uiPartialObstructedBuilding)
							{
								AUnitBuilding* building = AUnitManager::GetUnitManager()->GetBuildingAtPosition(x, z);
								if (building && building->IsSteeringObstructed(x, z))
									value = CELL_BUILDING;
							}
							else if (content == ASimJPTerrain::s_uiBuilding || content == ASimJPTerrain::s_uiFence)
							{
								value = CELL_BUILDING;
							}
							if (terrain.IsFence(x, z))
								value = CELL_TERRAIN;
						}
					}
				}
				cell = std::max(cell, value);
			}
		}

		FilterPathfindingLand(cellLeft, cellTop, cellRight, cellBottom, level);
		RandomPointsUpdate(level, false, startX, startZ, endX, endZ);
		RandomPointsUpdate(level, true, startX, startZ, endX, endZ);
		if (g_bIsInitialising)
			jpog::IncrementLoadingProgress(1.0f);
	}

	if (clearPaths)
	{
		const float halfWidth = static_cast<float>(endX - startX) * 0.5f;
		const float halfDepth = 0.5f * static_cast<float>(endZ - startZ);
		const TVector3 centre(static_cast<float>(startX) + halfWidth, 0.0f, static_cast<float>(startZ) + halfDepth);
		ACreatureSteer::ClearCreaturePaths(centre, std::max(halfWidth, halfDepth) + 8.0f);
	}
}

void ASteerManager::FilterPathfindingLand(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                          unsigned int level)
{
	const auto border = static_cast<unsigned int>(TMath::CeilToInt(m_afRadii[level] * m_fOOLandScale));
	left -= std::min(left, border);
	top -= std::min(top, border);
	right = std::min(right + border, m_uiLandSizeX);
	bottom = std::min(bottom + border, m_uiLandSizeZ);
	for (unsigned int z = top; z < bottom; ++z)
	{
		for (unsigned int x = left; x < right; ++x)
		{
			const std::size_t index = std::size_t{z} * m_uiLandSizeX + x;
			unsigned char& cell = m_apCells[level][index];
			if (cell >= CELL_TERRAIN)
				continue;
			TVector2 offset;
			const unsigned char value = UpdatePathfindingTestLocation(static_cast<int>(x), static_cast<int>(z),
			                                                          m_afRadii[level], level, offset);
			if (value != CELL_FREE)
				cell = value;
			m_apOffsets[level][index] =
			    static_cast<unsigned char>((TMath::RoundToInt(offset.y * OFFSET_STEPS) & 0xF) << 4 |
			                               (TMath::RoundToInt(offset.x * OFFSET_STEPS) & 0xF));
		}
	}
}

unsigned char ASteerManager::UpdatePathfindingTestLocation(int x, int z, float radius, unsigned int level,
                                                           TVector2& offset)
{
	const auto cellX = static_cast<float>(x);
	const auto cellZ = static_cast<float>(z);
	TVector2 position((cellX + 0.5f) * m_fLandScale, (cellZ + 0.5f) * m_fLandScale);
	const float reach = m_afRadii[level];
	const int lastX = static_cast<int>(m_uiLandSizeX) - 3;
	const int lastZ = static_cast<int>(m_uiLandSizeZ) - 3;
	const int left = std::clamp(TMath::FloorToInt((position.x - reach) * m_fOOLandScale) - 1, 2, lastX);
	const int top = std::clamp(TMath::FloorToInt((position.y - reach) * m_fOOLandScale) - 1, 2, lastZ);
	const int right = std::clamp(TMath::CeilToInt((reach + position.x) * m_fOOLandScale) + 1, 2, lastX);
	const int bottom = std::clamp(TMath::CeilToInt((reach + position.y) * m_fOOLandScale) + 1, 2, lastZ);

	offset.Set(0.5f, 0.5f);
	ASteerLine lines[jpog::MAX_STEER_LINES];
	int numLines;
	int numHorizontal;
	int numVertical;
	ComputeLineDatabase(lines, level, left, top, right, bottom, numLines, numHorizontal, numVertical);

	// Moves away from the lines in small steps, but always the same way.
	const float step = m_fLandScale / OFFSET_STEPS;
	TVector2 direction(0.0f, 0.0f);
	for (;;)
	{
		TVector2 push(0.0f, 0.0f);
		if (jpog::PushFromLines(lines, numLines, numHorizontal, position, radius, push) == 0)
			return CELL_FREE;
		if (direction.x * push.x < 0.0f || direction.y * push.y < 0.0f)
			return CELL_TOO_NARROW;
		if (direction.x == 0.0f && push.x != 0.0f)
			direction.x = push.x < 0.0f ? -1.0f : 1.0f;
		if (direction.y == 0.0f && push.y != 0.0f)
			direction.y = push.y < 0.0f ? -1.0f : 1.0f;
		if (direction.x == 0.0f && direction.y == 0.0f)
			return CELL_TOO_NARROW;

		position.x = step * direction.x + position.x;
		position.y = step * direction.y + position.y;
		offset.x = position.x * m_fOOLandScale - cellX;
		offset.y = position.y * m_fOOLandScale - cellZ;
		if (offset.x > 1.01f || offset.x < -0.01f || offset.y > 1.01f || offset.y < -0.01f)
			return CELL_TOO_NARROW;
	}
}

bool ASteerManager::AStar(TNodeList<APathElement>* path, TVector2* start, TVector2* end, unsigned int maxLength,
                          unsigned int level, float passabilityWeight)
{
	const int startX = ToCell(start->x, m_fOOLandScale);
	const int startZ = ToCell(start->y, m_fOOLandScale);
	const int endX = ToCell(end->x, m_fOOLandScale);
	const int endZ = ToCell(end->y, m_fOOLandScale);
	bool isFound = startX == endX && startZ == endZ;
	if (isFound)
	{
		FreePath();
		return true;
	}

	const auto getEstimate = [&](int x, int z)
	{
		return AStarHeuristic(static_cast<unsigned short>(x), static_cast<unsigned short>(z),
		                      static_cast<unsigned short>(endX), static_cast<unsigned short>(endZ));
	};
	NewVisitID();

	// The neighbours, those towards the end first.
	struct Neighbour
	{
		short m_sX;
		short m_sZ;
		float m_fLength;
	};
	Neighbour neighbours[NUM_DIRECTIONS];
	int count = 0;
	const short sideX = end->x > start->x ? 1 : -1;
	const short sideZ = end->y > start->y ? 1 : -1;
	for (short i = 1; i >= -1; --i)
	{
		const auto z = static_cast<short>(sideZ * i);
		for (short j = 1; j >= -1; --j)
			if (i != 0 || j != 0)
				neighbours[count++] = {static_cast<short>(sideX * j), z, i != 0 && j != 0 ? DIAGONAL : 1.0f};
	}

	AStarOpenElement(0.0f, getEstimate(startX, startZ), static_cast<short>(startX), static_cast<short>(startZ), nullptr,
	                 0);
	while (APathElement* element = PopPathElement())
	{
		const bool isEnd = element->m_sX == endX && element->m_sZ == endZ;
		AStarCloseAnOpenElement(element);
		if (isEnd || element->m_uiDepth >= maxLength)
		{
			// The unit goes to the position itself instead of the last cell.
			TakePath(*path, m_oClosed, isEnd ? element->m_pPrevious : element);
			isFound = true;
			break;
		}
		for (const Neighbour& neighbour : neighbours)
		{
			const auto x = static_cast<short>(element->m_sX + neighbour.m_sX);
			const auto z = static_cast<short>(element->m_sZ + neighbour.m_sZ);
			const int cell = z * static_cast<int>(m_uiLandSizeX) + x;
			if (HasVisited(cell, level))
				continue;
			Visit(cell, level);
			const unsigned char value = m_apCells[level][cell];
			if (value >= CELL_BLOCKED)
				continue;
			// Unlike the other AStar, it is only estimated how bad the cell is.
			const float passability = passabilityWeight * (static_cast<float>(value) * PASSABILITY_SCALE);
			AStarOpenElement(element->m_fCost + neighbour.m_fLength, getEstimate(x, z) + passability, x, z, element, 0);
		}
	}
	FreePath();
	return isFound;
}

bool ASteerManager::AStar(TNodeList<APathElement>* path, TVector2* start, TVector2* end, unsigned int maxLength,
                          unsigned int level, TVector2& facing, float turnWeight, float passabilityWeight,
                          unsigned int& length)
{
	const int startX = ToCell(start->x, m_fOOLandScale);
	const int startZ = ToCell(start->y, m_fOOLandScale);
	const int endX = ToCell(end->x, m_fOOLandScale);
	const int endZ = ToCell(end->y, m_fOOLandScale);
	length = 0;
	// Turned by 22.5 degrees, so that each direction is in the middle of its octant.
	constexpr float SINE = 0.3826834f;
	constexpr float COSINE = 0.9238795f;
	TVector2 turned(facing.x * COSINE + facing.y * SINE, facing.y * COSINE - facing.x * SINE);
	const unsigned char direction = GetOctant(turned);
	bool isFound = startX == endX && startZ == endZ;
	if (isFound)
	{
		FreePath();
		return true;
	}

	const auto getEstimate = [&](int x, int z)
	{
		return AStarHeuristic(static_cast<unsigned short>(x), static_cast<unsigned short>(z),
		                      static_cast<unsigned short>(endX), static_cast<unsigned short>(endZ));
	};
	NewVisitID();
	AStarOpenElement(0.0f, getEstimate(startX, startZ), static_cast<short>(startX), static_cast<short>(startZ), nullptr,
	                 direction);
	while (APathElement* element = PopPathElement())
	{
		const bool isEnd = element->m_sX == endX && element->m_sZ == endZ;
		length = std::max<unsigned int>(length, element->m_uiDepth);
		AStarCloseAnOpenElement(element);
		if (isEnd || element->m_uiDepth >= maxLength)
		{
			TakePath(*path, m_oClosed, isEnd ? element->m_pPrevious : element);
			isFound = true;
			break;
		}
		for (unsigned int i = 0; i < NUM_DIRECTIONS; ++i)
		{
			const Step& step = GetStep(element->m_uiDirection, i);
			const auto x = static_cast<short>(element->m_sX + DIRECTIONS_X[step.m_uiDirection]);
			const auto z = static_cast<short>(element->m_sZ + DIRECTIONS_Z[step.m_uiDirection]);
			const int cell = z * static_cast<int>(m_uiLandSizeX) + x;
			if (HasVisited(cell, level))
				continue;
			Visit(cell, level);
			const unsigned char value = m_apCells[level][cell];
			if (value >= CELL_BLOCKED)
				continue;
			const float passability = static_cast<float>(value) * PASSABILITY_SCALE;
			const float cost =
			    element->m_fCost + step.m_fLength + step.m_fTurn * turnWeight + passability * passabilityWeight;
			AStarOpenElement(cost, getEstimate(x, z), x, z, element, step.m_uiDirection);
		}
	}
	FreePath();
	return isFound;
}

float ASteerManager::AStarHeuristic(unsigned short startX, unsigned short startZ, unsigned short endX,
                                    unsigned short endZ)
{
	return static_cast<float>(TMath::Abs(startX - endX) + TMath::Abs(startZ - endZ));
}

bool ASteerManager::BredthFirst(TNodeList<APathElement>* path, TVector2* position, unsigned int maxDistance,
                                unsigned int level)
{
	const int centreX = ToCell(position->x, m_fOOLandScale);
	const int centreZ = ToCell(position->y, m_fOOLandScale);
	const auto distanceLimit = static_cast<int>(maxDistance);
	bool isFound = false;
	int bestX = 0;
	int bestZ = 0;
	float bestDistance = std::numeric_limits<float>::max();
	for (int ring = 1; ring <= distanceLimit && !isFound; ++ring)
	{
		for (int z = centreZ - ring; z <= centreZ + ring; ++z)
		{
			const int step = TMath::Abs(z - centreZ) == ring ? 1 : ring * 2; // only the edge
			for (int x = centreX - ring; x <= centreX + ring; x += step)
			{
				// The original compares z with the size along x, but the islands are square.
				if (x < 0 || z < 0 || x >= static_cast<int>(m_uiLandSizeX) || z >= static_cast<int>(m_uiLandSizeZ))
					continue;
				if (GetBytePassability(x, z, level) >= CELL_BLOCKED)
					continue;
				TVector2 place;
				PFToPos_Offset(place, level, x, z);
				const float distance = TVector2::Distance(*position, place);
				isFound = true;
				if (distance < bestDistance)
				{
					bestDistance = distance;
					bestX = x;
					bestZ = z;
				}
			}
		}
	}
	if (!isFound)
		return false;

	if (APathElement* element = GetPathElement())
	{
		element->m_sX = static_cast<short>(bestX);
		element->m_sZ = static_cast<short>(bestZ);
		element->m_fCost = 0.0f;
		element->m_fEstimate = 0.0f;
		element->m_uiDepth = 0;
		element->m_bIsShortcut = 0;
		element->m_uiDirection = 0;
		path->InsertHead(element);
	}
	return true;
}

void ASteerManager::DiscardPath(TNodeList<APathElement>* path)
{
	m_oFree.TakeAll(*path);
}

unsigned int ASteerManager::AvoidOtherObjects(float time, ACreatureSteer* creature, unsigned int max,
                                              ACreatureSteerInfluence* influences)
{
	constexpr unsigned int MAX_UNITS = 500;
	const float radius = creature->GetRadius();
	const float range = creature->GetSpeed() * time + radius;
	unsigned int numUnits = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    creature->GetPosition(), range, numUnits, false, MAX_UNITS, false, nullptr);
	unsigned int count = 0;
	// The original ignores `max` and writes over other memory.
	for (unsigned int i = 0; i < numUnits && count < max; ++i)
	{
		ASteer* other = &units[i].m_pUnit->GetSteer();
		if (other != creature)
			creature->AvoidOtherObject(this, other, time, influences[count++]);
	}
	return count;
}

void ASteerManager::FreePath()
{
	m_oFree.TakeAll(m_oOpen);
	m_oFree.TakeAll(m_oClosed);
}

APathElement* ASteerManager::GetPathElement()
{
	if (m_oFree.IsEmpty())
		return nullptr;
	APathElement* element = m_oFree.Begin();
	m_oFree.Remove(element);
	element->m_pPrevious = nullptr;
	return element;
}

APathElement* ASteerManager::PopPathElement()
{
	if (m_oOpen.IsEmpty())
		return nullptr;
	APathElement* element = m_oOpen.Begin();
	m_oOpen.Remove(element);
	return element;
}

APathElement* ASteerManager::AStarOpenElement(float cost, float estimate, short x, short z, APathElement* previous,
                                              unsigned char direction)
{
	APathElement* element = GetPathElement();
	if (!element)
		return nullptr;
	element->m_sX = x;
	element->m_sZ = z;
	element->m_fCost = cost;
	element->m_fEstimate = estimate;
	element->m_pPrevious = previous;
	element->m_uiDepth = previous ? previous->m_uiDepth + 1 : 0;
	element->m_bIsShortcut = 0;
	element->m_uiDirection = direction;

	const float total = estimate + cost;
	APathElement* next = m_oOpen.Begin();
	while (next != m_oOpen.End() && next->m_fCost + next->m_fEstimate < total)
		next = next->Next();
	m_oOpen.InsertBefore(element, next);
	return element;
}

void ASteerManager::AStarCloseAnOpenElement(APathElement* element)
{
	m_oClosed.InsertHead(element);
}

void ASteerManager::NewVisitID()
{
	++m_uiVisitID;
	if (m_uiVisitID == 0)
	{
		m_uiVisitID = 1;
		std::fill_n(m_puiVisits.get(), std::size_t{m_uiLandSizeX} * m_uiLandSizeZ, 0u);
	}
}

void ASteerManager::Visit(int cell, unsigned int)
{
	m_puiVisits[cell] = m_uiVisitID;
}

int ASteerManager::HasVisited(int cell, unsigned int) const
{
	return m_puiVisits[cell] == m_uiVisitID;
}

unsigned char ASteerManager::GetOctant(TVector2& direction)
{
	const float x = direction.x;
	const float z = direction.y;
	if (x > 0.0f)
	{
		if (z > 0.0f)
			return z <= x ? 1 : 0;
		return -z <= x ? 2 : 3;
	}
	if (z > 0.0f)
		return z <= -x ? 6 : 7;
	return z >= x ? 5 : 4;
}

bool ASteerManager::IsPassable(TVector2& position, unsigned int level)
{
	return IsPassable(ToCell(position.x, m_fOOLandScale), ToCell(position.y, m_fOOLandScale), level);
}

bool ASteerManager::IsPassable(int x, int z, unsigned int level)
{
	return IsPassable(x, z, level, CELL_BLOCKED);
}

bool ASteerManager::IsPassable(int x, int z, unsigned int level, unsigned char limit)
{
	if (x < 0 || z < 0 || x >= static_cast<int>(m_uiLandSizeX) || z >= static_cast<int>(m_uiLandSizeZ))
		return false;
	return GetBytePassability(x, z, level) < limit;
}

float ASteerManager::GetPassability(float x, float z, unsigned int level)
{
	const float cellX = x * m_fOOLandScale;
	const float cellZ = z * m_fOOLandScale;
	const int left = TMath::FloorToInt(cellX);
	const int top = TMath::FloorToInt(cellZ);
	const int right = TMath::CeilToInt(cellX);
	const int bottom = TMath::CeilToInt(cellZ);
	const auto getValue = [&](int column, int row)
	{
		const unsigned char value = GetBytePassability(column, row, level);
		const bool isIgnored = value == CELL_BUILDING || value == CELL_TOO_NARROW || value == 0xFA;
		return isIgnored ? 0.0f : static_cast<float>(value);
	};
	const float partX = cellX - static_cast<float>(left);
	const float partZ = cellZ - static_cast<float>(top);
	const float topValue = getValue(left, top) * (1.0f - partX) + getValue(right, top) * partX;
	const float bottomValue = partX * getValue(right, bottom) + (1.0f - partX) * getValue(left, bottom);
	return (1.0f - partZ) * topValue + partZ * bottomValue;
}

float ASteerManager::GetPassabilityRaw(int cell, unsigned int level) const
{
	return static_cast<float>(m_apCells[level][cell]) * (1.0f / 254.0f);
}

unsigned char ASteerManager::GetBytePassabilityRaw(int cell, unsigned int level) const
{
	return m_apCells[level][cell];
}

unsigned char ASteerManager::GetBytePassability(int x, int z, unsigned int level) const
{
	return m_apCells[level][static_cast<int>(m_uiLandSizeX) * z + x];
}

unsigned char ASteerManager::GetBytePassability(float x, float z, unsigned int level) const
{
	return GetBytePassability(TMath::RoundToInt(x * m_fOOLandScale), TMath::RoundToInt(m_fOOLandScale * z), level);
}

void ASteerManager::PosToPF(int& x, int& z, TVector2& position, unsigned int) const
{
	x = ToCell(position.x, m_fOOLandScale);
	z = ToCell(position.y, m_fOOLandScale);
}

void ASteerManager::PFToPos(TVector2& position, unsigned int, int x, int z) const
{
	position.x = (static_cast<float>(x) + 0.5f) * m_fLandScale;
	position.y = (0.5f + static_cast<float>(z)) * m_fLandScale;
}

void ASteerManager::PFToPos_Offset(TVector2& position, unsigned int level, int x, int z) const
{
	constexpr float STEP = 1.0f / OFFSET_STEPS;
	const unsigned char offset = m_apOffsets[level][static_cast<int>(m_uiLandSizeX) * z + x];
	position.x = (static_cast<float>(offset & 0xF) * STEP + static_cast<float>(x)) * m_fLandScale;
	position.y = (static_cast<float>(z) + STEP * static_cast<float>(offset >> 4)) * m_fLandScale;
}

float ASteerManager::GetLandScale() const
{
	return m_fLandScale;
}

float ASteerManager::GetOOLandScale() const
{
	return m_fOOLandScale;
}

unsigned int ASteerManager::GetLandSizeX() const
{
	return m_uiLandSizeX;
}

unsigned int ASteerManager::GetLandSizeZ() const
{
	return m_uiLandSizeZ;
}

bool ASteerManager::GetRandomPoint(TVector2& point, unsigned int level, bool isAtWater)
{
	const unsigned int* numPoints = m_aauiNumPoints[isAtWater][level];
	const int section = FindSectionWithPoints(numPoints, m_oRandom.GetInt(NUM_SECTIONS - 1));
	if (section < 0)
		return false;
	point = m_aavPoints[isAtWater][level][section + m_oRandom.GetInt(static_cast<int>(numPoints[section]) - 1)];
	return true;
}

bool ASteerManager::GetRandomRangePoint(TVector2& point, const TVector3& centre, float range, unsigned int level,
                                        bool isAtWater)
{
	const unsigned int* numPoints = m_aauiNumPoints[isAtWater][level];
	const int first = m_oRandom.GetInt(NUM_SECTIONS - 1); // used if there is none in the range
	if (!isAtWater)
	{
		const float scale = 1.0f / static_cast<float>(m_auiNumSections[level]);
		const float sectionX = static_cast<float>(m_uiLandSizeX) * scale;
		const float sectionZ = scale * static_cast<float>(m_uiLandSizeZ);
		// The last sections aren't used.
		const int left = std::max(TMath::FloorToInt((centre.x - range) * m_fOOLandScale / sectionX), 0);
		const int right = std::min(TMath::CeilToInt((centre.x + range) * m_fOOLandScale / sectionX), MAX_SECTIONS - 1);
		const int top = std::max(TMath::FloorToInt((centre.z - range) * m_fOOLandScale / sectionZ), 0);
		const int bottom = std::min(TMath::CeilToInt((centre.z + range) * m_fOOLandScale / sectionZ), MAX_SECTIONS - 1);

		int count = 0;
		for (int z = top; z < bottom; ++z)
			for (int x = left; x < right; ++x)
				count += static_cast<int>(numPoints[z * MAX_SECTIONS + x]);
		if (count > 0)
		{
			int chosen = m_oRandom.GetInt(count);
			for (int z = top; z < bottom; ++z)
			{
				for (int x = left; x < right; ++x)
				{
					const int section = z * MAX_SECTIONS + x;
					const auto inSection = static_cast<int>(numPoints[section]);
					if (inSection > chosen)
					{
						point = m_aavPoints[0][level][section + m_oRandom.GetInt(inSection)];
						return true;
					}
					chosen -= inSection;
				}
			}
		}
	}
	const int section = FindSectionWithPoints(numPoints, first);
	if (section < 0)
		return false;
	point = m_aavPoints[isAtWater][level][section + m_oRandom.GetInt(static_cast<int>(numPoints[section]) - 1)];
	return true;
}

void ASteerManager::RandomPointsUpdate(unsigned int level, bool isAtWater, unsigned int left, unsigned int top,
                                       unsigned int right, unsigned int bottom)
{
	const auto numSections = static_cast<int>(m_auiNumSections[level]);
	const float scale = 1.0f / static_cast<float>(m_auiNumSections[level]);
	const float sectionX = static_cast<float>(m_uiLandSizeX) * scale; // in cells
	const float sectionZ = scale * static_cast<float>(m_uiLandSizeZ);
	const int startX = TMath::FloorToInt(static_cast<float>(left) * m_fOOLandScale / sectionX);
	const int endX = std::min(TMath::CeilToInt(static_cast<float>(right) * m_fOOLandScale / sectionX), numSections);
	const int startZ = TMath::FloorToInt(static_cast<float>(top) * m_fOOLandScale / sectionZ);
	const int endZ = std::min(TMath::CeilToInt(static_cast<float>(bottom) * m_fOOLandScale / sectionZ), numSections);

	std::vector<ASteerRandomPoints> points(m_auiPointsPerSection[level]);
	for (int z = startZ; z < endZ; ++z)
	{
		const int cellTop = TMath::FloorToInt(sectionZ * static_cast<float>(z));
		const int cellBottom = TMath::FloorToInt((static_cast<float>(z) + 1.0f) * sectionZ);
		int cellLeft = TMath::FloorToInt(sectionX * static_cast<float>(startX));
		for (int x = startX; x < endX; ++x)
		{
			const int cellRight = TMath::FloorToInt((1.0f + static_cast<float>(x)) * sectionX);
			const unsigned int count = RandomPointsSection(points.data(), cellLeft, cellTop, cellRight, cellBottom,
			                                               m_auiPointsPerSection[level], level, isAtWater);
			const int section = z * MAX_SECTIONS + x;
			m_aauiNumPoints[isAtWater][level][section] = count;
			for (unsigned int i = 0; i < count; ++i)
				m_aavPoints[isAtWater][level][section + i] = points[i].m_oPosition;
			cellLeft = cellRight;
		}
	}
}

unsigned int ASteerManager::RandomPointsSection(ASteerRandomPoints* points, int left, int top, int right, int bottom,
                                                unsigned int maxPoints, unsigned int level, bool isAtWater)
{
	const float minRating = isAtWater ? 0.003f : 0.08f;
	const THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	unsigned int count = 0;
	unsigned int worst = 0;
	float worstRating = std::numeric_limits<float>::max();
	for (int z = top; z < bottom; ++z)
	{
		for (int x = left; x < right; ++x)
		{
			const auto cellX = static_cast<float>(x);
			const auto cellZ = static_cast<float>(z);
			TVector2 position((0.5f + cellX) * m_fLandScale, (0.5f + cellZ) * m_fLandScale);
			if (isAtWater)
			{
				// Where the water is the least deep.
				float bestY = std::numeric_limits<float>::max();
				for (const float partZ : {0.75f, 0.25f})
				{
					for (const float partX : {0.25f, 0.75f})
					{
						const TVector2 place((partX + cellX) * m_fLandScale, (partZ + cellZ) * m_fLandScale);
						const float y =
						    -field.GetHeight(static_cast<unsigned int>(place.x), static_cast<unsigned int>(place.y));
						if (y > 0.0f && y <= bestY)
						{
							bestY = y;
							position = place;
						}
					}
				}
				if (bestY == std::numeric_limits<float>::max())
					continue;
			}

			const float rating = RatePoint(x, z, level);
			if (rating < minRating)
				continue;
			unsigned int index;
			if (count < maxPoints)
			{
				index = count++;
				if (rating < worstRating)
				{
					worstRating = rating;
					worst = index;
				}
			}
			else if (rating > worstRating)
			{
				// Instead of the worst one. The next worst ignores the new one, as in the original: with one point
				// in a section, there is only one replacement.
				index = worst;
				worstRating = std::numeric_limits<float>::max();
				worst = 0;
				for (unsigned int i = 0; i < maxPoints; ++i)
				{
					if (i != index && points[i].m_fRating <= worstRating)
					{
						worstRating = points[i].m_fRating;
						worst = i;
					}
				}
			}
			else
			{
				continue;
			}
			points[index].m_oPosition = position;
			points[index].m_fRating = rating;
		}
	}
	return count;
}

float ASteerManager::RatePoint(int x, int z, unsigned int level)
{
	if (!IsPassable(x, z, level))
		return 0.0f;
	constexpr int MAX_STEPS = 15;
	constexpr float VALUE_SCALE = 1.0f / 255.0f;
	float freeRating = 1.0f;     // how far one can go
	float passableRating = 1.0f; // and how well
	for (int direction = 0; direction < NUM_DIRECTIONS; ++direction)
	{
		// In the order (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1), (1, 0), (1, 1).
		const int stepX = -DIRECTIONS_X[direction];
		const int stepZ = DIRECTIONS_Z[direction];
		int steps = 0;
		unsigned char highest = 0;
		while (steps < MAX_STEPS && IsPassable(x + steps * stepX, z + steps * stepZ, level))
		{
			highest = std::max(highest, GetBytePassability(x + steps * stepX, z + steps * stepZ, level));
			++steps;
		}
		freeRating = freeRating * (static_cast<float>(steps) * (1.0f / MAX_STEPS));
		passableRating = passableRating - static_cast<float>(highest) * VALUE_SCALE * (1.0f / NUM_DIRECTIONS);
	}
	const float squared = passableRating * passableRating;
	const float own = 1.0f - VALUE_SCALE * static_cast<float>(GetBytePassability(x, z, level));
	return squared * squared * own * freeRating;
}

unsigned int ASteerManager::GetDebugColor(unsigned char passability)
{
	switch (passability)
	{
	case 0xFF:
	case 0xFE:
	case 0xFD:
		return 0xFFFF0000;
	case 0xFC:
	case 0xFB:
		return 0xFFFFFF00;
	case 0xFA:
		return 0xFF00FF00;
	case 0xF9:
		return 0xFF00FF80;
	case 0xF0:
		return 0xFFFF8040;
	case 0xEF:
		return 0xFF0000FF;
	default:
		return 0xFF000000u | passability * 0x010101u;
	}
}

void ASteerManager::SaveRegionsAsPPM(const Toshi::TCString& file, unsigned int level)
{
	constexpr unsigned int CREATE = 8;
	TFile* picture = TFile::Create(file, CREATE);
	if (!picture)
		return;
	const std::string header = "P6\n" + std::to_string(m_uiLandSizeX) + " " + std::to_string(m_uiLandSizeZ) + "\n255\n";
	std::vector<unsigned char> bytes(header.begin(), header.end());
	const std::size_t numCells = std::size_t{m_uiLandSizeX} * m_uiLandSizeZ;
	for (std::size_t i = 0; i < numCells; ++i)
	{
		const unsigned int colour = GetDebugColor(m_apCells[level][i]);
		for (const int shift : {16, 8, 0})
			bytes.push_back(static_cast<unsigned char>(colour >> shift));
	}
	picture->Write(bytes.data(), static_cast<int>(bytes.size()));
	TFile::Destroy(picture);
}
