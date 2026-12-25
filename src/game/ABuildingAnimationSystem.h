#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"

class AUnitBuilding;

namespace jpog
{
struct BuildingEffect : Toshi::TNodeList<BuildingEffect>::TNode
{
	Toshi::TManagedPtr<AUnitProxy> building;
	int animation = 0; // ABuildingAnimationSystem::BUILDINGANIM
	float time = 0.0f;
};
} // namespace jpog

// Effects on buildings, such as those that have just been placed (SimJP.exe). At most 20 at a time.
class ABuildingAnimationSystem : public Toshi::TTask
{
public:
	enum BUILDINGANIM // our names; the game only uses the first
	{
		BUILDINGANIM_PLACED, // becomes BUILDINGANIM_FULL_TREES
		BUILDINGANIM_WAIT,   // does nothing for 1.4 seconds
		BUILDINGANIM_GROW_TREES,
		BUILDINGANIM_FULL_TREES // keeps the trees at their full size for 2 minutes
	};

	ABuildingAnimationSystem();
	ABuildingAnimationSystem(const ABuildingAnimationSystem&) = delete;
	ABuildingAnimationSystem& operator=(const ABuildingAnimationSystem&) = delete;
	~ABuildingAnimationSystem() override;

	Toshi::TClass& GetClass() const override;
	void AddBuilding(AUnitBuilding* building, BUILDINGANIM animation);
	void RemoveAllAnims();

	static Toshi::TClass m_sClass;

protected:
	bool OnUpdate(float deltaTime) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TNodeList<jpog::BuildingEffect> m_oActive;
	Toshi::TNodeList<jpog::BuildingEffect> m_oFree;
};
JPOG_ASSERT_SIZE(ABuildingAnimationSystem, 0x44);
