// The model is moved away before each step: an effect that ends puts it back onto its building.

#include "game/ABuildingAnimationSystem.h"
#include "game/BuildingFixture.h"

using Toshi::TVector3;

namespace
{

class TestAnimationSystem : public ABuildingAnimationSystem
{
public:
	using ABuildingAnimationSystem::OnUpdate;
};

struct Fixture : jpog::test::BuildingFixture
{
	Fixture() : BuildingFixture("jpog_building_effect_tests"), building(CreateBuilding("Building { Capacity = 1; }\n"))
	{
		SetTreeSizes(0.0f);
	}

	void MoveModelAway() { building.GetAnimatableObject()->SetTranslateDirect(TVector3(1.0f, 2.0f, 3.0f)); }
	bool IsModelBack()
	{
		TVector3 position;
		building.GetAnimatableObject()->GetTranslateDirect(position);
		return position.x == 10.0f && position.z == 20.0f;
	}
	bool EndsAfter(float time)
	{
		MoveModelAway();
		CHECK(system.OnUpdate(time));
		return IsModelBack();
	}

	void SetTreeSizes(float size)
	{
		for (auto tree = building.GetTreeList().Begin(); tree != building.GetTreeList().End(); ++tree)
			tree->m_fScale = size;
	}
	std::vector<float> GetTreeSizes()
	{
		std::vector<float> sizes;
		for (auto tree = building.GetTreeList().Begin(); tree != building.GetTreeList().End(); ++tree)
			sizes.push_back(tree->m_fScale);
		return sizes;
	}

	AnimatedBuilding& building;
	TestAnimationSystem system;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "ABuildingAnimationSystem: a new building keeps its trees for two minutes")
{
	system.AddBuilding(&building, ABuildingAnimationSystem::BUILDINGANIM_PLACED);
	CHECK(GetTreeSizes() == std::vector<float>{1.0f, 1.0f});
	CHECK_FALSE(EndsAfter(500.0f)); // the time starts now
	SetTreeSizes(0.5f);
	CHECK_FALSE(EndsAfter(120.0f));
	CHECK(GetTreeSizes() == std::vector<float>{1.0f, 1.0f});
	CHECK(EndsAfter(1.0f));
	CHECK_FALSE(EndsAfter(1.0f)); // it's over
}

TEST_CASE_FIXTURE(Fixture, "ABuildingAnimationSystem: trees grow one after the other")
{
	system.AddBuilding(&building, ABuildingAnimationSystem::BUILDINGANIM_GROW_TREES);
	CHECK_FALSE(EndsAfter(0.25f));
	CHECK(GetTreeSizes() == std::vector<float>{1.0f, 0.0f});
	CHECK_FALSE(EndsAfter(1.25f)); // the first one is done
	CHECK(GetTreeSizes() == std::vector<float>{1.0f, 1.0f});
	CHECK(EndsAfter(0.25f));
}

TEST_CASE_FIXTURE(Fixture, "ABuildingAnimationSystem: at most 20 effects, which can all be stopped")
{
	for (int i = 0; i < 21; ++i)
		system.AddBuilding(&building, ABuildingAnimationSystem::BUILDINGANIM_WAIT);
	CHECK_FALSE(EndsAfter(1.25f));
	CHECK(EndsAfter(0.25f));

	system.AddBuilding(&building, ABuildingAnimationSystem::BUILDINGANIM_WAIT);
	MoveModelAway();
	system.RemoveAllAnims();
	CHECK(IsModelBack());
	CHECK_FALSE(EndsAfter(2.0f));

	system.AddBuilding(&building, ABuildingAnimationSystem::BUILDINGANIM_WAIT);
	manager->DestroyUnit(&building);
	CHECK(system.OnUpdate(0.0f)); // without its building
}
