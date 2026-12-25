#include "game/ABuildingAnimationSystem.h"

#include "game/AAnimatableObject.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "toshi/render/DefineClass.h"

using jpog::BuildingEffect;
using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

constexpr int MAX_ANIMATIONS = 20;
constexpr float WAIT_TIME = 1.4f;
constexpr float TREE_GROW_TIME = 1.5f;
constexpr float TREE_DELAY = 0.25f; // between one tree and the next
constexpr float FULL_TREES_TIME = 120.0f;

void SetTreesToFullSize(AUnitBuilding& building)
{
	auto& trees = building.GetTreeList();
	for (auto tree = trees.Begin(); tree != trees.End(); ++tree)
		tree->m_fScale = 1.0f;
}

// Returns true once the last tree has grown. The original calculates a size that swings around 1 for growing trees, but
// then gives them their full size.
bool GrowTrees(AUnitBuilding& building, float time)
{
	auto& trees = building.GetTreeList();
	bool isFinished = false;
	float start = 0.0f;
	for (auto tree = trees.Begin(); tree != trees.End(); ++tree)
	{
		const float treeTime = time - start;
		if (treeTime <= 0.0f)
			return false;
		tree->m_fScale = 1.0f;
		isFinished = treeTime >= TREE_GROW_TIME;
		start += TREE_DELAY;
	}
	return isFinished;
}

void ResetModel(AUnitBuilding& building)
{
	AAnimatableObject& model = *building.GetAnimatableObject();
	model.SetTranslateDirect(building.GetSteer().GetPosition());
	model.SetScaleDirect(TVector3(1.0f, 1.0f, 1.0f));
}

} // namespace

JPOG_DEFINE_CLASS(ABuildingAnimationSystem, Toshi::TTask)

ABuildingAnimationSystem::ABuildingAnimationSystem()
{
	for (int i = 0; i < MAX_ANIMATIONS; ++i)
		m_oFree.InsertHead(new BuildingEffect());
}

ABuildingAnimationSystem::~ABuildingAnimationSystem() = default;

void ABuildingAnimationSystem::AddBuilding(AUnitBuilding* building, BUILDINGANIM animation)
{
	if (m_oFree.IsEmpty())
		return;
	BuildingEffect* node = m_oFree.Begin();
	m_oFree.Remove(node);
	node->building = jpog::GetUnitProxy(*building);
	node->animation = animation;
	node->time = 0.0f;
	m_oActive.InsertTail(node);
	if (animation == BUILDINGANIM_PLACED)
		SetTreesToFullSize(*building);
}

void ABuildingAnimationSystem::RemoveAllAnims()
{
	while (!m_oActive.IsEmpty())
	{
		BuildingEffect* node = m_oActive.Begin();
		if (AUnit* building = node->building->GetUnit())
			ResetModel(static_cast<AUnitBuilding&>(*building));
		m_oActive.Remove(node);
		m_oFree.InsertHead(node);
	}
}

bool ABuildingAnimationSystem::OnUpdate(float deltaTime)
{
	BuildingEffect* next;
	for (BuildingEffect* node = m_oActive.Begin(); node != m_oActive.End(); node = next)
	{
		next = node->Next();
		node->time += deltaTime;

		auto* building = static_cast<AUnitBuilding*>(node->building->GetUnit());
		bool isFinished = !building;
		if (building)
		{
			switch (node->animation)
			{
			case BUILDINGANIM_PLACED:
				node->time = 0.0f;
				node->animation = BUILDINGANIM_FULL_TREES;
				break;
			case BUILDINGANIM_WAIT:
				isFinished = node->time > WAIT_TIME;
				break;
			case BUILDINGANIM_GROW_TREES:
				isFinished = GrowTrees(*building, node->time);
				break;
			case BUILDINGANIM_FULL_TREES:
				SetTreesToFullSize(*building);
				isFinished = node->time > FULL_TREES_TIME;
				break;
			}
		}
		if (!isFinished)
			continue;
		if (building)
			ResetModel(*building);
		m_oActive.Remove(node);
		m_oFree.InsertHead(node);
	}
	return true;
}
