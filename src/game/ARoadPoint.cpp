#include "game/ARoadPoint.h"

#include "game/AActualStaffControllerList.h"
#include "game/AAnimationSystem.h"
#include "game/AConstants.h"
#include "game/AFadeDist.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AModel.h"
#include "game/AModelRepos.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/ARoadIntersection.h"
#include "game/ARoadNetwork.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASteer.h"
#include "game/ATreeManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitRoadBuilding.h"
#include "game/AVisitorTemptation.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/terrain/TTerrainDecal.h"
#include "toshi/terrain/TTerrainDecalMesh.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TTerrainDecalMesh;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(ARoadPoint, TObject, 0x10000)

const int ARoadPoint::scm_iBuildingEffectDist = 300;
const int ARoadPoint::scm_iMaxSegments = 16;
int ARoadPoint::m_iActiveVisibleList = 0;
TNodeList<ARoadPoint::ARoadAddonNode> ARoadPoint::m_aoVisibleAddons[2];
TNodeList<ARoadPoint::ARoadAddonNode> ARoadPoint::m_oFreeNodes;

namespace
{

constexpr unsigned int CELL_SHIFT = 3; // ASimJPTerrain::s_uiTerrainUIShift
constexpr int HALF_CELL = 4;

// The roads in one of the four cells of a terrain section.
class SectionRoads
{
public:
	explicit SectionRoads(const ARoadPoint::RoadPosition& position)
	{
		const unsigned int cellX = static_cast<unsigned int>(position.m_sX) >> CELL_SHIFT;
		const unsigned int cellZ = static_cast<unsigned int>(position.m_sZ) >> CELL_SHIFT;
		m_pDecals = &AParkManager::GetTerrain()->GetSection(cellX / 2, cellZ / 2)->GetDecalMesh();
		m_uiCell = cellX % 2 + cellZ % 2 * 2;
	}

	// `exits` are the sides to which the road goes on.
	void Set(unsigned int exits, bool isRoad, bool isDirty)
	{
		const unsigned int shift = m_uiCell * 4;
		const unsigned int exitMask = (m_pDecals->GetExitMask() & ~(0xFu << shift)) | exits << shift;
		unsigned int blockMask = m_pDecals->GetBlockMask() & ~(0x11u << m_uiCell);
		if (isRoad)
			blockMask |= 1u << m_uiCell;
		if (isDirty)
			blockMask |= 0x10u << m_uiCell;
		m_pDecals->SetMasks(exitMask, static_cast<unsigned char>(blockMask));
	}

private:
	TTerrainDecalMesh* m_pDecals;
	unsigned int m_uiCell;
};

AModelRepos& GetModels()
{
	return *jpog::GetAnimationSystem()->GetModelRepos();
}

ALensFlareGroupParticles* GetFlares(int type)
{
	return type == ALensFlareGroupParticles::NUM_TYPES ? nullptr : AParkManager::GetGroupFlares();
}

} // namespace

ARoadPoint::ARoadPoint()
    : m_oPosition{0, 0}, m_pIntersection(nullptr), m_pRoadDecal(nullptr), m_pSelectionDecal(nullptr), m_apOtherDecals{},
      m_pAddon(nullptr), m_uiFlags(0), m_uiConnections(0)
{
	ARoadNetwork::GetUnitTypeForRoad()->IncrUnitCount();
}

ARoadPoint::ARoadPoint(int x, int z) : ARoadPoint()
{
	m_oPosition.m_sX = static_cast<short>(x);
	m_oPosition.m_sZ = static_cast<short>(z);
	AParkManager::GetSafariNetworkManager()->RemoveRoadDecal(x, z);
	AParkManager::GetTerrain()->SetUIFlags(x, z, ASimJPTerrain::s_uiRoad);
	AParkManager::GetTreeManager()->ResetCacheRegion(x - 12, z - 12, x + 12, z + 12, true);
}

ARoadPoint::~ARoadPoint()
{
	ARoadNetwork::GetUnitTypeForRoad()->DecrUnitCount();
	AUnitManager* manager = AUnitManager::GetUnitManager();
	if (manager && !manager->IsDying()) // the original also checks that the game isn't ending
	{
		TNodeList<AUnit>& units = manager->GetUnitList();
		for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
			if (!unit->IsDying())
				unit->GetSteer().RoadPointInvalidated(this);
	}
	SectionRoads(m_oPosition).Set(0, false, false);
	if (m_pRoadDecal)
	{
		TVector2 position = GetPosition2D();
		m_pRoadDecal->RemoveTrisWithMatchingPos2(position);
		if (m_pRoadDecal->GetNumPolys() == 0)
			jpog::DestroyDecal(m_pRoadDecal);
	}
	jpog::DestroyDecal(m_pSelectionDecal);
	AParkManager::GetTerrain()->SetUIFlags(m_oPosition.m_sX, m_oPosition.m_sZ, 0);
	delete m_pIntersection;
	ARoadNetwork::GetRoadNetwork()->RemoveRoadPoint(this);
	ClearAddonPiece();
}

void ARoadPoint::Destroy()
{
	SetFlag(FLAG_INVALID);
	RemoveAllBuildings();
	DeleteAllSegments();
	delete this;
}

bool ARoadPoint::RemoveSegments()
{
	if (GetNumBuildings() == 0)
		SetFlag(FLAG_INVALID);
	DeleteAllSegments();
	if (RemoveEmptySelf())
		return true;
	BuildDecals();
	UpdateAddonPosition();
	return false;
}

bool ARoadPoint::IsValid() const
{
	return (m_uiFlags & FLAG_INVALID) == 0;
}

TVector3 ARoadPoint::GetPosition3D() const
{
	return TVector3(m_oPosition.m_sX, 0.0f, m_oPosition.m_sZ);
}

TVector2 ARoadPoint::GetPosition2D() const
{
	return TVector2(m_oPosition.m_sX, m_oPosition.m_sZ);
}

const ARoadPoint::RoadPosition& ARoadPoint::GetPosition() const
{
	return m_oPosition;
}

bool ARoadPoint::AddSegment(ARoadSegment* segment, bool updateAddon)
{
	const unsigned char direction = GetSegmentDir(segment);
	if (m_uiConnections & direction)
		return false;
	m_oSegments.InsertTail(new ARoadSegmentRefNode(segment));
	AddIntersectionIfNeeded(false);
	m_uiConnections |= direction;
	BuildDecals();
	SafeDirtyTemptation();
	if (updateAddon)
		UpdateAddonPosition();
	return true;
}

void ARoadPoint::RemoveSegment(ARoadSegment* segment, bool updateAddon)
{
	for (ARoadSegmentRefNode* node = m_oSegments.Begin(); node != m_oSegments.End(); node = node->Next())
	{
		if (node->m_pSegment.Get() != segment)
			continue;
		CheckRemoveCausesEmpty();
		m_uiConnections &= ~GetSegmentDir(segment);
		m_oSegments.Remove(node);
		delete node;
		RemoveIntersectionIfNotNeeded();
		if (RemoveEmptySelf())
			return;
		BuildDecals();
		if (updateAddon)
			UpdateAddonPosition();
		return;
	}
}

bool ARoadPoint::IsConnected(ARoadPoint* other) const
{
	return GetSegmentForRoadPoint(other) != nullptr;
}

bool ARoadPoint::DoesConnectionExist(CONNECTION_FLAGS connection)
{
	return (m_uiConnections & connection) != 0;
}

int ARoadPoint::GetNumRoadNeighbours()
{
	int count = 0;
	for (unsigned int connections = m_uiConnections; connections != 0; connections >>= 1)
		count += connections & 1;
	return count;
}

int ARoadPoint::GetNumSegments() const
{
	return m_oSegments.Count();
}

TNodeList<ARoadSegmentRefNode>& ARoadPoint::GetRoadSegmentList()
{
	return m_oSegments;
}

const TNodeList<ARoadSegmentRefNode>& ARoadPoint::GetSegments() const
{
	return m_oSegments;
}

ARoadSegment* ARoadPoint::GetRandomSegment(const ARoadPoint* except) const
{
	if (m_oSegments.IsEmpty())
		return nullptr;
	if (m_oSegments.Count() == 1)
		return m_oSegments.Begin()->m_pSegment.Get();
	int index = jpog::GetGameRandom().GetInt(m_oSegments.Count() - (except ? 1 : 0));
	for (ARoadSegmentRefNode* node = m_oSegments.Begin(); node != m_oSegments.End(); node = node->Next())
		if (node->m_pSegment->GetOtherEnd(this) != except && index-- == 0)
			return node->m_pSegment.Get();
	return m_oSegments.Begin()->m_pSegment.Get();
}

ARoadSegment* ARoadPoint::GetRandomNonFullSegment(const ARoadSegment* last, bool onlyDirty) const
{
	if (m_oSegments.Count() == 1)
	{
		ARoadSegment* segment = m_oSegments.Begin()->m_pSegment.Get();
		// As in the original: here, dirty places are the ones that are left out.
		if (segment->IsFull() || (onlyDirty && segment->GetOtherEnd(this)->IsDirty()))
			return nullptr;
		return segment;
	}
	std::vector<ARoadSegment*> segments;
	ARoadSegment* back = nullptr;
	for (ARoadSegmentRefNode* node = m_oSegments.Begin(); node != m_oSegments.End(); node = node->Next())
	{
		ARoadSegment* segment = node->m_pSegment.Get();
		if (segment->IsFull() || (onlyDirty && segment->GetOtherEnd(this)->IsClean()))
			continue;
		if (segment == last)
			back = segment;
		else
			segments.push_back(segment);
	}
	if (segments.empty())
		return back;
	return segments[jpog::GetGameRandom().GetInt(static_cast<int>(segments.size()))];
}

ARoadSegment* ARoadPoint::GetOtherSegment(const ARoadSegment& segment) const
{
	if (m_oSegments.Count() == 2)
		for (ARoadSegmentRefNode* node = m_oSegments.Begin(); node != m_oSegments.End(); node = node->Next())
			if (node->m_pSegment.Get() != &segment)
				return node->m_pSegment.Get();
	return nullptr;
}

ARoadSegment* ARoadPoint::GetSegmentForRoadPoint(const ARoadPoint* other) const
{
	for (ARoadSegmentRefNode* node = m_oSegments.Begin(); node != m_oSegments.End(); node = node->Next())
		if (node->m_pSegment->GetOtherEnd(this) == other)
			return node->m_pSegment.Get();
	return nullptr;
}

bool ARoadPoint::IsIntersection() const
{
	return m_pIntersection != nullptr;
}

ARoadIntersection* ARoadPoint::GetRoadIntersection() const
{
	return m_pIntersection;
}

void ARoadPoint::AddBuilding(AUnitBuilding* building, bool updateAddon)
{
	if (IsLinkedToBuilding(building->GetUID()))
		return;
	AddIntersectionIfNeeded(true);
	m_pIntersection->AddBuilding(building);
	m_uiConnections |= GetBuildingDir(building);
	SafeDirtyTemptation();
	if (updateAddon)
		UpdateAddonPosition();
}

void ARoadPoint::RemoveBuilding(AUnitBuilding& building)
{
	if (m_pIntersection && m_pIntersection->RemoveBuilding(&building))
	{
		RemoveIntersectionIfNotNeeded();
		m_uiConnections &= ~GetBuildingDir(&building);
		BuildDecals();
		UpdateAddonPosition();
	}
	RemoveEmptySelf();
}

bool ARoadPoint::IsLinkedToBuilding(unsigned int unitID) const
{
	const int count = GetNumBuildings();
	for (int i = 0; i < count; ++i)
		if (m_pIntersection->GetBuilding(i)->GetUID() == unitID)
			return true;
	return false;
}

int ARoadPoint::GetNumBuildings() const
{
	return m_pIntersection ? m_pIntersection->GetNumBuildings() : 0;
}

AKinematicsObstructionArray* ARoadPoint::GetKinematicsObstructionArray() const
{
	return m_pIntersection ? m_pIntersection->GetKinematicsObstructionArray() : nullptr;
}

void ARoadPoint::SetToSafariPoint()
{
	SetFlag(FLAG_SAFARI_POINT);
	AParkManager::GetTerrain()->SetUIFlags(m_oPosition.m_sX, m_oPosition.m_sZ, ASimJPTerrain::s_uiSafariPoint);
}

void ARoadPoint::SetAttachmentBuilding(bool isAttachment)
{
	SetFlag(FLAG_ATTACHMENT_BUILDING, isAttachment);
}

bool ARoadPoint::IsAttachmentBuilding() const
{
	return (m_uiFlags & FLAG_ATTACHMENT_BUILDING) != 0;
}

bool ARoadPoint::DoesSatisfyDrive(unsigned char) const
{
	return false;
}

const AVisitorTemptation* ARoadPoint::GetTemptation() const
{
	return m_pIntersection ? &m_pIntersection->GetTemptation() : nullptr;
}

void ARoadPoint::GetDecisionTemptations(AVisitorTemptationRef* const buildings, int& numBuildings,
                                        AVisitorTemptationRef* const roads, int& numRoads) const
{
	if (m_pIntersection)
	{
		m_pIntersection->GetDecisionTemptations(*this, buildings, numBuildings, roads, numRoads);
		return;
	}
	numBuildings = 0;
	numRoads = 0;
}

void ARoadPoint::SafeDirtyTemptation()
{
	if (m_pIntersection)
		SetTemptationChanged();
}

void ARoadPoint::SetTemptationChanged()
{
	SetFlag(FLAG_TEMPTATION_CHANGED);
}

bool ARoadPoint::IsTemptatationChanged()
{
	return GetFlag(FLAG_TEMPTATION_CHANGED) && m_pIntersection;
}

bool ARoadPoint::ProcessTemptations()
{
	AVisitorTemptation temptation;
	GetHighestTemptations(temptation);
	bool hasDropped = GetFlag(FLAG_EXIT_OR_SAFE_DROPPED);
	if (m_pIntersection->GetTemptation().Set(temptation, hasDropped))
		MarkNeighboursAsChanged();
	else
		hasDropped = false;
	SetFlag(FLAG_EXIT_OR_SAFE_DROPPED, hasDropped);
	if (!hasDropped) // otherwise once more, as the others don't count this one now
		ClearTemptationChanged();
	return true;
}

void ARoadPoint::MakeDirty()
{
	ClearFlag(FLAG_JUST_CLEANED);
	SetFlag(FLAG_DIRTY);
	BuildDecals();
}

void ARoadPoint::MakeClean()
{
	ClearFlag(FLAG_DIRTY);
	SetFlag(FLAG_JUST_CLEANED);
	BuildDecals();
}

void ARoadPoint::StopJustBeingCleaned()
{
	ClearFlag(FLAG_JUST_CLEANED);
}

bool ARoadPoint::IsDirty() const
{
	return (m_uiFlags & FLAG_DIRTY) != 0;
}

bool ARoadPoint::IsClean() const
{
	return !IsDirty();
}

bool ARoadPoint::HasJustBeenCleaned() const
{
	return (m_uiFlags & FLAG_JUST_CLEANED) != 0;
}

bool ARoadPoint::ShouldRoadPointBeDirty() const
{
	const int level = AParkManager::GetParkInfo()->GetCleanerVisitorLevel();
	if (level == 0)
		return false;
	const auto getConstant = [](int constant)
	{ return AConstants::GetFloatConstant(static_cast<AConstantTypes::eFloatConstants>(constant)); };
	float chance = getConstant(AConstantTypes::RoadDirtChance_LotsCleaners + level);
	const int binEffectDistance = AConstants::GetIntConstant(AConstantTypes::BinEffectDist);
	const int binDistance = GetDistToBin(binEffectDistance, nullptr);
	if (binDistance <= binEffectDistance)
		chance = chance * getConstant(AConstantTypes::RoadDirtChance_Bin_0 + std::min(binDistance, 4));
	if (IsClean())
	{
		const int highPopulation = AConstants::GetIntConstant(AConstantTypes::RoadDirtHighPathPopulation);
		int population = 0;
		for (ARoadSegmentRefNode* node = m_oSegments.Begin(); node != m_oSegments.End(); node = node->Next())
			population += node->m_pSegment->GetUserCount();
		population = std::min(population, highPopulation);
		chance = chance * (static_cast<float>(population) / static_cast<float>(highPopulation));
	}
	return jpog::GetGameRandom().GetFloat() < chance;
}

bool ARoadPoint::ShouldAnyRoadPointsBeDirty()
{
	return AParkManager::GetParkInfo()->GetCleanerVisitorLevel() > 0;
}

bool ARoadPoint::ShouldAllExistingRoadPointsBeDirty()
{
	const bool hasCleaners = AParkManager::GetParkManager()->GetCleanerControllerList()->GetNumControllers() != 0;
	return !hasCleaners || AParkManager::GetParkInfo()->GetCleanerVisitorLevel() >= AParkInfo::CLEANERS_TOO_FEW;
}

void ARoadPoint::BuildDecals()
{
	TTerrainDecalMesh::SetMaterials(jpog::GetRoadMaterial(jpog::ROAD_CLEAN), jpog::GetRoadMaterial(jpog::ROAD_DIRTY));
	unsigned int exits = 0;
	for (int side = 0; side < 4; ++side)
		if (m_uiConnections & 1 << side * 2)
			exits |= 1u << side;
	SectionRoads(m_oPosition).Set(exits, true, IsDirty());
}

void ARoadPoint::SetSelectionInvalid()
{
	Toshi::TLightingNode* lights = jpog::GetSceneLights(jpog::LIGHTS_INVALID);
	SetLights(lights, lights);
	jpog::DestroyDecal(m_pSelectionDecal); // the original does it twice

	// The road's square, and its picture. The other pictures of the decal's polygon are smaller.
	const TVector2 position = GetPosition2D();
	const float half = ARoadNetwork::s_fRoadWidth * 0.5f;
	const float quarter = 0.2f * half;
	TVector2 corners[4] = {
	    TVector2(position.x + half, position.y - half), TVector2(position.x + half, position.y + half),
	    TVector2(position.x - half, position.y + half), TVector2(position.x - half, position.y - half)};
	TVector2 cornerUVs[4] = {TVector2(1.0f, 0.0f), TVector2(1.0f, 1.0f), TVector2(0.0f, 1.0f), TVector2(0.0f, 0.0f)};
	TVector2 centre = position;
	TVector2 centreUV(0.5f, 0.5f);
	TVector2 polygon[4] = {
	    TVector2(position.x - quarter, position.y + quarter), TVector2(position.x + quarter, position.y + quarter),
	    TVector2(position.x - quarter, position.y - quarter), TVector2(position.x + quarter, position.y - quarter)};
	TVector2 polygonUVs[4] = {TVector2(0.0f, 0.0f), TVector2(1.0f, 0.0f), TVector2(1.0f, 1.0f), TVector2(0.0f, 1.0f)};
	m_pSelectionDecal = AParkManager::GetTerrain()->CreateDecal(
	    0x40000002, polygon, polygonUVs, 4, jpog::GetRoadMaterial(jpog::ROAD_INVALID), 3, 1.0f, lights);

	const Toshi::TVector4& ambient = lights->GetAmbientColour();
	const auto toByte = [](float value) { return static_cast<unsigned int>(static_cast<int>(value * 255.0f)); };
	const unsigned int colour = 0xFF000000 | toByte(ambient.x) << 16 | toByte(ambient.y) << 8 | toByte(ambient.z);
	for (int i = 0; i < 4; ++i)
	{
		// The picture has a road along one side, which is turned to where the road goes on.
		const bool isAlongZ = i % 2 == 1;
		const bool isConnected = (m_uiConnections & 1 << i * 2) != 0;
		const int turn = isConnected == isAlongZ ? 1 : 0;
		m_pSelectionDecal->AddTriangeToPolyList(corners[i], centre, corners[(i + 1) % 4], cornerUVs[(i + turn) % 4],
		                                        centreUV, cornerUVs[(i + turn + 1) % 4], colour, colour, colour);
	}
}

void ARoadPoint::SetSelectionNone()
{
	SetLights(jpog::GetSceneLights(jpog::LIGHTS_MODELS), jpog::GetSceneLights(jpog::LIGHTS_GROUND));
	jpog::DestroyDecal(m_pSelectionDecal);
	m_pSelectionDecal = nullptr;
}

void ARoadPoint::SetAutomaticAddonPiece()
{
	if (IsAttachmentBuilding())
		return;
	Toshi::TRandom random;
	random.SetSeed(static_cast<int>(m_oPosition.m_sX) | static_cast<unsigned int>(m_oPosition.m_sZ) << 16);
	int offset[2];
	TVector3 direction;
	ARoadAddonType::PositionStyle style = ARoadAddonType::STYLE_NONE;
	DetermineAddonPosition(offset, direction, style);
	if (random.GetFloat() < ARoadAddonType::GetChanceForStyle(style))
		CreateAddonPiece(ARoadNetwork::GetRoadNetwork()->GetRandomRoadAddonTypeIndexForStyle(style), offset, direction,
		                 nullptr);
	else
		ClearAddonPiece();
}

void ARoadPoint::SetAddonPiece(int type, AInstanceNode* model)
{
	int offset[2];
	TVector3 direction;
	ARoadAddonType::PositionStyle style = ARoadNetwork::GetRoadNetwork()->GetRoadAddonType(type)->GetPositionStyle();
	DetermineAddonPosition(offset, direction, style);
	CreateAddonPiece(type, offset, direction, model);
}

void ARoadPoint::UpdateAddonPosition()
{
	ARoadAddonType* type = GetAddonType();
	if (!type || type->GetAutoWeight() != 0)
	{
		SetAutomaticAddonPiece();
		return;
	}
	int offset[2];
	TVector3 direction;
	ARoadAddonType::PositionStyle style = type->GetPositionStyle();
	DetermineAddonPosition(offset, direction, style);
	SetAddonPosition(offset, direction);
}

void ARoadPoint::ClearAddonPiece()
{
	if (!m_pAddon)
		return;
	ARoadAddonType* type = GetAddonType();
	if (AUnitFactoryUnitType* unitType = type->GetUnitFactoryType())
		unitType->DecrUnitCount();
	if (ALensFlareGroupParticles* flares = GetFlares(type->GetParticleType()))
		flares->Remove(type->GetParticleType(), m_pAddon->m_iFlare);
	GetModels().DeInstantiateModel(m_pAddon->m_pModel, true);
	if (TNodeList<ARoadAddonNode>* list = m_pAddon->List())
		list->Remove(m_pAddon);
	delete m_pAddon;
	m_pAddon = nullptr;
}

int ARoadPoint::GetAddonIndex() const
{
	return m_pAddon ? m_pAddon->m_iType : -1;
}

ARoadAddonType* ARoadPoint::GetAddonType()
{
	const int type = GetAddonIndex();
	return type == -1 ? nullptr : ARoadNetwork::GetRoadNetwork()->GetRoadAddonType(type);
}

Toshi::TGFXFileInstanceObject* ARoadPoint::GetAddonObject()
{
	if (m_pAddon && m_pAddon->m_pModel->m_pInstanceObj)
		return m_pAddon->m_pModel->GetInstance();
	return nullptr;
}

void ARoadPoint::DetermineAddonPosition(int* const offset, TVector3& direction, ARoadAddonType::PositionStyle& style)
{
	// Which corner of the cell the thing is near: another one in neighbouring cells.
	const bool isOddX = (static_cast<unsigned int>(m_oPosition.m_sX) >> CELL_SHIFT) % 2 != 0;
	const bool isOddZ = (static_cast<unsigned int>(m_oPosition.m_sZ) >> CELL_SHIFT) % 2 != 0;
	const int sideX = isOddX == isOddZ ? -1 : 1;
	const int sideZ = isOddX ? -1 : 1;
	// Whether the road goes on to its sides and to the opposite ones.
	const bool isSideX = DoesConnectionExist(sideX > 0 ? CONNECTION_POS_X : CONNECTION_NEG_X);
	const bool isSideZ = DoesConnectionExist(sideZ > 0 ? CONNECTION_POS_Z : CONNECTION_NEG_Z);
	const bool isOppositeX = DoesConnectionExist(sideX > 0 ? CONNECTION_NEG_X : CONNECTION_POS_X);
	const bool isOppositeZ = DoesConnectionExist(sideZ > 0 ? CONNECTION_NEG_Z : CONNECTION_POS_Z);
	if (style == ARoadAddonType::STYLE_NONE)
	{
		const int count = isSideX + isSideZ + isOppositeX + isOppositeZ;
		if (count == 2)
			style = ARoadAddonType::STYLE_STRAIGHT;
		else if (count == 4)
			style = ARoadAddonType::STYLE_CROSSROAD;
		else
			style = ARoadAddonType::STYLE_T_INTERSECTION;
	}

	const bool isTIntersection = style == ARoadAddonType::STYLE_T_INTERSECTION;
	if (isTIntersection && !(isSideX && isSideZ && isOppositeX && isOppositeZ))
	{
		// In the middle of a side without a road.
		bool isOnX;
		int side = HALF_CELL - 1;
		if (!isSideX || !isSideZ)
			isOnX = isSideZ || (!isSideX && isOppositeX && !isOppositeZ);
		else
		{
			isOnX = isOppositeZ;
			side = -side;
		}
		const float back = side > 0 ? -1.0f : 1.0f;
		offset[0] = isOnX ? side * sideX : 0;
		offset[1] = isOnX ? 0 : side * sideZ;
		direction.x = isOnX ? back * static_cast<float>(sideX) : 0.0f;
		direction.y = 0.0f;
		direction.z = isOnX ? 0.0f : back * static_cast<float>(sideZ);
	}
	else
	{
		const int distance = isTIntersection ? HALF_CELL : HALF_CELL - 1;
		offset[0] = distance * sideX;
		offset[1] = distance * sideZ;
		direction.x = isSideX ? 0.0f : -static_cast<float>(sideX);
		direction.y = 0.0f;
		direction.z = isSideX ? -static_cast<float>(sideZ) : 0.0f;
	}
	direction.RotateY(TMath::HALF_PI);
}

void ARoadPoint::DetermineCurrentAddonActualPosition(TVector3& position, TVector3& direction)
{
	int offset[2];
	ARoadAddonType::PositionStyle style = GetAddonType()->GetPositionStyle();
	DetermineAddonPosition(offset, direction, style);
	ConvertOffsetToPosition(offset, position);
	direction.RotateY(-TMath::HALF_PI);
}

void ARoadPoint::ConvertOffsetToPosition(const int* const offset, TVector3& position)
{
	position.x = static_cast<float>(m_oPosition.m_sX + offset[0]);
	position.z = static_cast<float>(m_oPosition.m_sZ + offset[1]);
	jpog::PutOnGround(position);
}

void ARoadPoint::StartUpdateRenderPoints()
{
	m_iActiveVisibleList = m_iActiveVisibleList == 0 ? 1 : 0;
}

void ARoadPoint::RenderAddon()
{
	if (!m_pAddon)
		return;
	ARoadAddonType& type = *GetAddonType();
	TNodeList<ARoadAddonNode>* list = m_pAddon->List();
	const bool isNew = !list || list == &m_oFreeNodes;
	if (isNew)
	{
		m_pAddon->m_pModel = GetModels().InstantiateVisibleModel(m_pAddon->m_pModel);
		AFadeDist::SetFadeData(m_pAddon->m_pModel->GetInstance(), AFadeDist::TYPE_ROADADDON);
	}
	ALensFlareGroupParticles* flares = GetFlares(type.GetParticleType());
	if (isNew || (m_pAddon->m_iFlare == -1 && flares))
	{
		int offset[2];
		TVector3 direction;
		ARoadAddonType::PositionStyle style = type.GetPositionStyle();
		DetermineAddonPosition(offset, direction, style);
		if (isNew)
			SetAddonPosition(offset, direction);
		if (flares)
		{
			TVector3 position;
			ConvertOffsetToPosition(offset, position);
			m_pAddon->m_iFlare = flares->Add(type.GetParticleType(), position, TMath::ATan2(direction.x, direction.z));
		}
	}
	if (list)
		list->Remove(m_pAddon);
	m_aoVisibleAddons[m_iActiveVisibleList].InsertTail(m_pAddon);
}

void ARoadPoint::EndUpdateRenderPoints()
{
	TNodeList<ARoadAddonNode>& hidden = m_aoVisibleAddons[m_iActiveVisibleList == 0 ? 1 : 0];
	while (!hidden.IsEmpty())
	{
		ARoadAddonNode* node = hidden.Begin();
		hidden.Remove(node);
		m_oFreeNodes.InsertTail(node);
		node->m_pModel = GetModels().RemoveInvisibleModel(node->m_pModel);
		const int particleType = ARoadNetwork::GetRoadNetwork()->GetRoadAddonType(node->m_iType)->GetParticleType();
		if (ALensFlareGroupParticles* flares = GetFlares(particleType))
		{
			flares->Remove(particleType, node->m_iFlare);
			node->m_iFlare = -1;
		}
	}
}

void ARoadPoint::DestroyAllAddonModels()
{
	m_aoVisibleAddons[0].DeleteAll();
	m_aoVisibleAddons[1].DeleteAll();
	m_oFreeNodes.DeleteAll();
}

void ARoadPoint::Draw()
{
}

bool ARoadPoint::GetFlag(unsigned char flag)
{
	return (m_uiFlags & flag) != 0;
}

void ARoadPoint::SetFlag(unsigned char flag)
{
	m_uiFlags |= flag;
}

void ARoadPoint::SetFlag(unsigned char flag, bool isSet)
{
	if (isSet)
		SetFlag(flag);
	else
		ClearFlag(flag);
}

void ARoadPoint::ClearFlag(unsigned char flag)
{
	m_uiFlags &= ~flag;
}

void ARoadPoint::ClearTemptationChanged()
{
	ClearFlag(FLAG_TEMPTATION_CHANGED);
}

void ARoadPoint::DeleteAllSegments()
{
	while (!m_oSegments.IsEmpty())
	{
		ARoadSegmentRefNode* node = m_oSegments.Begin();
		m_oSegments.Remove(node);
		ARoadSegment* segment = node->m_pSegment.Get();
		m_uiConnections &= ~GetSegmentDir(segment);
		segment->GetOtherEnd(this)->RemoveSegment(segment, true); // this can delete the other point
		delete node;
	}
}

void ARoadPoint::RemoveAllBuildings()
{
	if (m_pIntersection)
		m_pIntersection->RemoveAllBuildings();
}

void ARoadPoint::AddIntersectionIfNeeded(bool force)
{
	if (m_pIntersection || (m_oSegments.Count() <= 2 && !force))
		return;
	m_pIntersection = new ARoadIntersection;
	SetTemptationChanged();
}

void ARoadPoint::RemoveIntersectionIfNotNeeded()
{
	if (!m_pIntersection || m_oSegments.Count() > 2 || m_pIntersection->GetNumBuildings() != 0)
		return;
	MarkNeighboursAsChanged();
	delete m_pIntersection;
	m_pIntersection = nullptr;
}

void ARoadPoint::CheckRemoveCausesEmpty()
{
	if (m_oSegments.Count() + GetNumBuildings() < 2)
		SetFlag(FLAG_INVALID);
}

bool ARoadPoint::RemoveEmptySelf()
{
	if (m_oSegments.IsEmpty() && GetNumBuildings() == 0)
	{
		delete this;
		return true;
	}
	SafeDirtyTemptation();
	return false;
}

void ARoadPoint::GetHighestTemptations(AVisitorTemptation& temptation)
{
	GetHighestBuildingTemptations(temptation);
	GetHighestRoadTemptations(temptation);
}

void ARoadPoint::GetHighestRoadTemptations(AVisitorTemptation& temptation)
{
	for (ARoadSegmentRefNode* node = m_oSegments.Begin(); node != m_oSegments.End(); node = node->Next())
	{
		int distance;
		ARoadPoint* other = node->m_pSegment->GetOtherIntersection(*this, distance);
		if (other && other != this && !other->GetFlag(FLAG_EXIT_OR_SAFE_DROPPED))
			temptation.AddEffect(*other->GetTemptation(), distance, false);
	}
}

void ARoadPoint::GetHighestBuildingTemptations(AVisitorTemptation& temptation)
{
	if (!m_pIntersection)
		return;
	m_pIntersection->CheckForDestroyedBuildings();
	const int count = m_pIntersection->GetNumBuildings();
	for (int i = 0; i < count; ++i)
	{
		AUnitBuilding* building = m_pIntersection->GetBuilding(i);
		if (building->ShouldAddTemptationForRoadPoint(this))
			temptation.AddEffect(building->GetTemptation(), 1, false);
	}
}

void ARoadPoint::MarkNeighboursAsChanged()
{
	for (ARoadSegmentRefNode* node = m_oSegments.Begin(); node != m_oSegments.End(); node = node->Next())
	{
		ARoadPoint* other = node->m_pSegment->GetOtherIntersection(*this);
		if (other && other != this)
			other->SetTemptationChanged();
	}
}

unsigned char ARoadPoint::GetSegmentDir(ARoadSegment* segment)
{
	const RoadPosition& other = segment->GetOtherEnd(this)->GetPosition();
	const int x = other.m_sX - m_oPosition.m_sX;
	const int z = other.m_sZ - m_oPosition.m_sZ;
	CONNECTION_FLAGS direction = z > 0 ? CONNECTION_POS_Z : CONNECTION_NEG_Z;
	if (x > 0)
		direction = z > 0 ? CONNECTION_POS_X_POS_Z : z == 0 ? CONNECTION_POS_X : CONNECTION_POS_X_NEG_Z;
	else if (x < 0)
		direction = z > 0 ? CONNECTION_NEG_X_POS_Z : z == 0 ? CONNECTION_NEG_X : CONNECTION_NEG_X_NEG_Z;
	return static_cast<unsigned char>(direction);
}

unsigned char ARoadPoint::GetBuildingDir(AUnitBuilding* building)
{
	if (building->IsA(AUnitRoadBuilding::m_sClass))
		return 0;
	TVector2 offset;
	offset.SetXZFromVector3(building->GetSteer().GetPosition());
	offset.Subtract(GetPosition2D());
	if (std::fabs(offset.x) > std::fabs(offset.y))
		return static_cast<unsigned char>(offset.x >= 0.0f ? CONNECTION_POS_X : CONNECTION_NEG_X);
	return static_cast<unsigned char>(offset.y >= 0.0f ? CONNECTION_POS_Z : CONNECTION_NEG_Z);
}

void ARoadPoint::CreateAddonPiece(int type, const int* const offset, const TVector3& direction, AInstanceNode* model)
{
	ClearAddonPiece();
	ARoadAddonType& addonType = *ARoadNetwork::GetRoadNetwork()->GetRoadAddonType(type);
	if (AUnitFactoryUnitType* unitType = addonType.GetUnitFactoryType())
		unitType->IncrUnitCount();
	Toshi::TLightingNode* lights = jpog::GetSceneLights(jpog::LIGHTS_MODELS);
	m_pAddon = new ARoadAddonNode;
	m_pAddon->m_iType = static_cast<signed char>(type);
	if (model)
	{
		m_pAddon->m_pModel = model;
		model->GetInstance()->GetTransformObject()->SetParent(lights);
		model->m_pParent = lights;
	}
	else
	{
		m_pAddon->m_pModel = GetModels().InstantiateModel(addonType.GetModelFile(), lights);
		m_pAddon->m_pModel = GetModels().InstantiateVisibleModel(m_pAddon->m_pModel);
	}
	AFadeDist::SetFadeData(m_pAddon->m_pModel->GetInstance(), AFadeDist::TYPE_ROADADDON);
	SetAddonPosition(offset, direction);
	m_aoVisibleAddons[m_iActiveVisibleList].InsertTail(m_pAddon);
}

void ARoadPoint::SetAddonPosition(const int* const offset, const TVector3& direction)
{
	Toshi::TGFXFileInstanceObject& instance = *m_pAddon->m_pModel->GetInstance();
	instance.SetVisible(true);
	Toshi::TTransformObject& transform = *instance.GetTransformObject();
	TVector3 position;
	ConvertOffsetToPosition(offset, position);
	transform.SetTranslate(position);
	const float angle = TMath::ATan2(direction.x, direction.z);
	transform.SetEuler(TVector3(TMath::HALF_PI, angle + TMath::PI, 0.0f));
}

bool ARoadPoint::IsBinOnRoadPoint() const
{
	const int type = GetAddonIndex();
	return type != -1 && ARoadNetwork::GetRoadNetwork()->GetRoadAddonType(type)->GetModelName() ==
	                         Toshi::TSystem::GetCStringPool()->Get("Bin");
}

int ARoadPoint::GetDistToBin(int limit, const ARoadPoint* from) const
{
	if (IsBinOnRoadPoint())
		return 0;
	int nearest = std::numeric_limits<int>::max();
	if (limit <= 0)
		return nearest;
	--limit;
	for (ARoadSegmentRefNode* node = m_oSegments.Begin(); node != m_oSegments.End(); node = node->Next())
	{
		ARoadPoint* other = node->m_pSegment->GetOtherEnd(this);
		if (other == from)
			continue;
		const int distance = other->GetDistToBin(limit, this);
		if (distance < nearest - 1)
		{
			nearest = distance + 1;
			limit = distance; // only nearer ones matter now
			if (nearest == 1)
				break;
		}
	}
	return nearest;
}

void ARoadPoint::SetLights(Toshi::TLightingNode* models, Toshi::TLightingNode* ground)
{
	if (m_pAddon && m_pAddon->m_pModel)
		m_pAddon->m_pModel->GetInstance()->GetTransformObject()->SetParent(models);
	if (m_pRoadDecal)
		m_pRoadDecal->SetLightingNode(ground);
	if (m_pSelectionDecal)
		m_pSelectionDecal->SetLightingNode(ground);
	for (Toshi::TTerrainDecal* decal : m_apOtherDecals)
		if (decal)
			decal->SetLightingNode(ground);
}

void ARoadPoint::GetSegmentDirection(signed char index, TVector2& direction)
{
	constexpr float DIAGONAL = 0.70710677f;
	static const TVector2 DIRECTIONS[8] = {{1.0f, 0.0f},  {DIAGONAL, DIAGONAL},   {0.0f, 1.0f},  {-DIAGONAL, DIAGONAL},
	                                       {-1.0f, 0.0f}, {-DIAGONAL, -DIAGONAL}, {0.0f, -1.0f}, {DIAGONAL, -DIAGONAL}};
	if (index >= 0 && index < 8)
		direction = DIRECTIONS[index];
}

void ARoadPoint::GetSegmentNormal(signed char index, TVector2& normal)
{
	GetSegmentDirection((index + 2) & 7, normal);
}

void ARoadPoint::CreateBisectingPlane(signed char first, signed char second, TVector3& plane)
{
	TVector2 firstDirection;
	TVector2 bisector;
	GetSegmentDirection(first, firstDirection);
	GetSegmentDirection(second, bisector);
	bisector.Add(firstDirection);
	TVector2 normal = firstDirection; // for opposite directions
	if (bisector.x != 0.0f || bisector.y != 0.0f)
	{
		bisector.Normalise();
		normal = TVector2(bisector.y, -bisector.x);
		if (TVector2::DotProduct(firstDirection, normal) < 0.0f)
			normal.Multiply(-1.0f);
	}
	plane.x = normal.x;
	plane.y = normal.y;
	plane.z = TVector2::DotProduct(normal, GetPosition2D());
}
