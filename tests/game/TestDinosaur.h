#pragma once

// Dinosaurs that stand still, and a park for them.

#include "game/AAnimatableObject.h"
#include "game/APerception.h"
#include "game/AStationarySteer.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitTraits.h"
#include "game/AnimationFixture.h"
#include "game/SpeciesPark.h"

#include <doctest/doctest.h>
#include <string>

class TestDinosaur : public AUnitDinosaur
{
public:
	Toshi::TClass& GetClass() const override;

	using AActiveUnit::m_afDriveRates;
	using AActiveUnit::m_afVars;
	using AActiveUnit::m_fDeltaTime;
	using AActiveUnit::m_pTarget;
	using AActiveUnit::m_uiPrimaryDrive;
	using AActiveUnit::SetFlags;
	using enum AActiveUnit::StateFlags;
	using AUnit::m_afTraits;
	using AUnit::m_uiFlags;
	using AUnitDinosaur::Imp_UpdateControl;
	using AUnitDinosaur::UpdateAge;
	using AUnitDinosaur::UpdateUnitVariables;

	void SetPerception(APerception* perception) // it now belongs to the dinosaur
	{
		delete m_pActivePerception;
		m_pActivePerception = perception;
	}

	const AGeom* GetCollisionGeom() override { return m_pShape ? m_pShape : AUnitDinosaur::GetCollisionGeom(); }

	static Toshi::TClass m_sClass;

	const AGeom* m_pShape = nullptr; // instead of that of its file

protected:
	Toshi::TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }
	void LoadINX() override { LoadSoundBreakPointsFromINX(); } // without particles

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

namespace jpog::test
{

// The dinosaurs of a SpeciesPark. `traits` are more of them for all species ("Name = 1; "), `sections` more of their
// files.
struct DinosaurPark : SpeciesPark, GameAnimations
{
	explicit DinosaurPark(const std::string& traits = "", const std::string& sections = "")
	    : SpeciesPark("TestDinosaur", GetTraits() + traits,
	                  std::string("Flags { UnitFlags = 2099200; }\nAnimations { Model = raptor; }\n"
	                              "Drives { Drive_Hunger = 0.5; Drive_Thirst = 1.0; Drive_Sleep = 0.25; }\n") +
	                      sections),
	      GameAnimations(folder)
	{
		UnitManagerAccess::CreateManagers(*units);
		SkeletonOptions options;
		options.sequenceNames[0] = "idle_brth_lp";
		options.sequenceNames[1] = "walk_lp";
		folder.Write("Data/Models/raptor.tmd", MakeModel(MakeSkeleton(options)));
	}
	~DinosaurPark() { units->DestroyAllUnits(); }

	TestDinosaur& Create(const char* species, const Toshi::TVector3& position = Toshi::TVector3(0.0f, 0.0f, 0.0f),
	                     const Toshi::TVector3& facing = Toshi::TVector3(1.0f, 0.0f, 0.0f))
	{
		AUnit* unit = units->CreateUnit(species, position, facing);
		REQUIRE(unit != nullptr);
		unit->SetVar(AActiveUnit::VAR_HEALTH, 1.0f);
		return static_cast<TestDinosaur&>(*unit);
	}

private:
	static std::string GetTraits() // the size of its shape
	{
		return std::string(AUnitTraits::GetTraitString(0xB)) + " = 3.0; " + AUnitTraits::GetTraitString(0xC) +
		       " = 2.0; " + AUnitTraits::GetTraitString(0xD) + " = 6.0; ";
	}
};

} // namespace jpog::test
