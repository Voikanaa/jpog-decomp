// The trees for programs that test something else: they only remember what was asked for. TreeTests.cpp has the real
// ones.
#include "game/ATreeManager.h"
#include "game/TestParkManagers.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/render/DefineClass.h"

#include <vector>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TTask;

namespace
{

// The trees in the region that ATreeManager::GetType1PointInRegion was asked for last.
std::vector<Toshi::TVector3> g_aFoundTrees;

} // namespace

JPOG_DEFINE_CLASS(ATreeManager, TTask)

ATreeManager::ATreeManager() = default;

ATreeManager::~ATreeManager() = default;

bool ATreeManager::Create()
{
	return TTask::Create();
}

void ATreeManager::OnActivate()
{
}

void ATreeManager::OnDeactivate()
{
}

bool ATreeManager::OnUpdate(float deltaTime)
{
	return TTask::OnUpdate(deltaTime);
}

void ATreeManager::ReduceDensity(unsigned int, unsigned int, unsigned int)
{
}

// "palm" is a group, any other name a tree.
ATreeManager::TREEGROUP ATreeManager::GetTreeGroupEnum(const Toshi::TCString& name)
{
	return name == "palm" ? static_cast<TREEGROUP>(0) : TREEGROUP_NONE;
}

ATreeManager::ATreeNode* ATreeManager::CreateTreeNodeFromGroup(TREEGROUP, unsigned int, const Toshi::TVector3&)
{
	jpog::test::g_aTrees.push_back("group");
	return new ATreeNode;
}

ATreeManager::ATreeNode* ATreeManager::CreateTreeNodeByTreeName(const Toshi::TCString& name, const Toshi::TVector3&)
{
	jpog::test::g_aTrees.push_back(name.GetString(0));
	return new ATreeNode;
}

int ATreeManager::GetVisibleTreeCount()
{
	return jpog::test::g_iVisibleTrees;
}

void ATreeManager::AddBuildingTrees(Toshi::TQList<ATreeNode>&)
{
	++jpog::test::g_iBuildingsWithTrees;
}

void ATreeManager::RemoveBuildingTrees(Toshi::TQList<ATreeNode>&)
{
	--jpog::test::g_iBuildingsWithTrees;
}

bool ATreeManager::GetType1PointInRegion(int left, int top, int right, int bottom, Toshi::TVector3& position)
{
	g_aFoundTrees.clear();
	for (const Toshi::TVector3& tree : jpog::test::g_aGrownTrees)
		if (tree.x >= static_cast<float>(left) && tree.x <= static_cast<float>(right) &&
		    tree.z >= static_cast<float>(top) && tree.z <= static_cast<float>(bottom))
			g_aFoundTrees.push_back(tree);
	return GetNextType1PointInRegion(position);
}

bool ATreeManager::GetNextType1PointInRegion(Toshi::TVector3& position)
{
	if (g_aFoundTrees.empty())
		return false;
	position = g_aFoundTrees.back();
	g_aFoundTrees.pop_back();
	return true;
}

void ATreeManager::ApplyAnimation(unsigned int, unsigned int, TREEANIMATIONTYPE, float strength, const Toshi::TVector3&,
                                  const Toshi::TVector3&, float)
{
	jpog::test::g_aShakenTrees.push_back(strength);
}

void ATreeManager::PlaceTrees(unsigned int x, unsigned int z, TREETYPE type)
{
	jpog::test::g_aTreeChanges.push_back({x, z, type == TREETYPE_PALEO ? "paleo" : "modern"});
	AParkManager::GetTerrain()->SetUIFlags(
	    x, z, type == TREETYPE_PALEO ? ASimJPTerrain::s_uiPaleoTree : ASimJPTerrain::s_uiModernTree);
}

void ATreeManager::RemoveTrees(unsigned int x, unsigned int z)
{
	jpog::test::g_aTreeChanges.push_back({x, z, "remove"});
	AParkManager::GetTerrain()->SetUIFlags(x, z, 0);
}

void ATreeManager::SetInvalidColour(unsigned int x, unsigned int z)
{
	jpog::test::g_aTreeChanges.push_back({x, z, "red"});
}

void ATreeManager::ResetInvalidColour()
{
	jpog::test::g_aTreeChanges.push_back({0, 0, "not red"});
}

void ATreeManager::ResetCacheRegion(unsigned int, unsigned int, unsigned int, unsigned int, bool)
{
}

void ATreeManager::CalcSteepness(unsigned int, unsigned int)
{
	++jpog::test::g_iSteepnessUpdates;
}

void ATreeManager::ReduceEntireDensity(unsigned int amount, bool isShown)
{
	jpog::test::g_aTreeDensities.push_back({-static_cast<int>(amount), isShown});
}

void ATreeManager::IncreaseEntireDensity(unsigned int amount, bool isShown)
{
	jpog::test::g_aTreeDensities.push_back({static_cast<int>(amount), isShown});
}

void ATreeManager::BurnTrees(unsigned int, unsigned int)
{
}

void ATreeManager::Render(Toshi::TPlane*, unsigned int)
{
}
