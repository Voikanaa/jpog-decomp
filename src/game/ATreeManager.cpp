// ATreeManager: its data, the cache of trees, and how dense they are.
#include "game/ATreeManager.h"

#include "game/AAnimationSystem.h"
#include "game/AFadeDist.h"
#include "game/AModel.h"
#include "game/AModelRepos.h"
#include "game/AParkManager.h"
#include "game/ATreeSceneNode.h"
#include "game/Ground.h"
#include "game/StateLink.h"
#include "game/TreeHelpers.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>

using namespace Toshi;

JPOG_DEFINE_CLASS(ATreeManager, TTask)

int ATreeManager::sm_iDefaultNoOfClumpingPoints = 128;
int ATreeManager::sm_iDefaultClumpingDist = 34;
float ATreeManager::sm_fDefaultChanceOfTreesOutsideClump = 1.0f / 6.0f;
float ATreeManager::sm_fDefaultChanceOfTreesOnFlatGround = 1.0f;
float ATreeManager::sm_fDefaultChanceOfTreesOnSteepGround = 1.0f / 6.0f;
float ATreeManager::sm_fDefaultNoise = 0.1f;
float ATreeManager::sm_fDefaultChanceOfAppearingHigh = 0.2f;
TLightingNode* ATreeManager::m_pLightingNode = nullptr;
const AGeom* const ATreeManager::ms_cpTreeCollisionGeom = nullptr;

namespace
{

constexpr int NO_SECTION = 0x80; // the coordinates of cells that were reset
constexpr int SECTION_SHIFT = 4; // from metres
constexpr int SECTION_SIZE = 16;
constexpr int NUM_NODES = 3200;
constexpr float MAX_PACKED_ANGLE = 127.0f;

// Where the types of trees of each kind begin and end.
constexpr int FIRST_MODERN_TYPE = 0;
constexpr int FIRST_PALEO_TYPE = 8;
constexpr int END_PALEO_TYPE = 16;

// How much denser a cell of trees makes the ground.
constexpr int DENSITY_CENTRE = 127;
constexpr int DENSITY_SIDE = 20;
constexpr int DENSITY_CORNER = 12;
constexpr int MAX_DENSITY = 255;

struct Neighbour
{
	int x;
	int z;
	int density;
};
constexpr Neighbour NEIGHBOURS[] = {{-1, 0, DENSITY_SIDE},   {1, 0, DENSITY_SIDE},     {0, 1, DENSITY_SIDE},
                                    {0, -1, DENSITY_SIDE},   {-1, -1, DENSITY_CORNER}, {-1, 1, DENSITY_CORNER},
                                    {1, -1, DENSITY_CORNER}, {1, 1, DENSITY_CORNER}};

ASimJPTerrain& GetTerrain()
{
	return *AParkManager::GetTerrain();
}

const THeightField& GetHeightField()
{
	return *GetTerrain().GetHeightField();
}

// Whether the cell of 8x8 next to one is in the park.
bool HasNeighbour(unsigned int x, unsigned int z, const Neighbour& neighbour)
{
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	return (neighbour.x >= 0 || x != 0) && (neighbour.x <= 0 || x + size < GetHeightField().GetFieldSizeX()) &&
	       (neighbour.z >= 0 || z != 0) && (neighbour.z <= 0 || z + size < GetHeightField().GetFieldSizeZ());
}

void Increase(unsigned char& density, unsigned int amount)
{
	density = static_cast<unsigned char>(std::min<unsigned int>(density + amount, MAX_DENSITY));
}

void Decrease(unsigned char& density, unsigned int amount)
{
	density = static_cast<unsigned char>(std::max(static_cast<int>(density - amount), 0));
}

// Trees can't grow there any more.
void ClearTrees(unsigned int x, unsigned int z)
{
	if (GetTerrain().IsTree(x, z))
		GetTerrain().SetUIFlags(x, z, 0);
}

const PPropertyValueArray* FindArray(const PProperties& properties, const char* name)
{
	const PPropertyValue* value = properties.GetProperty(TSystem::GetCStringPool()->Get(name));
	return value != nullptr ? value->GetArray() : nullptr;
}

bool ReadNames(const PProperties& properties, const char* name, TCString* names, int count)
{
	const PPropertyValueArray* array = FindArray(properties, name);
	if (array == nullptr || !array->CanBeTypeArray(PPropertyValue::TYPE_TPCSTRING, -1))
		return false;
	for (int i = 0; i < std::min(array->GetValues().GetNumElements(), count); ++i)
		names[i] = array->GetValues()[i].GetTPCString()->GetString(0);
	return true;
}

bool ReadFloats(const PProperties& properties, const char* name, float* values, int count)
{
	const PPropertyValueArray* array = FindArray(properties, name);
	if (array == nullptr)
		return false;
	for (int i = 0; i < std::min(array->GetValues().GetNumElements(), count); ++i)
		values[i] = array->GetValues()[i].GetFloat();
	return true;
}

} // namespace

ATreeManager::ATreeManager()
    : m_asGroups{"palm", "fern", "other"}, m_oUpright(TQuaternion::IDENTITY),
      m_fPackedToAngle(TMath::PI / MAX_PACKED_ANGLE), m_fAngleToPacked(MAX_PACKED_ANGLE / TMath::PI)
{
	m_oUpright.RotateAroundAxis(TVector3::VEC_POSX, TMath::HALF_PI);
	for (int i = 0; i < NUM_ANGLES; ++i)
		m_afSines[i] = TMath::Sin(static_cast<float>(i - NUM_ANGLES / 2) * m_fPackedToAngle);
}

ATreeManager::~ATreeManager()
{
	Destroy();
}

bool ATreeManager::Create()
{
	m_oDistribution.Create("Data\\TreeDist.ini");
	CreateTreeData();
	CreateSteepnessBuffer();
	CreateDensityBuffer();
	jpog::GetRenderInterface()->CreateResource(&ATreeSceneNode::m_sClass, "TreeScene",
	                                           jpog::GetSceneLights(jpog::LIGHTS_TREES));
	return TTask::Create();
}

bool ATreeManager::Destroy()
{
	m_oDistribution.Destroy();
	ResetEntireCache();
	m_aCells.clear();
	m_pNodes.reset(); // which leave the lists
	m_pTrees.reset();
	return true;
}

bool ATreeManager::Initialise()
{
	constexpr unsigned int SEED = 1234;
	GenererateTreeRegions(this, SEED, static_cast<int>(GetHeightField().GetFieldSizeX()),
	                      static_cast<int>(GetHeightField().GetFieldSizeZ()), nullptr, sm_iDefaultNoOfClumpingPoints,
	                      sm_iDefaultClumpingDist, sm_fDefaultChanceOfTreesOutsideClump,
	                      sm_fDefaultChanceOfTreesOnFlatGround, sm_fDefaultChanceOfTreesOnSteepGround,
	                      sm_fDefaultChanceOfAppearingHigh, sm_fDefaultNoise);
	InitializeSteepnessBuffer();
	InitializeDensityBuffer();
	return true;
}

void ATreeManager::OnActivate()
{
}

void ATreeManager::OnDeactivate()
{
	for (unsigned int i = 0; i < m_aCells.size(); ++i)
	{
		m_aCells[i].x = m_aCells[i].z = 0;
		EmptyCache(i);
	}
}

void ATreeManager::CreateTreeData()
{
	m_aCells.assign(static_cast<std::size_t>(jpog::TREE_CACHE_SIZE) * jpog::TREE_CACHE_SIZE, {});
	m_pTrees = std::make_unique<TQList<ATreeNode>[]>(m_aCells.size());
	m_pNodes = std::make_unique<ATreeNode[]>(NUM_NODES);
	for (int i = 0; i < NUM_NODES; ++i)
		m_oFreeNodes.PushBack(&m_pNodes[i]);

	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load("Data/Trees.ini", properties))
		return;
	if (!ReadNames(properties, "Type1TreeNames", m_asNames, NUM_TREE_TYPES) ||
	    !ReadNames(properties, "Type2TreeNames", m_asType2Names, 1) ||
	    !ReadFloats(properties, "Type1SwayMags", m_afSways, NUM_TREE_TYPES))
		return;
	for (float& sway : m_afSways)
		TMath::Clip(sway, 0.0f, 1.0f);
	// The file also has spheres around the trees, which nothing uses.
	if (!ReadFloats(properties, "Type1RadiusMags", m_afRadii, NUM_TREE_TYPES))
		return;

	const PPropertyValue* sizes = properties.GetProperty(TSystem::GetCStringPool()->Get("GroupSizes"));
	if (sizes != nullptr && sizes->GetProperties() != nullptr)
	{
		const TQList<PProperties::PProperty>& set = sizes->GetProperties()->GetPropertySet();
		for (auto size = set.Begin(); size != set.End(); ++size)
			for (int group = 0; group < NUM_GROUPS; ++group)
				if (m_asGroups[group].CompareNoCase(size->GetName().GetName()->GetString(0), -1) == 0)
					m_aGroupTypes[group].assign(static_cast<std::size_t>(size->GetValue()->GetInteger()), 0);
	}

	constexpr const char* GROUPS[NUM_GROUPS] = {"PalmGroup", "FernGroup", "OtherGroup"};
	for (int group = 0; group < NUM_GROUPS; ++group)
	{
		// The original fills the whole group with its last tree, as it mixes up two counters.
		std::vector<unsigned char>& types = m_aGroupTypes[group];
		if (types.empty())
			continue;
		const PPropertyValueArray* names = FindArray(properties, GROUPS[group]);
		if (names == nullptr || !names->CanBeTypeArray(PPropertyValue::TYPE_TPCSTRING, -1))
			return;
		for (int i = 0; i < names->GetValues().GetNumElements(); ++i)
			for (int type = 0; type < NUM_TREE_TYPES; ++type)
				if (m_asNames[type].CompareNoCase(names->GetValues()[i].GetTPCString()->GetString(0), -1) == 0)
					std::ranges::fill(types, static_cast<unsigned char>(type));
	}

	constexpr float VISIBLE_RADIUS_SCALE = 1.25f; // as the trees lean in the wind
	AAnimationSystem& animations = *jpog::GetAnimationSystem();
	for (int type = 0; type < NUM_TREE_TYPES; ++type)
	{
		AModel* model = animations.LoadModel(TCString("Data/Models/") + m_asNames[type]);
		m_apModels[type] = animations.GetModelRepos()->InstantiateModel(model, nullptr);
		TGFXFileInstanceObject* instance = m_apModels[type]->GetInstance();
		TSphere& sphere = instance->GetModelInstance()->GetModel()->GetVisSphere();
		sphere.AsVector4().w *= VISIBLE_RADIUS_SCALE;
		instance->SetVisible(true);
		AFadeDist::SetFadeData(instance, AFadeDist::TYPE_TREE);
	}
}

void ATreeManager::ReinitTreeFadeDists()
{
	for (AInstanceNode* model : m_apModels)
		if (model != nullptr)
			AFadeDist::SetFadeData(model->GetInstance(), AFadeDist::TYPE_TREE);
}

ATreeManager::ATreeNode* ATreeManager::CreateTree(const TCString&)
{
	auto* tree = new ATreeNode;
	tree->m_vPosition = TVector3::VEC_ZERO;
	tree->m_oRotation = TQuaternion::IDENTITY;
	tree->m_fScale = 1.0f;
	tree->m_iDirection = 0;
	tree->m_uiType = 0;
	return tree;
}

ATreeManager::TREEGROUP ATreeManager::GetTreeGroupEnum(const TCString& name)
{
	for (int group = 0; group < NUM_GROUPS; ++group)
		if (m_asGroups[group].CompareNoCase(name.GetString(0), -1) == 0)
			return static_cast<TREEGROUP>(group);
	return TREEGROUP_NONE;
}

ATreeManager::ATreeNode* ATreeManager::CreateTreeNodeFromGroup(TREEGROUP group, unsigned int seed,
                                                               const TVector3& position)
{
	const std::vector<unsigned char>& types = m_aGroupTypes[group];
	if (types.empty()) // not checked in the original
		return nullptr;
	TRandom random;
	random.SetSeed(seed);
	const unsigned char type = types[static_cast<std::size_t>(random.GetInt(static_cast<int>(types.size())))];
	ATreeNode* tree = CreateTree(m_asNames[type]);
	tree->m_uiType = type;
	tree->m_oRotation = m_oUpright;
	tree->m_vPosition = position;
	return tree;
}

ATreeManager::ATreeNode* ATreeManager::CreateTreeNodeByTreeName(const TCString& name, const TVector3& position)
{
	int type = 0;
	while (type < NUM_TREE_TYPES && m_asNames[type].CompareNoCase(name.GetString(0), -1) != 0)
		++type;
	if (type == NUM_TREE_TYPES)
	{
		if (m_asType2Names[0].CompareNoCase(name.GetString(0), -1) != 0)
			return nullptr;
		type = 0; // the first of the others
	}
	ATreeNode* tree = CreateTree(name);
	tree->m_uiType = static_cast<unsigned char>(type);
	tree->m_vPosition = position;
	return tree;
}

void ATreeManager::AddBuildingTrees(TQList<ATreeNode>& trees)
{
	m_aBuildingTrees.push_back(&trees);
}

void ATreeManager::RemoveBuildingTrees(TQList<ATreeNode>& trees)
{
	const auto found = std::ranges::find(m_aBuildingTrees, &trees);
	if (found != m_aBuildingTrees.end())
		m_aBuildingTrees.erase(found);
}

void ATreeManager::FillCache(unsigned int x, unsigned int z, unsigned int cell)
{
	EmptyCache(cell);
	m_aCells[cell].x = static_cast<int>(x);
	m_aCells[cell].z = static_cast<int>(z);
	m_aCells[cell].isFilled = true;
	for (unsigned int i = 0; i < 4; ++i)
		FillType1Cache(cell, static_cast<unsigned short>(x * 2 + i / 2), static_cast<unsigned short>(z * 2 + i % 2));
	for (unsigned int i = 0; i < 4; ++i)
		FillType2Cache(cell, static_cast<unsigned short>(x * 2 + i / 2), static_cast<unsigned short>(z * 2 + i % 2));
}

void ATreeManager::FillType1Cache(unsigned int cell, unsigned short squareX, unsigned short squareZ)
{
	constexpr float DENSITY_SCALE = 1.0f / 255.0f;
	constexpr float DENSITY_SHARE = 0.4f; // of the points that can have a tree at all
	constexpr float DIRECTION_X = 0.79f;  // in radians for each metre
	constexpr float DIRECTION_Z = 0.4234f;

	if (m_oFreeNodes.IsEmpty())
		return;
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	if (!GetTerrain().IsTree(squareX * size, squareZ * size))
		return;
	const bool isPaleo = GetTerrain().GetUIFlags(squareX * size, squareZ * size) == ASimJPTerrain::s_uiPaleoTree;
	TRandom random;
	random.SetSeed(static_cast<unsigned int>(squareX) << 16 | squareZ);

	for (ATreeDistribution::AType1Trees* point = m_oDistribution.GetType1PointFromUISquare(squareX, squareZ);
	     point != nullptr; point = m_oDistribution.GetNextType1PointFromUISquare())
	{
		TVector3 position;
		m_oDistribution.GetCurType1Pos(position);
		position.y = -GetHeightField().GetHeight(position.x, position.z);
		if (position.y >= 0.0f) // in the sea
		{
			random.GetInt();
			continue;
		}
		const int type = isPaleo ? random.GetInt(FIRST_PALEO_TYPE, END_PALEO_TYPE)
		                         : random.GetInt(FIRST_MODERN_TYPE, FIRST_PALEO_TYPE);

		// The point only has a tree if its radius is positive at this density.
		const unsigned char density = m_aDensities[squareX + squareZ * static_cast<std::size_t>(m_uiDensityWidth)];
		const float share = static_cast<float>(density) * DENSITY_SCALE * DENSITY_SHARE;
		const int count = static_cast<int>(static_cast<float>(m_oDistribution.GetNumberOfType1Points()) * share);
		float radius = 0.0f;
		for (int i = 0; i < point->m_usDensityCount; ++i)
		{
			if (count >= point->m_psDensities[i])
			{
				radius = point->m_pfRadii[i];
				break;
			}
		}
		if (radius <= 0.0f)
			continue;

		float angle = position.x * DIRECTION_X + position.z * DIRECTION_Z;
		TMath::NormaliseAngle(angle);
		const auto direction = static_cast<signed char>(static_cast<int>(angle * m_fAngleToPacked));

		const jpog::TreeWind wind = jpog::GetTreeWind(position);
		ATreeNode* tree = m_oFreeNodes.PopFront();
		tree->m_uiType = static_cast<unsigned char>(type);
		tree->m_vPosition = position;
		tree->m_oRotation = jpog::GetLeaningTree(m_oUpright.x, wind.axis, m_afSways[type], wind.strength);
		QuickRotateQuatAroundPOSZPackedAngle(tree->m_oRotation, direction);
		tree->m_fScale = 1.0f; // the original computes one that depends on the density, but doesn't use it
		tree->m_iDirection = direction;
		m_pTrees[cell].PushFront(tree);
		if (m_oFreeNodes.IsEmpty())
			return;
	}
}

void ATreeManager::FillType2Cache(unsigned int, unsigned short, unsigned short)
{
}

void ATreeManager::EmptyCache(unsigned int cell)
{
	while (ATreeNode* tree = m_pTrees[cell].PopFront())
	{
		tree->m_uiType &= 0x7F;
		m_oFreeNodes.PushBack(tree);
	}
	m_aCells[cell].isFilled = false;
}

void ATreeManager::ResetEntireCache()
{
	for (unsigned int i = 0; i < m_aCells.size(); ++i)
	{
		m_aCells[i].x = m_aCells[i].z = NO_SECTION;
		EmptyCache(i);
	}
}

void ATreeManager::ResetCachePos(unsigned int x, unsigned int z, bool)
{
	const int sectionX = static_cast<int>(x >> SECTION_SHIFT);
	const int sectionZ = static_cast<int>(z >> SECTION_SHIFT);
	const unsigned int index = jpog::GetTreeCellIndex(sectionX, sectionZ);
	jpog::TreeCell& cell = m_aCells[index];
	if (cell.x != sectionX || cell.z != sectionZ)
		return;
	cell.x = cell.z = NO_SECTION;
	cell.isVisible = false;
	EmptyCache(index);
}

// Does nothing if a corner is beyond the edge of the park, as the numbers have no sign.
void ATreeManager::ResetCacheRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                    bool isShown)
{
	for (unsigned int z = top; z <= bottom; z += ASimJPTerrain::s_uiTerrainUIBlockSize)
		for (unsigned int x = left; x <= right; x += ASimJPTerrain::s_uiTerrainUIBlockSize)
			ResetCachePos(x, z, isShown);
}

TQList<ATreeManager::ATreeNode>& ATreeManager::GetType1InUISquare(int x, int z)
{
	// Uses cells of 8 metres where the cache has sections of 16, as in the original.
	return m_pTrees[jpog::GetTreeCellIndex(x >> 3, z >> 3)];
}

bool ATreeManager::GetType1PointInRegion(int left, int top, int right, int bottom, TVector3& position)
{
	m_iRegionX = left >> SECTION_SHIFT;
	m_iRegionTop = top >> SECTION_SHIFT;
	m_iRegionZ = m_iRegionTop;
	m_iRegionRight = right >> SECTION_SHIFT;
	m_iRegionBottom = bottom >> SECTION_SHIFT;
	m_iRegionCell = 0;
	m_oRegionTree = m_pTrees[0].End();
	return GetNextType1PointInRegion(position);
}

bool ATreeManager::GetNextType1PointInRegion(TVector3& position)
{
	if (m_iRegionCell < 0)
		return false;
	if (m_oRegionTree != m_pTrees[m_iRegionCell].End())
	{
		position = m_oRegionTree->m_vPosition;
		++m_oRegionTree;
		return true;
	}
	for (; m_iRegionX <= m_iRegionRight; ++m_iRegionX, m_iRegionZ = m_iRegionTop)
	{
		for (; m_iRegionZ <= m_iRegionBottom; ++m_iRegionZ)
		{
			// Of the section's four cells it only looks at one, which depends on where the section is.
			const unsigned int flags = GetTerrain().GetSectionFlags(static_cast<unsigned int>(m_iRegionX),
			                                                        static_cast<unsigned int>(m_iRegionZ));
			const bool isRight = (m_iRegionX & 1) != 0;
			const bool isTop = (m_iRegionZ & 1) != 0;
			const unsigned int shift = isRight ? (isTop ? ASimJPTerrain::s_uiTRUIShift : ASimJPTerrain::s_uiBRUIShift)
			                                   : (isTop ? ASimJPTerrain::s_uiTLUIShift : ASimJPTerrain::s_uiBLUIShift);
			const unsigned int content = flags >> shift & ASimJPTerrain::s_uiUIMask;
			if (content != ASimJPTerrain::s_uiPaleoTree && content != ASimJPTerrain::s_uiModernTree)
				continue;
			const unsigned int index = jpog::GetTreeCellIndex(m_iRegionX, m_iRegionZ);
			if (m_aCells[index].x != m_iRegionX || m_aCells[index].z != m_iRegionZ || m_pTrees[index].IsEmpty())
				continue;
			m_iRegionCell = static_cast<int>(index);
			m_oRegionTree = m_pTrees[index].Begin();
			position = m_oRegionTree->m_vPosition;
			++m_oRegionTree;
			++m_iRegionZ;
			return true;
		}
	}
	m_iRegionCell = -1;
	return false;
}

int ATreeManager::GetVisibleTreeCount()
{
	int count = 0;
	for (const unsigned int cell : m_aVisibleCells)
		for (auto tree = m_pTrees[cell].Begin(); tree != m_pTrees[cell].End(); ++tree)
			count += 2;
	return count;
}

void ATreeManager::CreateSteepnessBuffer()
{
	m_uiSteepnessWidth = GetHeightField().GetFieldSectionsX();
	m_aSteepness.assign(static_cast<std::size_t>(m_uiSteepnessWidth) * GetHeightField().GetFieldSectionsZ(), 0);
}

void ATreeManager::InitializeSteepnessBuffer()
{
	for (unsigned int z = 0; z < GetHeightField().GetFieldSectionsZ(); ++z)
		for (unsigned int x = 0; x < GetHeightField().GetFieldSectionsX(); ++x)
			CalcSteepness(x, z);
}

void ATreeManager::CalcSteepness(unsigned int sectionX, unsigned int sectionZ)
{
	constexpr unsigned int STEP = 2;
	constexpr float NUM_STEPS = static_cast<float>(SECTION_SIZE) / static_cast<float>(STEP);
	const THeightField& field = GetHeightField();
	const unsigned int left = sectionX * SECTION_SIZE;
	const unsigned int top = sectionZ * SECTION_SIZE;
	float sum = 0.0f;
	for (unsigned int z = top; z < top + SECTION_SIZE; z += STEP)
	{
		float height = field.GetHeight(left, z);
		for (unsigned int x = left; x < left + SECTION_SIZE; x += STEP)
		{
			const float next = field.GetHeight(x + STEP, z);
			sum += TMath::Abs(height - next);
			sum += TMath::Abs(height - field.GetHeight(x, z + STEP));
			height = next;
		}
	}
	const float steepness = std::min(sum / (NUM_STEPS * NUM_STEPS), 1.0f);
	m_aSteepness[sectionX + sectionZ * static_cast<std::size_t>(m_uiSteepnessWidth)] =
	    static_cast<unsigned char>(static_cast<int>(steepness * 255.0f));
}

void ATreeManager::CreateDensityBuffer()
{
	m_uiDensityWidth = GetHeightField().GetFieldSectionsX() * 2;
	m_aDensities.assign(static_cast<std::size_t>(m_uiDensityWidth) * GetHeightField().GetFieldSectionsZ() * 2,
	                    MAX_DENSITY);
}

// The sums start at 255 and overflow, so they end up one too low.
void ATreeManager::InitializeDensityBuffer()
{
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	unsigned char* density = m_aDensities.data();
	for (unsigned int z = 0; z < GetHeightField().GetFieldSizeZ(); z += size)
	{
		for (unsigned int x = 0; x < GetHeightField().GetFieldSizeX(); x += size, ++density)
		{
			if (!GetTerrain().IsTree(x, z))
				continue;
			*density = static_cast<unsigned char>(*density + DENSITY_CENTRE);
			for (const Neighbour& neighbour : NEIGHBOURS)
			{
				if (!HasNeighbour(x, z, neighbour))
					continue;
				unsigned char& other = density[neighbour.x + neighbour.z * static_cast<int>(m_uiDensityWidth)];
				other = static_cast<unsigned char>(other + neighbour.density);
			}
		}
	}
}

void ATreeManager::PlaceTrees(unsigned int x, unsigned int z, TREETYPE type)
{
	constexpr unsigned int REDRAWN_DISTANCE = 10;
	unsigned char* density =
	    &m_aDensities[(x >> ASimJPTerrain::s_uiTerrainUIShift) +
	                  (z >> ASimJPTerrain::s_uiTerrainUIShift) * static_cast<std::size_t>(m_uiDensityWidth)];
	Increase(*density, DENSITY_CENTRE);
	for (const Neighbour& neighbour : NEIGHBOURS)
		if (HasNeighbour(x, z, neighbour))
			Increase(density[neighbour.x + neighbour.z * static_cast<int>(m_uiDensityWidth)],
			         static_cast<unsigned int>(neighbour.density));

	if (type == TREETYPE_MODERN)
		GetTerrain().SetUIFlags(x, z, ASimJPTerrain::s_uiModernTree);
	else if (type == TREETYPE_PALEO)
		GetTerrain().SetUIFlags(x, z, ASimJPTerrain::s_uiPaleoTree);
	ResetCacheRegion(x - REDRAWN_DISTANCE, z - REDRAWN_DISTANCE, x + REDRAWN_DISTANCE, z + REDRAWN_DISTANCE, true);
	ApplyAnimation(x, z, TREEANIMATION_GROW, -1.0f, TVector3::VEC_ZERO, TVector3::VEC_POSZ, 0.0f);
}

// The cell itself keeps its trees until their animation ends.
void ATreeManager::RemoveTrees(unsigned int x, unsigned int z)
{
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	unsigned char* density =
	    &m_aDensities[(x >> ASimJPTerrain::s_uiTerrainUIShift) +
	                  (z >> ASimJPTerrain::s_uiTerrainUIShift) * static_cast<std::size_t>(m_uiDensityWidth)];
	*density = 0;
	if (x != 0) // the left neighbour gets this twice
	{
		Decrease(density[-1], DENSITY_SIDE);
		if (density[-1] == 0)
			ClearTrees(x - size, z);
	}
	for (const Neighbour& neighbour : NEIGHBOURS)
	{
		if (!HasNeighbour(x, z, neighbour))
			continue;
		unsigned char& other = density[neighbour.x + neighbour.z * static_cast<int>(m_uiDensityWidth)];
		Decrease(other, static_cast<unsigned int>(neighbour.density));
		if (other != 0)
			continue;
		ClearTrees(x - size, z); // not meant like this
		ClearTrees(x + static_cast<unsigned int>(neighbour.x * 8), z + static_cast<unsigned int>(neighbour.z * 8));
	}
	ApplyAnimation(x, z, TREEANIMATION_REMOVE, -1.0f, TVector3::VEC_ZERO, TVector3::VEC_POSZ, 0.0f);
}

void ATreeManager::ReduceDensity(unsigned int x, unsigned int z, unsigned int amount)
{
	unsigned char& density =
	    m_aDensities[(x >> ASimJPTerrain::s_uiTerrainUIShift) +
	                 (z >> ASimJPTerrain::s_uiTerrainUIShift) * static_cast<std::size_t>(m_uiDensityWidth)];
	Decrease(density, amount);
	if (density == 0)
		ClearTrees(x, z);
	ResetCacheRegion(x, z, x, z, true);
}

void ATreeManager::ReduceEntireDensity(unsigned int amount, bool isShown)
{
	const unsigned int size = GetHeightField().GetFieldSizeZ(); // in both directions
	unsigned char* density = m_aDensities.data();
	for (unsigned int z = 0; z < size; z += ASimJPTerrain::s_uiTerrainUIBlockSize)
	{
		for (unsigned int x = 0; x < size; x += ASimJPTerrain::s_uiTerrainUIBlockSize, ++density)
		{
			Decrease(*density, amount);
			if (*density == 0)
				ClearTrees(x, z);
			if (isShown)
				ResetCachePos(x, z, true);
		}
	}
}

void ATreeManager::IncreaseEntireDensity(unsigned int amount, bool isShown)
{
	const unsigned int size = GetHeightField().GetFieldSizeZ();
	unsigned char* density = m_aDensities.data();
	for (unsigned int z = 0; z < size; z += ASimJPTerrain::s_uiTerrainUIBlockSize)
	{
		for (unsigned int x = 0; x < size; x += ASimJPTerrain::s_uiTerrainUIBlockSize, ++density)
		{
			Increase(*density, amount);
			if (isShown)
				ResetCachePos(x, z, true);
		}
	}
}

float ATreeManager::GetTreeMagnitude(int x, int z, int radius)
{
	const int step = static_cast<int>(ASimJPTerrain::s_uiTerrainUIBlockSize);
	const int left = std::max(x - radius, 0);
	const int top = std::max(z - radius, 0);
	const int right = std::min(x + radius, static_cast<int>(GetHeightField().GetFieldSizeX()) - 1);
	const int bottom = std::min(z + radius, static_cast<int>(GetHeightField().GetFieldSizeZ()) - 1);
	unsigned int sum = 0;
	int count = 0;
	for (int cellZ = top; cellZ < bottom; cellZ += step)
	{
		// The densities are those of another place: the row is half as far, and the column is always the first.
		std::size_t density = static_cast<std::size_t>(cellZ >> SECTION_SHIFT) * m_uiDensityWidth;
		for (int cellX = left; cellX < right; cellX += step, ++density)
		{
			if (!GetTerrain().IsTree(static_cast<unsigned int>(cellX), static_cast<unsigned int>(cellZ)))
				continue;
			sum += m_aDensities[density];
			++count;
		}
	}
	return count != 0 ? static_cast<float>(sum) / static_cast<float>(count) * (1.0f / 255.0f) : 0.0f;
}

void ATreeManager::SetInvalidColour(unsigned int x, unsigned int z)
{
	m_iInvalidX = static_cast<int>(x >> SECTION_SHIFT);
	m_iInvalidZ = static_cast<int>(z >> SECTION_SHIFT);
	const unsigned int index = jpog::GetTreeCellIndex(m_iInvalidX, m_iInvalidZ);
	if (m_aCells[index].x != m_iInvalidX || m_aCells[index].z != m_iInvalidZ)
	{
		m_iInvalidX = m_iInvalidZ = -1;
		return;
	}
	const auto left = static_cast<float>(x & ~7u);
	const auto top = static_cast<float>(z & ~7u);
	for (auto tree = m_pTrees[index].Begin(); tree != m_pTrees[index].End(); ++tree)
		if (jpog::IsTreeInCell(tree->m_vPosition, left, top))
			tree->m_uiType |= 0x80;
}

void ATreeManager::ResetInvalidColour()
{
	if (m_iInvalidX == -1 || m_iInvalidZ == -1)
		return;
	const unsigned int index = jpog::GetTreeCellIndex(m_iInvalidX, m_iInvalidZ);
	if (m_aCells[index].x == m_iInvalidX && m_aCells[index].z == m_iInvalidZ)
		for (auto tree = m_pTrees[index].Begin(); tree != m_pTrees[index].End(); ++tree)
			tree->m_uiType &= 0x7F;
	m_iInvalidX = m_iInvalidZ = -1;
}

TLightingNode* ATreeManager::GetLightingNode()
{
	return m_pLightingNode;
}
