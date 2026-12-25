// The fences: creating the manager, finding and breaking them. The rest of the class is in AWallBuilding.cpp,
// AWallFence.cpp, AWallSaving.cpp and AWallRendering.cpp.

#include "game/AWallManager.h"

#include "game/AFadeDist.h"
#include "game/AGeom.h"
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/APrimWallManagerPlugin.h"
#include "game/ASecurityManager.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/AToshiAnimationSystem.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AWallBlockPath.h"
#include "game/AWallSceneNode.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "game/WallNodes.h"
#include "game/WallRenderCache.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TSphere;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AWallManager, TObject)

const Toshi::TCString AWallManager::sm_aszWallNames[WALLTYPE_COUNT] = {
    "wt1sct90", "wt1pst",   "wt1crn90", "wt1crs90", "wt2sct90", "wt2pst",  "wt2crn90", "wt2crs90", "wt3sct90",
    "wt3pst",   "wt3crn90", "wt3crs90", "gates90",  "gatem90",  "gatel90", "vents90",  "ventm90",  "ventl90"};
const TSphere AWallManager::sm_aszWallVisSpheres[WALLTYPE_COUNT] = {
    TSphere(0.0f, 0.0f, 0.0f, 7.2f),  TSphere(0.0f, 0.0f, 0.25f, 7.5f),  TSphere(0.0f, 0.0f, 0.25f, 7.5f),
    TSphere(0.0f, 0.0f, 0.25f, 7.5f), TSphere(0.0f, 0.0f, -0.25f, 8.8f), TSphere(0.0f, 0.0f, 0.0f, 9.2f),
    TSphere(0.0f, 0.0f, 0.0f, 9.2f),  TSphere(0.0f, 0.0f, 0.0f, 9.2f),   TSphere(0.0f, 0.0f, 1.25f, 10.4f),
    TSphere(0.0f, 0.0f, 2.0f, 11.2f), TSphere(0.0f, 0.0f, 2.0f, 11.2f),  TSphere(0.0f, 0.0f, 2.0f, 11.2f),
    TSphere(0.0f, 0.0f, 0.0f, 7.2f),  TSphere(0.0f, 0.0f, -0.25f, 8.8f), TSphere(0.0f, 0.0f, 1.25f, 10.4f),
    TSphere(0.0f, 0.0f, 0.0f, 7.2f),  TSphere(0.0f, 0.0f, -0.25f, 8.8f), TSphere(0.0f, 0.0f, 1.25f, 10.4f)};

int AWallManager::m_uiBlockWidth = 8;
int AWallManager::m_uiWallLength = 8;
int AWallManager::m_uiPostSize = 2;
bool AWallManager::sm_bUpgradeDone = false;
Toshi::TScene* AWallManager::m_pScene = nullptr;
AWallManager* AWallManager::sm_pThis = nullptr;
float AWallManager::sm_fModelYRot[WALLDIR_COUNT];

namespace
{

constexpr int CELL_SIZE = 8;  // ASimJPTerrain::s_uiTerrainUIBlockSize
constexpr int GRID_SIZE = 24; // AWallBlockPath::sm_uiWallBlockSize
constexpr int MATERIAL_LIBRARY = 8;

constexpr int SEARCH_SHIFT = 2; // positions are compared in units of 4

eWallDirEnum GetOpposite(eWallDirEnum direction)
{
	return static_cast<eWallDirEnum>((direction + 4) % WALLDIR_COUNT);
}

bool IsSection(AWallUnitNode& wall)
{
	return wall.GetType() < WALLTYPE_GATE && wall.GetType() % WALLTYPE_COUNT_PER_SIZE == WALLTYPE_SECTION;
}

// Dinosaurs can't break corners and crossings. A post that isn't there is no problem.
bool IsBreakablePost(AWallUnitNode* post)
{
	return !post || (post->GetType() < WALLTYPE_GATE && post->GetType() % WALLTYPE_COUNT_PER_SIZE == WALLTYPE_POST);
}

// Where fences can have a corner.
bool IsOnGrid(int position)
{
	return position % GRID_SIZE == CELL_SIZE / 2;
}

bool IsMiddleSection(const AWallUnitNode& wall)
{
	constexpr int MIDDLE = GRID_SIZE / 2 + CELL_SIZE / 2;
	return static_cast<int>(wall.GetPosition().x) % GRID_SIZE == MIDDLE ||
	       static_cast<int>(wall.GetPosition().z) % GRID_SIZE == MIDDLE;
}

// The two cells next to a wall.
void SetCells(const TVector3& position, const TVector3& facing, unsigned int content)
{
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.z);
	for (const float distance : {4.0f, -4.0f})
	{
		terrain.SetUIFlags(static_cast<unsigned int>(static_cast<int>(facing.x * distance) + x),
		                   static_cast<unsigned int>(static_cast<int>(facing.z * distance) + z), content);
	}
}

void UpdateWaysAround(const TVector3& position)
{
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.z);
	ASteerManager::GetSteerManager()->UpdatePathfinding(
	    static_cast<unsigned int>(x - 4), static_cast<unsigned int>(z - 4), static_cast<unsigned int>(x + 4),
	    static_cast<unsigned int>(z + 4), false);
}

// Units can go through a wall although it stays there.
void OpenWall(const TVector3& position, const TVector3& facing)
{
	SetCells(position, facing, 0);
	UpdateWaysAround(position);
	SetCells(position, facing, ASimJPTerrain::s_uiFence);
}

AWallUnitNode* GetWallAt(const AWallManager& walls, const AWallUnitNode& post)
{
	return walls.GetWall(static_cast<int>(post.GetPosition().x), static_cast<int>(post.GetPosition().z), WALLDIR_POSZ,
	                     true);
}

bool IsBreakable(const AWallManager& walls, AWallUnitNode* wall)
{
	AWallUnitNode* first;
	AWallUnitNode* second;
	walls.GetJoiningPosts(wall, first, second);
	return IsBreakablePost(first) && IsBreakablePost(second);
}

int GetBuildCost(const char* type)
{
	int cost = 0;
	AUnitManager::GetUnitManager()->GetUnitType(type)->GetUnitAttribute(cost, "BuildCost", "Traits");
	return cost;
}

} // namespace

AWallManager::AWallManager()
    : m_pNodes(std::make_unique<jpog::WallNodes>()), m_pRenderCache(std::make_unique<jpog::WallRenderCache>())
{
	sm_pThis = this;
	AWallUnitNode::CreateStatics();

	// Models exist for right angles only.
	const auto getAngle = [](const TVector3& direction)
	{
		return static_cast<float>(std::atan2(static_cast<double>(direction.x), static_cast<double>(direction.z))) +
		       TMath::PI;
	};
	sm_fModelYRot[WALLDIR_POSZ] = getAngle(TVector3::VEC_POSZ);
	sm_fModelYRot[WALLDIR_NEGZ] = getAngle(TVector3::VEC_NEGZ);
	for (const eWallDirEnum direction : {WALLDIR_NEGX_POSZ, WALLDIR_NEGX, WALLDIR_NEGX_NEGZ})
		sm_fModelYRot[direction] = getAngle(TVector3::VEC_NEGX);
	for (const eWallDirEnum direction : {WALLDIR_POSX_NEGZ, WALLDIR_POSX, WALLDIR_POSX_POSZ})
		sm_fModelYRot[direction] = getAngle(TVector3::VEC_POSX);

	AUnitManager::GetUnitManager()
	    ->GetUnitType(sm_aszWallNames[WALLTYPE_SECTION])
	    ->GetUnitAttribute(m_iNumWallsAllowed, "UnitsAllowed", "UnitSpecific");
}

AWallManager::~AWallManager()
{
	AWallUnitNode::DestroyStatics();
	sm_pThis = nullptr;
	if (m_oMissingWall.m_pUnit)
		m_oMissingWall.Destroy();
	m_pScene = nullptr;
}

AWallManager* AWallManager::GetWallManager()
{
	return sm_pThis;
}

bool AWallManager::Create()
{
	jpog::LoadMaterialLibrary(MATERIAL_LIBRARY);
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	m_pNodes->SetSize(terrain.GetSizeX(), terrain.GetSizeZ());

	m_oMissingWall.m_pUnit = AUnitManager::GetUnitManager()->CreateStandAloneUnit(sm_aszWallNames[WALLTYPE_SECTION]);
	m_oMissingWall.m_pUnit->SetPosition(TVector3::VEC_ZERO);
	m_oMissingWall.m_pUnit->SetFacing(TVector3::VEC_ZERO);

	m_aiBuildCost = {GetBuildCost("wt1pst"), GetBuildCost("wt2pst"), GetBuildCost("wt3pst")};

	Toshi::TRenderInterface::GetInterface()->CreateResource(&Toshi::AWallSceneNode::m_sClass, "WallScene",
	                                                        jpog::GetSceneLights(jpog::LIGHTS_MODELS));
	m_pPrim = std::make_unique<APrimWallManagerPlugin>(this);
	m_pGeom = std::make_unique<AGeom>(m_pPrim.get(), ATransform(Toshi::TMatrix44::IDENTITY));

	for (std::size_t i = 0; i < m_apModels.size(); ++i)
	{
		AModel* model = jpog::GetAnimationSystem()->LoadModel(Toshi::TCString("Data/Models/") + sm_aszWallNames[i]);
		m_apModels[i] = model->m_pFile->CreateInstance("wallmod", nullptr);
		AFadeDist::SetFadeData(m_apModels[i], AFadeDist::TYPE_WALL);
	}

	// Whole parts of the grid.
	constexpr int SECTIONS = GRID_SIZE / CELL_SIZE;
	m_iNumWallsAllowed = (m_iNumWallsAllowed + SECTIONS - 1) / SECTIONS * SECTIONS;
	return true;
}

void AWallManager::Destroy()
{
	m_pRenderCache->Clear();
	m_pNodes->DeleteAll();
	for (Toshi::TGFXFileInstanceObject*& model : m_apModels)
	{
		if (model)
			model->DestroyResource();
		model = nullptr;
	}
	jpog::UnloadMaterialLibrary(MATERIAL_LIBRARY);
}

void AWallManager::InsertNewWallNode(AWallUnitNode& node)
{
	m_pNodes->AddWall(std::unique_ptr<AWallUnitNode>(&node));
}

void AWallManager::SortWalls()
{
	m_pNodes->SortWalls();
}

void AWallManager::ReinitWallFadeDists()
{
	for (Toshi::TGFXFileInstanceObject* model : m_apModels)
	{
		if (model)
			AFadeDist::SetFadeData(model, AFadeDist::TYPE_WALL);
	}
}

// Finding

AWallUnitNode* AWallManager::GetWall(AUnit* unit)
{
	if (unit == m_oMissingWall.m_pUnit)
		return &m_oMissingWall;
	for (const std::unique_ptr<AWallUnitNode>& wall : m_pNodes->GetWalls())
	{
		if (wall->m_pUnit == unit || wall->m_pAddon == unit)
			return wall.get();
	}
	return nullptr;
}

AWallUnitNode* AWallManager::GetWall(int x, int z, eWallDirEnum direction, bool isAny) const
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	if (x < 0 || z < 0 || x >= static_cast<int>(terrain.GetSizeX()) || z >= static_cast<int>(terrain.GetSizeZ()))
		return nullptr;
	if (!terrain.IsFence(static_cast<unsigned int>(x), static_cast<unsigned int>(z)))
		return nullptr;
	if (!isAny)
	{
		x += static_cast<int>(ABlockPath::m_avDir[direction].x) * 4;
		z += static_cast<int>(ABlockPath::m_avDir[direction].y) * 4;
	}

	return m_pNodes->FindWall(x, z, direction, isAny);
}

AWallUnitNode* AWallManager::GetNextWall() const
{
	return m_pNodes->FindNextWall();
}

AWallUnitNode* AWallManager::GetPost(int x, unsigned int z) const
{
	if (!AParkManager::GetTerrain()->IsFence(static_cast<unsigned int>(x), z))
		return nullptr;
	Toshi::TQList<AWallUnitNode>& posts = m_pNodes->GetPosts(x, static_cast<int>(z));
	for (auto post = posts.Begin(); post != posts.End(); ++post)
	{
		if (static_cast<int>(post->m_vPosition.x) >> SEARCH_SHIFT == x >> SEARCH_SHIFT &&
		    static_cast<int>(post->m_vPosition.z) >> SEARCH_SHIFT == static_cast<int>(z) >> SEARCH_SHIFT)
			return post.Get();
	}
	return nullptr;
}

void AWallManager::GetJoiningPosts(AWallUnitNode* wall, AWallUnitNode*& first, AWallUnitNode*& second) const
{
	const TVector2& direction = ABlockPath::m_avDir[wall->m_eDir];
	const TVector3& position = wall->m_vPosition;
	first = GetPost(static_cast<int>(-(direction.x * 4.0f) + position.x),
	                static_cast<unsigned int>(static_cast<int>(-(direction.y * 4.0f) + position.z)));
	second = GetPost(static_cast<int>(position.x + direction.x * 4.0f),
	                 static_cast<unsigned int>(static_cast<int>(direction.y * 4.0f + position.z)));
}

AWallUnitNode* AWallManager::GetAddonAtPos(int x, int z) const
{
	AWallUnitNode* wall = GetWall(x, z, WALLDIR_POSZ, true);
	while (wall && !wall->m_pAddon)
		wall = GetNextWall();
	return wall;
}

AWallUnitNode* AWallManager::GetAddonConnectedToPost(const AWallUnitNode* post) const
{
	if (post->GetNumExits() > 2)
		return nullptr; // buildings aren't next to crossings
	const int x = static_cast<int>(post->m_vPosition.x);
	const int z = static_cast<int>(post->m_vPosition.z);
	for (const eWallDirEnum direction : {WALLDIR_POSX, WALLDIR_NEGX, WALLDIR_POSZ, WALLDIR_NEGZ, WALLDIR_POSX_POSZ,
	                                     WALLDIR_NEGX_POSZ, WALLDIR_POSX_NEGZ, WALLDIR_NEGX_NEGZ})
	{
		if (!(post->GetExits() & 1 << direction))
			continue;
		const TVector2& offset = ABlockPath::m_avDir[direction];
		if (AWallUnitNode* addon =
		        GetAddonAtPos(x + static_cast<int>(offset.x) * 4, z + static_cast<int>(offset.y) * 4))
			return addon;
	}
	return nullptr;
}

AWallUnitNode* AWallManager::GetClosestPost(int x, int z, int radius, bool onlyBreakable, bool preferNonElectric)
{
	x = std::max(x, 0);
	z = std::max(z, 0);
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int maxX = static_cast<int>(terrain.GetSizeX()) - 1;
	const int maxZ = static_cast<int>(terrain.GetSizeZ()) - 1;
	const TVector3 position(static_cast<float>(x), 0.0f, static_cast<float>(z));
	AWallUnitNode* closest = nullptr;
	float closestDistance = std::numeric_limits<float>::max();
	for (int distance = 0; distance < radius; distance += CELL_SIZE)
	{
		for (int cellX = std::max(x - distance, 0); cellX <= std::min(x + distance, maxX); cellX += CELL_SIZE)
		{
			for (int cellZ = std::max(z - distance, 0); cellZ <= std::min(z + distance, maxZ); cellZ += CELL_SIZE)
			{
				if (!terrain.IsFence(static_cast<unsigned int>(cellX), static_cast<unsigned int>(cellZ)))
					continue;
				Toshi::TQList<AWallUnitNode>& posts = m_pNodes->GetPosts(cellX, cellZ);
				for (auto post = posts.Begin(); post != posts.End(); ++post)
				{
					if (onlyBreakable &&
					    (!IsBreakablePost(post.Get()) || (IsOnGrid(static_cast<int>(post->m_vPosition.x)) &&
					                                      IsOnGrid(static_cast<int>(post->m_vPosition.z)))))
						continue;
					const float postDistance = (post->m_vPosition - position).Magnitude();
					if (postDistance >= closestDistance)
						continue;
					if (preferNonElectric && closest && !closest->IsElectric() && post->IsElectric())
						continue;
					closest = post.Get();
					closestDistance = postDistance;
				}
				if (closest)
					return closest;
			}
		}
	}
	return nullptr;
}

AWallUnitNode* AWallManager::GetClosestDinoBreakWall(const TVector3& position, int radius)
{
	AWallUnitNode* post =
	    GetClosestPost(static_cast<int>(position.x), static_cast<int>(position.z), radius, true, true);
	if (!post)
		return nullptr;
	AWallUnitNode* electricWall = nullptr;
	for (AWallUnitNode* wall = GetWallAt(*this, *post); wall; wall = GetNextWall())
	{
		if (!IsBreakable(*this, wall) || !IsSection(*wall) || !IsMiddleSection(*wall))
			continue;
		if (!wall->IsElectric())
			return wall;
		electricWall = wall;
	}
	return electricWall;
}

AWallUnitNode* AWallManager::GetClosestWall(const TVector3& position, int radius, bool onlyElectric, bool onlyBreakable)
{
	AWallUnitNode* post =
	    GetClosestPost(static_cast<int>(position.x), static_cast<int>(position.z), radius, onlyBreakable, false);
	if (!post)
		return nullptr;
	for (AWallUnitNode* wall = GetWallAt(*this, *post); wall; wall = GetNextWall())
	{
		if ((!onlyElectric || wall->IsElectric()) && (!onlyBreakable || IsBreakable(*this, wall)) && IsSection(*wall))
			return wall;
	}
	return nullptr;
}

AWallUnitNode* AWallManager::GetClosestAddon(const TVector3& position, int radius)
{
	AWallUnitNode* post =
	    GetClosestPost(static_cast<int>(position.x), static_cast<int>(position.z), radius, false, false);
	if (!post)
		return nullptr;
	// GetAddonAtPos starts a search of its own, and this goes on with that one: it only finds buildings next to the
	// first wall, as in the original.
	for (AWallUnitNode* wall = GetWallAt(*this, *post); wall; wall = GetNextWall())
	{
		if (AWallUnitNode* addon =
		        GetAddonAtPos(static_cast<int>(wall->m_vPosition.x), static_cast<int>(wall->m_vPosition.z)))
			return addon;
	}
	return nullptr;
}

bool AWallManager::FindRayIntersect(const TVector3& origin, const TVector3& direction, float maxDistance,
                                    AWallUnitNode*& wall, float& distance)
{
	constexpr int MAX_HITS = 100;
	const ATransform transform(Toshi::TMatrix44::IDENTITY);
	APrim::RayIntersectList hits;
	distance = m_pPrim->FindRayIntersect_WallNode(&transform, origin, direction, hits, maxDistance, MAX_HITS, wall);
	return distance >= 0.0f;
}

const AGeom* AWallManager::GetCollisionGeom() const
{
	return m_pGeom.get();
}

// Breaking

void AWallManager::BreakWall(AUnit& wall, AUnit* breaker)
{
	const TVector3 position = wall.GetSteer().GetPosition();
	OpenWall(position, wall.GetSteer().GetFacingDir());
	if (breaker)
	{
		const TVector2 place(static_cast<float>(static_cast<int>(position.x)),
		                     static_cast<float>(static_cast<int>(position.z)));
		AParkManager::GetSecurityManager()->AlertBreakout(place, jpog::GetUnitProxy(*breaker));
	}
}

void AWallManager::BreakWallSection(const TVector3& position, AUnit* breaker)
{
	AWallUnitNode* wall = GetWall(static_cast<int>(position.x), static_cast<int>(position.z), WALLDIR_POSZ, true);
	if (!wall)
		return;
	const int wallX = static_cast<int>(wall->m_vPosition.x);
	const int wallZ = static_cast<int>(wall->m_vPosition.z);
	const int stepX = std::abs(static_cast<int>(wall->m_vFacing.x * 8.0f));
	const int stepZ = std::abs(static_cast<int>(wall->m_vFacing.z * 8.0f));
	const auto getStart = [](int place) { return (place - 4) / GRID_SIZE * GRID_SIZE + CELL_SIZE; };
	int x = stepX != 0 ? getStart(wallX) : wallX;
	int z = stepZ != 0 ? getStart(wallZ) : wallZ;
	const eWallDirEnum direction = stepX != 0 ? WALLDIR_POSX : WALLDIR_POSZ;

	std::array<AWallUnitNode*, GRID_SIZE / CELL_SIZE> sections = {};
	for (AWallUnitNode*& section : sections)
	{
		if (x == wallX && z == wallZ)
			section = wall;
		else
		{
			section = GetWall(x, z, WALLDIR_POSZ, true);
			while (section && section->m_eDir != direction && GetOpposite(section->m_eDir) != direction)
				section = GetNextWall();
		}
		x += stepX;
		z += stepZ;
	}
	if (std::any_of(sections.begin(), sections.end(),
	                [](AWallUnitNode* section) { return section && section->m_pAddon; }))
		return;

	for (AWallUnitNode* section : sections)
	{
		if (!section || !section->m_pUnit)
			continue;
		if (breaker)
		{
			section->m_pUnit->BreakWall(breaker->GetSteer().GetPosition(), breaker->GetSteer().GetFacingDir());
			continue;
		}
		TVector3 across = section->m_vFacing;
		across.RotateY(TMath::HALF_PI);
		section->m_pUnit->BreakWall(section->m_vPosition, across);
	}
}

void AWallManager::SetFenceExclusionZone(AUnit& wall, bool isSet)
{
	const TVector3 position = wall.GetSteer().GetPosition();
	const TVector3 facing = wall.GetSteer().GetFacingDir();
	if (!isSet)
	{
		OpenWall(position, facing);
		return;
	}
	SetCells(position, facing, ASimJPTerrain::s_uiFence);
	UpdateWaysAround(position);
}

// Small functions

void AWallManager::ClearUpgradeFlag()
{
	sm_bUpgradeDone = false;
}

bool AWallManager::UpgradeDone()
{
	return sm_bUpgradeDone;
}

int AWallManager::GetNumWallsAllowed()
{
	return m_iNumWallsAllowed;
}

int AWallManager::GetWallCount()
{
	return static_cast<int>(m_pNodes->GetWalls().size());
}

void AWallManager::SetCurWallType(WALLSIZE size)
{
	m_eSize = size;
}

AWallManager::WALLSIZE AWallManager::GetCurWallSize() const
{
	return m_eSize;
}

AWallManager::WALLSIZE AWallManager::GetWallSectionSize(const Toshi::TPCString& name)
{
	for (int size = WALLSIZE_SMALL; size < WALLSIZE_NONE; ++size)
	{
		if (name.GetCString() == sm_aszWallNames[size * WALLTYPE_COUNT_PER_SIZE])
			return static_cast<WALLSIZE>(size);
	}
	return WALLSIZE_NONE;
}

AWallManager::WALLADDON_TYPE AWallManager::GetWallAddonType(const Toshi::TPCString& name)
{
	if (name.GetCString() == "gate")
		return WALLADDON_GATE;
	if (name.GetCString() == "vent")
		return WALLADDON_VENT;
	return name.GetCString() == "safari" ? WALLADDON_SAFARI : WALLADDON_NONE;
}

AUnitFactoryUnitType* AWallManager::GetTypeInfoForAddon(WALLADDON_TYPE type)
{
	return AUnitManager::GetUnitManager()->GetUnitType(GetIniNameForAddon(type));
}

const char* AWallManager::GetIniNameForAddon(WALLADDON_TYPE type)
{
	switch (type)
	{
	case WALLADDON_GATE:
		return "gate";
	case WALLADDON_VENT:
		return "vent";
	case WALLADDON_HATCHERY:
		return "hatch";
	case WALLADDON_SAFARI:
		return "safari";
	default:
		return "";
	}
}

const Toshi::TQList<AWallUnitNode>* AWallManager::GetPostList()
{
	return m_pNodes->GetPostLists();
}

int AWallManager::GetPostListTotalLength()
{
	return m_pNodes->GetNumPostLists();
}

int AWallManager::GetPostListWidth()
{
	return m_pNodes->GetPostListWidth();
}

void AWallManager::CheckIfValid()
{
}

// AreaIterator

AWallManager::AreaIterator::AreaIterator(const AWallManager& walls, int left, int top, int right, int bottom)
    : m_pManager(&walls)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int maxX = static_cast<int>(terrain.GetSizeX()) - 4;
	const int maxZ = static_cast<int>(terrain.GetSizeZ()) - 4;
	const auto toFirstCell = [](int value) { return value / CELL_SIZE * CELL_SIZE - 4; };
	const auto toEnd = [](int value) { return (value + CELL_SIZE - 1) / CELL_SIZE * CELL_SIZE + 12; };
	m_iLeft = std::min(std::max(toFirstCell(left), 4), maxX);
	m_iX = m_iLeft;
	m_iZ = std::min(std::max(toFirstCell(top), 4), maxZ);
	m_iRight = std::min(std::max(toEnd(right), 4), maxX);
	m_iBottom = std::min(std::max(toEnd(bottom), 4), maxZ);
	if (!FindWalls())
		GoToNextCell();
}

AWallManager::AreaIterator& AWallManager::AreaIterator::operator++()
{
	if (++m_iIndex >= m_iNumWalls)
		GoToNextCell();
	return *this;
}

void AWallManager::AreaIterator::GoToNextCell()
{
	do
	{
		m_iX += CELL_SIZE;
		if (m_iX >= m_iRight)
		{
			m_iX = m_iLeft;
			m_iZ += CELL_SIZE;
			if (m_iZ >= m_iBottom)
			{
				*this = AreaIterator();
				return;
			}
		}
	} while (!FindWalls());
}

// Those that start at the cell's post.
bool AWallManager::AreaIterator::FindWalls()
{
	m_iNumWalls = 0;
	m_iIndex = 0;
	if (!AParkManager::GetTerrain()->IsFence(static_cast<unsigned int>(m_iX), static_cast<unsigned int>(m_iZ)))
		return false;
	for (const eWallDirEnum direction : {WALLDIR_POSZ, WALLDIR_NEGX})
	{
		if (AWallUnitNode* wall = m_pManager->GetWall(m_iX, m_iZ, direction, false))
			m_apWalls[static_cast<std::size_t>(m_iNumWalls++)] = wall;
	}
	return m_iNumWalls != 0;
}

AWallManager::AreaIterator AWallManager::AreaIteratorBegin(int left, int top, int right, int bottom)
{
	return AreaIterator(*this, left, top, right, bottom);
}

const AWallManager::AreaIterator& AWallManager::AreaIteratorEnd() const
{
	static const AreaIterator END;
	return END;
}
