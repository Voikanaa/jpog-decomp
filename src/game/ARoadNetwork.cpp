#include "game/ARoadNetwork.h"

#include "game/ABlockPath.h"
#include "game/AConstants.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/APlayerInfo.h"
#include "game/ARoadPoint.h"
#include "game/ASaveData.h"
#include "game/ATerrainSelection.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/WeightedChoice.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(ARoadNetwork, APathfindingNetwork, 0x10000)

const float ARoadNetwork::s_fMaxLengthScale = 1.8f;
const float ARoadNetwork::s_fTextureTiling = 1.0f;
const float ARoadNetwork::s_fMaxRangeForRoadFlagCheck = 80.0f;
const float ARoadNetwork::s_fRoadWidth = 8.0f; // ASimJPTerrain::s_uiTerrainUIBlockSize
const float ARoadNetwork::s_fIntersectionRadius = 4.0f;
const unsigned char ARoadNetwork::s_iUICoordInvalid = 255;
const float ARoadNetwork::scm_fTemptationUpdateTime = 1.5f;
const int ARoadNetwork::scm_iTemptationsProcessedPerCycle = 10;
AUnitFactoryUnitType* ARoadNetwork::sm_pRoadUnitType = nullptr;

namespace
{

constexpr unsigned int CELL_SIZE = 8; // ASimJPTerrain::s_uiTerrainUIBlockSize
constexpr unsigned int SQUARE_SHIFT = 5;

enum RoadThing
{
	THING_NONE,
	THING_BENCH,
	THING_BIN
};

// What the terrain's cell has while the roads are saved.
unsigned int GetRoadContent(RoadThing thing, bool isDirty)
{
	switch (thing)
	{
	case THING_BENCH:
		return isDirty ? ASimJPTerrain::s_uiDirtyRoadWithBench : ASimJPTerrain::s_uiRoadWithBench;
	case THING_BIN:
		return isDirty ? ASimJPTerrain::s_uiDirtyRoadWithBin : ASimJPTerrain::s_uiRoadWithBin;
	default:
		return isDirty ? ASimJPTerrain::s_uiDirtyRoad : ASimJPTerrain::s_uiRoad;
	}
}

// False if a cell has no road.
bool ReadRoadContent(unsigned int content, RoadThing& thing, bool& isDirty)
{
	for (const RoadThing possibleThing : {THING_NONE, THING_BENCH, THING_BIN})
	{
		for (const bool isPossiblyDirty : {false, true})
		{
			if (content == GetRoadContent(possibleThing, isPossiblyDirty))
			{
				thing = possibleThing;
				isDirty = isPossiblyDirty;
				return true;
			}
		}
	}
	return false;
}

} // namespace

ARoadNetwork::ARoadNetwork()
    : m_pPoints(nullptr), m_uiSquareShift(0), m_iNumSquares(0), m_pTerrain(nullptr), m_fDirtTime(0.0f),
      m_fTemptationTime(0.0f), m_aAddonTypes(10, 0), m_iProcessedSquare(0), m_pNextProcessed(nullptr)
{
	LoadAddonNames();
}

ARoadNetwork::~ARoadNetwork()
{
	DestroyRoads();
	delete[] m_pPoints;
	for (int i = 0; i < m_aAddonTypes.GetNumElements(); ++i)
		delete m_aAddonTypes[i];
	sm_pRoadUnitType = nullptr;
}

void ARoadNetwork::Recompute()
{
}

void ARoadNetwork::Draw()
{
	for (int i = 0; i < m_iNumSquares * m_iNumSquares; ++i)
		for (ARoadPoint* point = m_pPoints[i].Begin(); point != m_pPoints[i].End(); point = point->Next())
			point->Draw();
}

void ARoadNetwork::StepRecompute()
{
}

bool ARoadNetwork::Create()
{
	m_pTerrain = AParkManager::GetTerrain();
	const unsigned int size = m_pTerrain->GetSizeX();
	m_uiSquareShift = SQUARE_SHIFT;
	m_iNumSquares = static_cast<int>(size >> SQUARE_SHIFT);
	if (static_cast<unsigned int>(m_iNumSquares) << SQUARE_SHIFT < size)
		++m_iNumSquares;
	m_pPoints = new TNodeList<ARoadPoint>[m_iNumSquares * m_iNumSquares];

	const TPCString name = Toshi::TSystem::GetCStringPool()->Get("road");
	sm_pRoadUnitType = AUnitManager::GetUnitManager()->GetUnitFactory()->GetUnitType(name);
	return true;
}

ARoadNetwork* ARoadNetwork::GetRoadNetwork()
{
	return AParkManager::GetRoadNetwork();
}

AUnitFactoryUnitType* ARoadNetwork::GetUnitTypeForRoad()
{
	return sm_pRoadUnitType;
}

bool ARoadNetwork::AreUnderRoadLimit()
{
	return static_cast<int>(sm_pRoadUnitType->GetNumUnits()) < sm_pRoadUnitType->GetNumUnitsAllowed();
}

void ARoadNetwork::Update(float time)
{
	m_fDirtTime = m_fDirtTime - time;
	if (m_fDirtTime < 0.0f)
	{
		m_fDirtTime = AConstants::GetFloatConstant(AConstantTypes::RoadDirtUpdatePeriod);
		CheckForAddDirty();
	}
	m_fTemptationTime = m_fTemptationTime - time;
	if (m_fTemptationTime < 0.0f)
	{
		m_fTemptationTime = scm_fTemptationUpdateTime;
		ProcessUnknowns(scm_iTemptationsProcessedPerCycle);
	}
}

void ARoadNetwork::Render(Toshi::TPlane*, unsigned int, Toshi::TTerrainSection* sections)
{
	ARoadPoint::StartUpdateRenderPoints();
	for (Toshi::TTerrainSection* section = sections; section; section = section->NextSection())
	{
		unsigned int sectionX;
		unsigned int sectionZ;
		section->GetPos(sectionX, sectionZ);
		// The middles of the section's four cells.
		const int left = static_cast<int>(sectionX) * 16 + 4;
		const int top = static_cast<int>(sectionZ) * 16 + 4;
		for (ARoadPoint* point : {GetRoadPoint(left, top), GetRoadPoint(left + 8, top), GetRoadPoint(left + 8, top + 8),
		                          GetRoadPoint(left, top + 8)})
			if (point)
				point->RenderAddon();
	}
	ARoadPoint::EndUpdateRenderPoints();
}

void ARoadNetwork::CreateRoad(const TVector2& start, const TVector2& end)
{
	if (!AreUnderRoadLimit())
		return;
	const float flattenHeight = AParkManager::GetParkManager()->GetBuildingFlattenHeight();
	jpog::LevelGround(start, CELL_SIZE, CELL_SIZE, flattenHeight);
	TVector2 position = start;
	TVector2 endPosition = end;
	ABlockPath::MakePositionValid(position, ABlockPath::sm_uiRoadBlockSize);
	ABlockPath::MakePositionValid(endPosition, ABlockPath::sm_uiRoadBlockSize);
	const auto isUnderWater = [](const TVector2& place)
	{
		return AParkManager::GetTerrain()->GetHeightField()->GetHeight(static_cast<unsigned int>(place.x),
		                                                               static_cast<unsigned int>(place.y)) < 0.0f;
	};
	if (isUnderWater(position) || isUnderWater(endPosition))
		return;

	ABlockPath path;
	const TVector2 way = position - endPosition;
	const bool isOnePoint = way.MagnitudeSq() < TMath::FLOATEPSILON;
	if (!isOnePoint)
	{
		if (!path.Initialise(position, endPosition, s_fMaxLengthScale))
			return;
		position = path.GetCurrent(); // the way goes from the end to the start
		path.Pop();
	}
	ARoadPoint* point = CreateRoadPoint(position, true);
	ConnectRoadPointToNeighbours(point);
	if (isOnePoint)
	{
		point->BuildDecals();
		return;
	}
	bool isLast = false;
	while (!isLast)
	{
		// The original also looks for water around the place, without any effect.
		jpog::LevelGround(position, CELL_SIZE, CELL_SIZE, flattenHeight);
		AParkManager::GetTerrainSelection()->RefreshTerrainObjects();
		position = path.GetCurrent();
		ConnectRoadPointToNeighbours(CreateRoadPoint(position, true));
		const bool canGoOn = AreUnderRoadLimit();
		isLast = path.Pop() || !canGoOn;
	}
}

ARoadPoint* ARoadNetwork::CreateRoadPoint(const TVector2& position, bool isPaid)
{
	const int x = TMath::RoundToInt(position.x);
	const int z = TMath::RoundToInt(position.y);
	if (ARoadPoint* point = GetRoadPoint(x, z))
		return point;
	auto* point = new ARoadPoint(x, z);
	m_pPoints[(x >> m_uiSquareShift) + (z >> m_uiSquareShift) * m_iNumSquares].InsertHead(point);
	if (isPaid)
	{
		const float height = -jpog::GetGroundHeight(position.x, position.y);
		AParkManager::GetPlayerInfo()->AddMoneyChange(TVector3(position.x, -5.0f + height, position.y),
		                                              -AConstants::GetIntConstant(AConstantTypes::PathCost), false);
	}
	return point;
}

bool ARoadNetwork::ConnectRoadPointToNeighbours(ARoadPoint* point)
{
	static const int OFFSETS[4][2] = {{-8, 0}, {8, 0}, {0, -8}, {0, 8}};
	bool isConnected = false;
	for (const auto& offset : OFFSETS)
	{
		const ARoadPoint::RoadPosition& position = point->GetPosition();
		ARoadPoint* neighbour = GetRoadPoint(position.m_sX + offset[0], position.m_sZ + offset[1]);
		if (!neighbour || point->IsConnected(neighbour))
			continue;
		auto* segment = new ARoadSegment(point, neighbour);
		if (point->AddSegment(segment, true))
		{
			neighbour->AddSegment(segment, true);
			isConnected = true;
		}
		else
			delete segment;
	}
	if (isConnected)
		point->UpdateAddonPosition();
	return isConnected;
}

void ARoadNetwork::AddRoadSegment(const TVector2& start, const TVector2& end, bool updateAddon)
{
	ARoadPoint* startPoint = CreateRoadPoint(start, false);
	ARoadPoint* endPoint = CreateRoadPoint(end, false);
	AddRoadSegment(*startPoint, *endPoint, updateAddon);
}

void ARoadNetwork::AddRoadSegment(ARoadPoint& start, ARoadPoint& end, bool updateAddon)
{
	auto* segment = new ARoadSegment(&start, &end);
	if (start.AddSegment(segment, updateAddon))
		end.AddSegment(segment, updateAddon);
	else
		delete segment;
}

void ARoadNetwork::DestroyRoadPoint(const TVector2& position)
{
	m_iProcessedSquare = 0;
	m_pNextProcessed = nullptr;
	if (ARoadPoint* point = GetRoadPoint(position))
		point->Destroy();
}

void ARoadNetwork::RemoveSegmentsOnRoadPoint(const TVector2& position)
{
	m_iProcessedSquare = 0;
	m_pNextProcessed = nullptr;
	if (ARoadPoint* point = GetRoadPoint(position))
		point->RemoveSegments();
}

void ARoadNetwork::RemoveRoadPoint(ARoadPoint* point)
{
	m_iProcessedSquare = 0;
	m_pNextProcessed = nullptr;
	if (TNodeList<ARoadPoint>* list = point->List())
		list->Remove(point);
}

void ARoadNetwork::DestroyRoads()
{
	m_iProcessedSquare = 0;
	m_pNextProcessed = nullptr;
	for (int i = 0; i < m_iNumSquares * m_iNumSquares; ++i)
		while (!m_pPoints[i].IsEmpty())
			m_pPoints[i].Begin()->Destroy();
	ARoadPoint::DestroyAllAddonModels();
}

void ARoadNetwork::SafeDestroyRoads()
{
	m_iProcessedSquare = 0;
	m_pNextProcessed = nullptr;
	for (int i = 0; i < m_iNumSquares * m_iNumSquares; ++i)
	{
		// From the start again after each one, as neighbours can go with it.
		for (bool isRemoved = true; isRemoved;)
		{
			isRemoved = false;
			for (ARoadPoint* point = m_pPoints[i].Begin(); point != m_pPoints[i].End() && !isRemoved;)
			{
				ARoadPoint* next = point->Next();
				isRemoved = point->RemoveSegments();
				point = next;
			}
		}
	}
}

Toshi::TTerrainDecal* ARoadNetwork::CreateAestheticRoadSegment(TVector2& start, TVector2& end)
{
	TVector2 along = end - start;
	along.Normalise();
	TVector2 side(-along.y, along.x);
	side.Multiply(s_fRoadWidth * 0.5f);
	along.Multiply(s_fIntersectionRadius); // the ends belong to the points there
	const float width = 0.5f * along.Magnitude();
	TVector2 corners[4] = {start + along + side, start + along - side, end - along - side, end - along + side};
	TVector2 uvs[4] = {TVector2(-width, 0.0f), TVector2(-width, 1.0f), TVector2(width, 1.0f), TVector2(width, 0.0f)};
	const bool isDirty = IsRoadDirty(static_cast<unsigned int>(start.x), static_cast<unsigned int>(start.y));
	return AParkManager::GetTerrain()->CreateDecal(0x10000000, corners, uvs, 4,
	                                               jpog::GetRoadMaterial(isDirty ? jpog::ROAD_DIRTY : jpog::ROAD_CLEAN),
	                                               2, 1.0f, nullptr);
}

ARoadPoint* ARoadNetwork::GetRoadPoint(const TVector3& position) const
{
	return GetRoadPoint(TMath::RoundToInt(position.x), TMath::RoundToInt(position.z));
}

ARoadPoint* ARoadNetwork::GetRoadPoint(const TVector2& position) const
{
	return GetRoadPoint(TMath::RoundToInt(position.x), TMath::RoundToInt(position.y));
}

ARoadPoint* ARoadNetwork::GetRoadPoint(int x, int z) const
{
	const unsigned int content = AParkManager::GetTerrain()->GetUIFlags(x, z);
	if (content != ASimJPTerrain::s_uiRoad && content != ASimJPTerrain::s_uiBuilding &&
	    content != ASimJPTerrain::s_uiFreeBuilding && content != ASimJPTerrain::s_uiFence &&
	    content < ASimJPTerrain::s_uiFreeBuildingHighRectBL)
		return nullptr;
	const TNodeList<ARoadPoint>& points = m_pPoints[(x >> m_uiSquareShift) + (z >> m_uiSquareShift) * m_iNumSquares];
	for (ARoadPoint* point = points.Begin(); point != points.End(); point = point->Next())
		if (point->GetPosition().m_sX == x && point->GetPosition().m_sZ == z)
			return point;
	return nullptr;
}

ARoadPoint* ARoadNetwork::GetClosestRoadPoint(const TVector3& position, float radius) const
{
	if (radius <= s_fMaxRangeForRoadFlagCheck)
	{
		const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
		const int left = std::max(TMath::RoundToInt(-radius + position.x), 0);
		const int top = std::max(TMath::RoundToInt(-radius + position.z), 0);
		const unsigned int right =
		    std::min(static_cast<unsigned int>(TMath::RoundToInt(radius + position.x) + 1), terrain.GetSizeX());
		const unsigned int bottom =
		    std::min(static_cast<unsigned int>(TMath::RoundToInt(radius + position.z) + 1), terrain.GetSizeZ());
		if (!terrain.IsRoadInRegion(left, top, right, bottom))
			return nullptr;
	}
	ARoadPoint* closest = nullptr;
	float closestDistance = radius * radius;
	for (int i = 0; i < m_iNumSquares * m_iNumSquares; ++i)
	{
		for (ARoadPoint* point = m_pPoints[i].Begin(); point != m_pPoints[i].End(); point = point->Next())
		{
			const TVector3 offset = position - point->GetPosition3D();
			const float distance = offset.MagnitudeSq();
			if (distance < closestDistance)
			{
				closestDistance = distance;
				closest = point;
			}
		}
	}
	return closest;
}

int ARoadNetwork::GetRoadCount()
{
	int count = 0;
	for (int i = 0; i < m_iNumSquares * m_iNumSquares; ++i)
		count += m_pPoints[i].Count();
	return count;
}

float ARoadNetwork::GetRoadDensityScore()
{
	float score = 0.0f;
	for (int i = 0; i < m_iNumSquares * m_iNumSquares; ++i)
	{
		for (ARoadPoint* point = m_pPoints[i].Begin(); point != m_pPoints[i].End(); point = point->Next())
		{
			const TNodeList<ARoadSegmentRefNode>& segments = point->GetSegments();
			for (ARoadSegmentRefNode* node = segments.Begin(); node != segments.End(); node = node->Next())
			{
				const int users = node->m_pSegment->GetUserCount();
				score = static_cast<float>(users * users) + score;
			}
		}
	}
	return score / (static_cast<float>(ARoadSegment::MAX_USERS) + static_cast<float>(ARoadSegment::MAX_USERS));
}

void ARoadNetwork::CheckForAddDirty()
{
	constexpr int MAX_CHANGES = 3;
	Toshi::TRandom& random = jpog::GetGameRandom();
	const bool canBeDirty = ARoadPoint::ShouldAnyRoadPointsBeDirty();
	const bool staysDirty = ARoadPoint::ShouldAllExistingRoadPointsBeDirty();
	int numChanges = 0;
	for (int i = 0; i < m_iNumSquares * m_iNumSquares; ++i)
	{
		for (ARoadPoint* point = m_pPoints[i].Begin(); point != m_pPoints[i].End(); point = point->Next())
		{
			if (point->HasJustBeenCleaned())
			{
				if (AConstants::GetFloatConstant(AConstantTypes::RoadDirtKeepJustCleanChance) <= random.GetFloat())
				{
					point->StopJustBeingCleaned();
					++numChanges;
				}
			}
			else
			{
				const bool isClean = point->IsClean();
				bool shouldBeDirty = true;
				if (isClean ||
				    (AConstants::GetFloatConstant(AConstantTypes::RoadDirtKeepDirtyChance) <= random.GetFloat() &&
				     !staysDirty))
					shouldBeDirty = canBeDirty && point->ShouldRoadPointBeDirty();
				if (isClean == shouldBeDirty)
				{
					if (shouldBeDirty)
						point->MakeDirty();
					else
						point->MakeClean();
					++numChanges;
				}
			}
			if (numChanges >= MAX_CHANGES)
				break; // as in the original: only out of this square, so the others change one each
		}
	}
}

bool ARoadNetwork::IsRoadDirty(unsigned int x, unsigned int z)
{
	Toshi::TRandom random;
	random.SetSeed(x << 16 | z);
	const AParkStatistics& statistics = *AParkManager::GetParkStats();
	const auto getTotal = [&statistics](AParkStatistics::StatisticType type)
	{ return static_cast<int>(statistics.GetStatistic(type).GetTotal()); };
	const int uncleaned = getTotal(AParkStatistics::STATISTIC_VISITOR_POPULATION) -
	                      20 * getTotal(AParkStatistics::STATISTIC_CLEANER_POPULATION);
	if (uncleaned <= 0)
		return false;
	return random.GetInt(std::max(5 - uncleaned / 20, 0)) == 0;
}

ARoadAddonType* ARoadNetwork::GetRoadAddonType(int index)
{
	return m_aAddonTypes[index];
}

int ARoadNetwork::GetRandomRoadAddonTypeIndexForStyle(ARoadAddonType::PositionStyle style)
{
	jpog::WeightedChoice<int> choice;
	for (int i = 0; i < m_aAddonTypes.GetNumElements(); ++i)
		choice.Add(m_aAddonTypes[i]->GetPositionStyle() == style ? m_aAddonTypes[i]->GetAutoWeight() : 0);
	return choice.GetTotal() != 0 ? choice.Choose() : -1;
}

int ARoadNetwork::GetRoadAddonTypeIndexForModel(TCString model)
{
	for (int i = 0; i < m_aAddonTypes.GetNumElements(); ++i)
		if (model.CompareNoCase(m_aAddonTypes[i]->GetModelName().GetCString(), -1) == 0)
			return i;
	return -1;
}

int ARoadNetwork::GetBinRoadAddonIndex()
{
	return GetRoadAddonTypeIndexForModel("bin");
}

int ARoadNetwork::GetBenchRoadAddonIndex()
{
	return GetRoadAddonTypeIndexForModel("bench");
}

void ARoadNetwork::PreSerialise()
{
	const int binIndex = GetBinRoadAddonIndex();
	const int benchIndex = GetBenchRoadAddonIndex();
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	for (int i = 0; i < m_iNumSquares * m_iNumSquares; ++i)
	{
		for (ARoadPoint* point = m_pPoints[i].Begin(); point != m_pPoints[i].End(); point = point->Next())
		{
			const int addon = point->GetAddonIndex();
			const RoadThing thing = addon == binIndex ? THING_BIN : addon == benchIndex ? THING_BENCH : THING_NONE;
			const unsigned int content = GetRoadContent(thing, point->IsDirty());
			const ARoadPoint::RoadPosition& position = point->GetPosition();
			if (terrain.GetUIFlags(position.m_sX, position.m_sZ) != content)
				terrain.SetUIFlags(position.m_sX, position.m_sZ, content);
		}
	}
}

bool ARoadNetwork::Serialise(ASaveData&)
{
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	RoadThing thing;
	bool isDirty;
	for (unsigned int z = 0; z < terrain.GetSizeZ(); z += CELL_SIZE)
		for (unsigned int x = 0; x < terrain.GetSizeX(); x += CELL_SIZE)
			if (ReadRoadContent(terrain.GetUIFlags(x, z), thing, isDirty) && (thing != THING_NONE || isDirty))
				terrain.SetUIFlags(x, z, ASimJPTerrain::s_uiRoad);
	return true;
}

bool ARoadNetwork::Deserialise(ASaveData&)
{
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int binIndex = GetBinRoadAddonIndex();
	const int benchIndex = GetBenchRoadAddonIndex();
	for (unsigned int z = 0; z < terrain.GetSizeZ(); z += CELL_SIZE)
	{
		for (unsigned int x = 0; x < terrain.GetSizeX(); x += CELL_SIZE)
		{
			RoadThing thing;
			bool isDirty;
			const unsigned int content = terrain.GetUIFlags(x, z);
			if (!ReadRoadContent(content, thing, isDirty))
				continue;
			const TVector2 position(static_cast<float>(x + CELL_SIZE / 2), static_cast<float>(z + CELL_SIZE / 2));
			ARoadPoint* point = CreateRoadPoint(position, false);
			if (isDirty)
				point->MakeDirty();
			if (thing != THING_NONE)
				point->SetAddonPiece(thing == THING_BIN ? binIndex : benchIndex, nullptr);
			if (content != ASimJPTerrain::s_uiRoad)
				terrain.SetUIFlags(x, z, ASimJPTerrain::s_uiRoad);
			// The neighbours that already have a point.
			if (x != 0 && terrain.GetUIFlags(x - CELL_SIZE, z) == ASimJPTerrain::s_uiRoad)
				AddRoadSegment(position, TVector2(position.x - static_cast<float>(CELL_SIZE), position.y), false);
			if (z != 0 && terrain.GetUIFlags(x, z - CELL_SIZE) == ASimJPTerrain::s_uiRoad)
				AddRoadSegment(position, TVector2(position.x, position.y - static_cast<float>(CELL_SIZE)), false);
		}
	}
	return true;
}

void ARoadNetwork::PostDeserialise()
{
	for (int i = 0; i < m_iNumSquares * m_iNumSquares; ++i)
		for (ARoadPoint* point = m_pPoints[i].Begin(); point != m_pPoints[i].End(); point = point->Next())
			point->UpdateAddonPosition();
	m_iProcessedSquare = 0;
	m_pNextProcessed = nullptr;
	ProcessUnknowns(100);
}

void ARoadNetwork::SerialiseRoadPointPtr(ASaveData& data, const ARoadPoint* point)
{
	unsigned char cellX = s_iUICoordInvalid;
	unsigned char cellZ = s_iUICoordInvalid;
	if (point)
	{
		cellX = static_cast<unsigned char>(point->GetPosition().m_sX / CELL_SIZE);
		cellZ = static_cast<unsigned char>(point->GetPosition().m_sZ / CELL_SIZE);
	}
	data.PutValue("RoadPointX", cellX);
	data.PutValue("RoadPointZ", cellZ);
}

void ARoadNetwork::DeserialiseRoadPointPtr(ASaveData& data, ARoadPoint*& point)
{
	unsigned char cellX;
	unsigned char cellZ;
	data.GetValue("RoadPointX", cellX);
	data.GetValue("RoadPointZ", cellZ);
	if (cellX == s_iUICoordInvalid)
		point = nullptr;
	else
		point = GetRoadPoint(static_cast<int>(CELL_SIZE / 2 + cellX * CELL_SIZE),
		                     static_cast<int>(CELL_SIZE / 2 + cellZ * CELL_SIZE));
}

void ARoadNetwork::AddObstacle(TVector2*, int, bool)
{
}

void ARoadNetwork::AddObstacle(AZone&)
{
}

void ARoadNetwork::BuildBaseZone()
{
}

void ARoadNetwork::LoadAddonNames()
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load("Data/RoadAdd.ini", properties))
		return;
	const PPropertyValue* types = properties.GetProperty(Toshi::TSystem::GetCStringPool()->Get("Types"));
	const PProperties& list = *types->GetProperties();
	for (auto it = list.Begin(); it != list.End(); ++it)
	{
		auto* type = new ARoadAddonType;
		type->Initialise(it->GetValue()->GetProperties());
		m_aAddonTypes.Push(type);
	}
}

void ARoadNetwork::ProcessUnknowns(int count)
{
	const int numSquares = m_iNumSquares * m_iNumSquares;
	if (numSquares == 0) // the original reads the first square
		return;
	int processed = 0;
	bool hasChanged = true;
	while (hasChanged) // whole rounds, until nothing changes
	{
		hasChanged = false;
		for (int i = 0; i < numSquares; ++i)
		{
			const TNodeList<ARoadPoint>& points = m_pPoints[m_iProcessedSquare];
			if (!m_pNextProcessed)
				m_pNextProcessed = points.Begin();
			while (m_pNextProcessed != points.End())
			{
				ARoadPoint* point = m_pNextProcessed;
				m_pNextProcessed = point->Next();
				if (!point->IsTemptatationChanged())
					continue;
				hasChanged = true;
				point->ProcessTemptations();
				if (++processed > count)
					return;
			}
			m_pNextProcessed = nullptr;
			m_iProcessedSquare = (m_iProcessedSquare + 1) % numSquares;
		}
	}
}
