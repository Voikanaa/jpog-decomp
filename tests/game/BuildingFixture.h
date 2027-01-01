#pragma once

// A building whose model has animations and paths, in a park with a unit manager. Each animation takes 2 seconds.

#include "game/AAnimatableObject.h"
#include "game/AGUIMenuItem.h"
#include "game/AModel.h"
#include "game/AStationarySteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AnimationFixture.h"
#include "game/TestParkManagers.h"
#include "game/TestRoads.h"
#include "game/TestSoundManager.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeletonInstance.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

class AnimatedBuilding : public AUnitBuilding
{
public:
	Toshi::TClass& GetClass() const override;
	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}
	const AGeom* GetCollisionGeom() override { return m_pShape ? m_pShape : AUnitBuilding::GetCollisionGeom(); }
	AUnitOrders* GetOrders() override { return m_pOrders ? m_pOrders : AUnitBuilding::GetOrders(); }
	bool CountOrder() // can be an order's function
	{
		++m_iOrderCount;
		return true;
	}

	using AUnitBuilding::AttachSafariPaths;
	using AUnitBuilding::DeleteComponents;
	using AUnitBuilding::DetermineRelativeRoadPosition;

	static Toshi::TClass m_sClass;

	const AGeom* m_pShape = nullptr;  // instead of that of its file
	AUnitOrders* m_pOrders = nullptr; // instead of those of all buildings
	int m_iOrderCount = 0;

protected:
	Toshi::TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }
	void LoadINX() override {}
	void PlaceFootPrintUIFlags(bool, FacingDirection) override {} // the tests have no terrain

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
namespace jpog::test
{

// Orders that also delete their menus.
struct TestOrders : AUnitOrders
{
	~TestOrders()
	{
		delete GetCommandMenu();
		delete GetOrderMenu();
	}
};

struct BuildingFixture : AnimationFixture
{
	explicit BuildingFixture(const char* folderName)
	    : AnimationFixture(folderName), manager(std::make_unique<AUnitManager>())
	{
		UnitManagerAccess::CreateManagers(*manager);
		SkeletonOptions options;
		options.boneNames[0] = "PathHook";
		options.boneNames[1] = "t_palm01";
		options.boneNames[2] = "t_fern2";
		options.moreSequences = {"bld_Lift_up", "bld_Lift_dn",  "bld_door2_up", "bld_door2_dn", "bld_wheel_lp",
		                         "bld_bell",    "bld_bell_end", "Path_sp1",     "Path_sp2",     "Path_vis"};
		folder.Write("Data/Models/tower.tmd", MakeModel(MakeSkeleton(options)));
		folder.Write("Data/Models/flag.tmd", MakeModel(MakeSkeleton()));
	}
	~BuildingFixture()
	{
		manager->DestroyAllUnits();
		ParkManagerAccess::ForgetUnits();
	}

	// `sections` is what else its file has.
	AnimatedBuilding& CreateBuilding(const std::string& sections,
	                                 const Toshi::TVector3& facing = Toshi::TVector3(0.0f, 0.0f, 1.0f),
	                                 const Toshi::TVector3& position = Toshi::TVector3(10.0f, 0.0f, 20.0f))
	{
		WriteUnit(folder, "tower.ini",
		          "Unit { TClass = AnimatedBuilding; " + footprint +
		              " }\n"
		              "Animations { Model = tower; }\n" +
		              sections);
		AUnit* unit = manager->CreateUnit("tower", position, facing);
		REQUIRE(unit != nullptr);
		return static_cast<AnimatedBuilding&>(*unit);
	}

	// Lets time pass for the animations of a unit's model.
	void Animate(AVisibleUnit& unit, float time)
	{
		AAnimatableObject* object = unit.GetAnimatableObject();
		renderer.BeginScene();
		renderer.EndScene();
		object->GetModelInstance()->GetSequence()->GetModelInstance()->GetSkeletonInstance()->UpdateTime(time);
		object->UpdateAnims(0.0f, nullptr);
	}

	std::string footprint = "FootprintX = 4; FootprintY = 2;"; // in blocks of the terrain
	ASoundManager sounds;
	ParkManagerAccess park;
	std::unique_ptr<AUnitManager> manager;
};

} // namespace jpog::test
