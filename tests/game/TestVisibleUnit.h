#pragma once

// A unit with a model that stands still, and a park for it.

#include "game/AUnitTraits.h"
#include "game/AVisibleUnit.h"
#include "game/AnimationFixture.h"
#include "game/TestSoundManager.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

class TestVisibleUnit : public AVisibleUnit
{
public:
	Toshi::TClass& GetClass() const override;
	void FootstepCallback(const AAnimBreakpoint*) override { ++m_iSteps; }
	void OnRenderChange(bool isRendered) override { m_iRenderChanges += isRendered ? 1 : 100; }
	void OnLODChange() override { ++m_iLODChanges; }
	AFlock* GetFlock() const override { return m_pFlock; }
	void SetFlock(AFlock* flock) override { m_pFlock = flock; }
	bool IsSerialiseable() override { return true; }
	unsigned char GetCurrentDrive() const override { return m_uiDrive; }

	using AVisibleUnit::AddAnimBreakPoint;
	using AVisibleUnit::GetLoopingSound;
	using AVisibleUnit::m_uiSatisfiedDrives;
	using AVisibleUnit::StopLoopSound;

	static Toshi::TClass m_sClass;
	int m_iSteps = 0;
	int m_iRenderChanges = 0;
	int m_iLODChanges = 0;
	AFlock* m_pFlock = nullptr;
	unsigned char m_uiDrive = 0;

protected:
	Toshi::TClass& GetSteerClass() const override;
	void LoadINX() override { LoadSoundBreakPointsFromINX(); }

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

namespace jpog::test
{

// A park with the unit "raptor", which `file` describes but for its traits.
struct VisiblePark : AnimationFixture
{
	explicit VisiblePark(const std::string& file)
	    : AnimationFixture("jpog_visible_unit_tests"), manager(std::make_unique<AUnitManager>())
	{
		UnitManagerAccess::CreateManagers(*manager);
		folder.Write("Data/Models/raptor.tmd", MakeModel(MakeSkeleton(Options())));
		const std::string traits = std::string("Traits { ") + AUnitTraits::GetTraitString(0xB) + " = 3.0; " +
		                           AUnitTraits::GetTraitString(0xC) + " = 2.0; " + AUnitTraits::GetTraitString(0xD) +
		                           " = 6.0; }\n";
		WriteUnit(folder, "raptor.ini", file + traits);
	}
	~VisiblePark() { manager->DestroyAllUnits(); }

	static SkeletonOptions Options()
	{
		SkeletonOptions options;
		options.sequenceNames[0] = "idle_brth_lp";
		options.sequenceNames[1] = "walk_lp";
		return options;
	}
	TestVisibleUnit& Create(const Toshi::TVector3& position = Toshi::TVector3(10.0f, 0.0f, 20.0f),
	                        const Toshi::TVector3& facing = Toshi::TVector3(1.0f, 0.0f, 0.0f))
	{
		AUnit* unit = manager->CreateUnit("raptor", position, facing);
		REQUIRE(unit != nullptr);
		return static_cast<TestVisibleUnit&>(*unit);
	}

	ASoundManager sounds;
	std::unique_ptr<AUnitManager> manager;
};

} // namespace jpog::test
