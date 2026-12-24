// Units with a model, components and sounds.

#include "game/AAnimBreakpoint.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationState.h"
#include "game/AGeomTemplateInstance.h"
#include "game/AStationarySteer.h"
#include "game/AUnitComponent.h"
#include "game/AUnitTraits.h"
#include "game/AVisibleUnit.h"
#include "game/AnimationFixture.h"
#include "game/SaveFixture.h"
#include "game/TestSoundManager.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

using jpog::test::g_aChannels;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TNodeList;
using Toshi::TNodeWrapper;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

int g_iComponents = 0; // that exist

class CountingComponent : public AUnitComponent
{
public:
	CountingComponent() { ++g_iComponents; }
	~CountingComponent() override { --g_iComponents; }
	TClass& GetClass() const override;
	void OnPostCreate() override { ++m_iPostCreated; }
	bool Serialise(ASaveData& data) override
	{
		data.PutValue("Value", m_iValue);
		return true;
	}
	bool Deserialise(ASaveData& data) override { return data.GetValue("Value", m_iValue); }
	void PostDeserialiseLink() override { ++m_iLinked; }

	static TClass m_sClass;
	int m_iValue = 0;
	int m_iPostCreated = 0;
	int m_iLinked = 0;
	float m_fTime = 0.0f;

protected:
	void Imp_UpdateControl(float time) override { m_fTime += time; }

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

class SpecialComponent : public CountingComponent
{
public:
	TClass& GetClass() const override;
	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

class TestVisibleUnit : public AVisibleUnit
{
public:
	TClass& GetClass() const override;
	void FootstepCallback(const AAnimBreakpoint*) override { ++m_iSteps; }
	void OnRenderChange(bool isRendered) override { m_iRenderChanges += isRendered ? 1 : 100; }
	void OnLODChange() override { ++m_iLODChanges; }

	using AVisibleUnit::AddAnimBreakPoint;
	using AVisibleUnit::GetLoopingSound;
	using AVisibleUnit::m_uiSatisfiedDrives;
	using AVisibleUnit::StopLoopSound;

	static TClass m_sClass;
	int m_iSteps = 0;
	int m_iRenderChanges = 0;
	int m_iLODChanges = 0;

protected:
	TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }
	void LoadINX() override { LoadSoundBreakPointsFromINX(); }

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(CountingComponent, AUnitComponent)
JPOG_DEFINE_CLASS(SpecialComponent, CountingComponent)
JPOG_DEFINE_CLASS(TestVisibleUnit, AVisibleUnit)

constexpr char RAPTOR[] = R"(Unit { TClass = TestVisibleUnit; }
Flags { UnitFlags = 2048; }
Animations { Model = raptor; }
BreakPoints {
	BreakPoint { Type = sound; Sound = SFX_LOOP; Animation = walk_lp; Time = 15.0; Volume = 9.0; Pitch = 2.0; }
	BreakPoint { Type = footstep; Animation = walk_lp; Time = 6.0; ShakeRadius = 4.0; }
	BreakPoint { Animation = walk_lp; Time = 3.0; }
	Other { Type = sound; Sound = SFX_ONCE; Animation = walk_lp; Time = 21.0; }
}
Sound_BreakPoints {
	SFX_ONCE { animname = walk_lp; framenum = 24; volume = 0.5; }
	SFX_LOOP { animname = nonsense_lp; framenum = 24; }
	SFX_NONE { animname = walk_lp; framenum = 27; }
	sfx_once { animname = walk_lp; framenum = 27; }
	Footstep_BreakPoints {
		Left {
			duration = 1.5;
			SFX_ONCE { animname = walk_lp; framenum = 9; type = Footstep; pitch = 2.0; }
			SFX_LOOP { animname = walk_lp; framenum = 12; }
		}
	}
}
)";

// A park with the unit "raptor".
struct Park : jpog::test::AnimationFixture
{
	Park() : AnimationFixture("jpog_visible_unit_tests"), manager(std::make_unique<AUnitManager>())
	{
		jpog::test::UnitManagerAccess::CreateManagers(*manager);
		folder.Write("Data/Models/raptor.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(Options())));
		const std::string traits = std::string("Traits { ") + AUnitTraits::GetTraitString(0xB) + " = 3.0; " +
		                           AUnitTraits::GetTraitString(0xC) + " = 2.0; " + AUnitTraits::GetTraitString(0xD) +
		                           " = 6.0; }\n";
		jpog::test::WriteUnit(folder, "raptor.ini", RAPTOR + traits);
	}
	~Park() { manager->DestroyAllUnits(); }

	static jpog::test::SkeletonOptions Options()
	{
		jpog::test::SkeletonOptions options;
		options.sequenceNames[0] = "idle_brth_lp";
		options.sequenceNames[1] = "walk_lp";
		return options;
	}
	TestVisibleUnit& Create()
	{
		AUnit* unit = manager->CreateUnit("raptor", TVector3(10.0f, 0.0f, 20.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(unit != nullptr);
		return static_cast<TestVisibleUnit&>(*unit);
	}

	ASoundManager sounds;
	std::unique_ptr<AUnitManager> manager;
};

} // namespace

TEST_CASE_FIXTURE(Park, "AVisibleUnit: is created from its file")
{
	TestVisibleUnit& unit = Create();
	AAnimatableObject* object = unit.GetAnimatableObject();
	REQUIRE(object != nullptr);
	REQUIRE(object->GetModelInstance() != nullptr);
	CHECK(object->IsVisible());
	CHECK(object->GetModelInstance()->m_eFadeType == AFadeDist::TYPE_BUILDING); // it isn't an active unit
	CHECK(unit.LoadBaseWalkSpeedScale() == 1.5f);
	CHECK(unit.LoadBaseRunSpeedScale() == 0.5f);
	CHECK(object->GetWalkAnimSpeed() == 1.5f);
	CHECK(object->GetRunAnimSpeed() == 0.5f);
	CHECK(unit.GetNNPerception() != nullptr);
	CHECK(unit.GetNumTraits() == 0x13);
	CHECK(unit.GetTraitIndex(TCString(AUnitTraits::GetTraitString(0xC))) == 0xC);
	CHECK(unit.GetTraitIndex(TCString(AUnitTraits::GetTraitString(3))) == 3);
	CHECK(unit.GetTraitIndex(TCString("nonsense")) == -1);
	CHECK(unit.GetTrait(0xD) == 6.0f);

	CHECK(unit.GetBoundingSphere().AsVector4().x == 10.0f);
	CHECK(unit.GetBoundingSphere().AsVector4().z == 20.0f);
	unit.UpdateAesthetics(0.1f);
	CHECK(object->GetModelInstance()->m_oPosition == TVector3(10.0f, 0.0f, 20.0f));

	const AGeom* geom = unit.GetCollisionGeom();
	CHECK(geom != nullptr);
	unit.RefreshCollisionGeom();
	CHECK(unit.GetCollisionGeom() == geom);

	unit.DestroyAnimationModels();
	CHECK(unit.GetAnimatableObject() == nullptr);
	unit.ForceAnimationPositionUpdate(); // nothing to do
	unit.UpdateAesthetics(0.1f);
	CHECK(unit.LoadAnimationModels(nullptr));
	CHECK(unit.GetAnimatableObject() != nullptr);
}

TEST_CASE_FIXTURE(Park, "AVisibleUnit: flags and hashing")
{
	TestVisibleUnit& unit = Create();
	// All are on at first.
	CHECK(unit.SetControl(false));
	CHECK_FALSE(unit.IsControl());
	CHECK_FALSE(unit.SetControl(true));
	CHECK(unit.IsControl());
	CHECK(unit.SetMovement(false));
	CHECK_FALSE(unit.IsMovement());
	CHECK(unit.SetAesthetics(false));
	CHECK_FALSE(unit.IsAesthetics());
	CHECK(unit.IsControl());
	CHECK(unit.SetHashing(false));
	CHECK_FALSE(unit.IsHashing());
	CHECK_FALSE(unit.SetHashExclude(true));
	CHECK(unit.IsHashExclude());
	CHECK(unit.SetHashExclude(false));
	CHECK(unit.IsHashException());
	CHECK(static_cast<int>(unit.SetHashException(static_cast<AUnit::AUnitHashException>(0))) == 1);
	CHECK_FALSE(unit.IsHashException());
	CHECK(unit.HashTimeStampCheck(5));
	CHECK_FALSE(unit.HashTimeStampCheck(5));
	CHECK(unit.GetHashTimeStamp() == 5);

	CHECK_FALSE(unit.DoesSatisfyAnyDrives(0xFF));
	unit.m_uiSatisfiedDrives = 1 << 9;
	CHECK(unit.DoesSatisfyAnyDrives(0));
	CHECK(unit.DoesSatisfyDrive(9));
	CHECK_FALSE(unit.DoesSatisfyDrive(1));

	unit.SetSimLOD(static_cast<AUnit::AUnitLOD>(0));
	CHECK(unit.m_iLODChanges == 0);
	unit.SetSimLOD(static_cast<AUnit::AUnitLOD>(1));
	CHECK(unit.m_iLODChanges == 1);
	CHECK(static_cast<int>(unit.GetSimLOD()) == 1);

	unit.SetRender(false);
	unit.m_iRenderChanges = 0;
	unit.SetRender(true);
	unit.SetRender(true);
	unit.SetRender(false);
	CHECK(unit.m_iRenderChanges == 101);
	unit.SetVisible(true);
	CHECK(unit.GetAnimatableObject()->IsRender());
}

TEST_CASE_FIXTURE(Park, "AVisibleUnit: walking speeds are a part of the running speed")
{
	TestVisibleUnit& unit = Create();
	unit.SetToRunMode(AVisibleUnit::SETMODE_MODIFIER, 0.75f);
	CHECK(unit.GetSteer().GetSpeedModifier() == 0.75f);
	unit.SetToWalkMode(AVisibleUnit::SETMODE_DESIRED, 0.75f);
	CHECK(unit.GetSteer().GetSpeedModifier() == 0.5f / 1.5f * 0.75f);
	unit.SetToRunMode(AVisibleUnit::SETMODE_DIRECT, -1.0f); // keeps the old one
	CHECK(unit.GetSteer().GetSpeedModifier() == 0.5f / 1.5f * 0.75f);
	unit.SetToAutoRunMode(AVisibleUnit::SETMODE_DIRECT);
	CHECK(unit.GetSteer().GetSpeedModifier() == 1.0f);
	unit.SetToAutoWalkMode(AVisibleUnit::SETMODE_DIRECT);
	CHECK(unit.GetSteer().GetSpeedModifier() == 0.5f / 1.5f);
}

TEST_CASE_FIXTURE(Park, "AVisibleUnit: components")
{
	g_iComponents = 0;
	TestVisibleUnit& unit = Create();
	CHECK(unit.GetComponentIndex(AUnitComponent::m_sClass) == -1);
	CHECK(unit.GetComponent(AUnitComponent::m_sClass) == nullptr);
	unit.AddNewComponent(SpecialComponent::m_sClass);
	unit.AddNewComponent(CountingComponent::m_sClass);
	REQUIRE(unit.GetNumComponents() == 2);
	auto* special = static_cast<CountingComponent*>(unit.GetComponent(0));
	auto* counting = static_cast<CountingComponent*>(unit.GetComponent(1));
	CHECK(special->m_iPostCreated == 1);
	CHECK(special->GetOwner() == &unit);
	CHECK(unit.GetComponentIndex(CountingComponent::m_sClass) == 0);
	CHECK(unit.GetComponent(CountingComponent::m_sClass) == special);
	CHECK(unit.GetComponentExactly(CountingComponent::m_sClass) == counting);
	CHECK(unit.GetComponentExactly(AUnitComponent::m_sClass) == nullptr);

	TNodeList<TNodeWrapper<AUnitComponent>> found;
	unit.GetComponents(SpecialComponent::m_sClass, found);
	CHECK(found.Count() == 1);
	unit.GetComponents(AUnitComponent::m_sClass, found);
	CHECK(found.Count() == 3);
	CHECK(found.Last()->m_pObject == counting);
	unit.GetComponents(jpog::test::Pooled("CountingComponent"), found);
	CHECK(found.Count() == 3);
	found.DeleteAll();

	unit.UpdateControl(0.5f);
	CHECK(special->m_fTime == 0.5f);
	CHECK(counting->m_fTime == 0.5f);

	auto* other = new SpecialComponent;
	CHECK_FALSE(unit.ReplaceComponent(AUnitComponent::m_sClass, *other));
	CHECK(unit.ReplaceComponent(CountingComponent::m_sClass, *other));
	CHECK(unit.GetComponent(1) == other);
	CHECK(g_iComponents == 2);
	manager->DestroyUnit(&unit);
	CHECK(g_iComponents == 0);
}

TEST_CASE_FIXTURE(Park, "AVisibleUnit: saves its components")
{
	TestVisibleUnit& unit = Create();
	unit.AddNewComponent(SpecialComponent::m_sClass);
	unit.AddNewComponent(CountingComponent::m_sClass);
	static_cast<CountingComponent*>(unit.GetComponent(0))->m_iValue = 12;
	static_cast<CountingComponent*>(unit.GetComponent(1))->m_iValue = 34;

	TestVisibleUnit& other = Create();
	const std::string text = jpog::test::CheckSaved(unit, other);
	CHECK(text.find("SpecialComponent") != std::string::npos);
	REQUIRE(other.GetNumComponents() == 2);
	auto* component = static_cast<CountingComponent*>(other.GetComponent(0));
	CHECK(component->IsExactly(SpecialComponent::m_sClass));
	CHECK(component->m_iValue == 12);
	other.PostDeserialiseLinkComponents();
	CHECK(component->m_iLinked == 1);

	// Those that are there already.
	component->m_iValue = 0;
	const jpog::test::TemporaryFolder saves("jpog_save_components");
	jpog::test::SaveText(saves, [&](ASaveData& data) { unit.SerialiseComponents(data); });
	jpog::test::LoadText(saves, [&](ASaveData& data) { other.DeserialiseExistingComponents(data); });
	CHECK(other.GetNumComponents() == 2);
	CHECK(component->m_iValue == 12);

	unit.SetAutoSerialiseComponents(false);
	const std::string without = jpog::test::SaveText(saves, [&](ASaveData& data) { unit.Serialise(data); });
	CHECK(without.find("NumComponents") == std::string::npos);
}

TEST_CASE_FIXTURE(Park, "AVisibleUnit: sounds and steps of its animations")
{
	TestVisibleUnit& unit = Create();
	AAnimationState* walk = unit.GetAnimatableObject()->GetObjectType()->GetState(OBJECT_ANIM_WALK);
	REQUIRE(walk != nullptr);
	TNodeList<AAnimBreakpoint>* breakpoints = walk->GetAnimBreakpoints(walk->GetAnimationID("lp"));
	REQUIRE(breakpoints != nullptr);
	const auto frame = [](const AAnimBreakpoint& breakpoint)
	{ return static_cast<int>(Toshi::TMath::Round(breakpoint.GetBPTime() * 30.0f)); };
	std::string order;
	for (const AAnimBreakpoint* it = breakpoints->Begin(); it != breakpoints->End(); it = it->Next())
		order += std::to_string(frame(*it)) + ":" + std::to_string(it->GetType()) + " ";
	CHECK(order == "6:1 9:1 9:2 12:2 15:2 24:2 ");

	const auto find = [&](int number, int type) -> AAnimBreakpoint&
	{
		for (AAnimBreakpoint* it = breakpoints->Begin(); it != breakpoints->End(); it = it->Next())
			if (frame(*it) == number && it->GetType() == type)
				return *it;
		FAIL("no such breakpoint");
		return *breakpoints->Begin();
	};
	const AParams& shake = find(6, 1).GetUserData();
	CHECK(shake.NumParams() == 5);
	CHECK(shake.GetParam(0).GetFloat() == 0.1f);
	CHECK(shake.GetParam(2).GetFloat() == 4.0f);
	CHECK(shake.GetParam(4).GetInt32() == -1);
	const AParams& step = find(9, 1).GetUserData();
	CHECK(step.GetParam(0).GetFloat() == 1.5f);
	CHECK(step.GetParam(1).GetFloat() == 0.15f);
	CHECK(step.GetParam(4).GetInt32() == 1);
	// Quirk: the last group once more.
	const AParams& again = find(9, 2).GetUserData();
	CHECK(again.GetParam(0).GetInt32() == 1);
	CHECK(again.GetParam(2).GetFloat() == 2.0f);
	CHECK(find(12, 2).GetUserData().GetParam(4).GetInt32() == 2); // is there already

	find(6, 1).ExecuteCallback(unit);
	CHECK(unit.m_iSteps == 1);

	unit.GetAnimatableObject()->SetRender(false, false);
	find(15, 2).ExecuteCallback(unit);
	CHECK(g_aChannels.empty());
	unit.GetAnimatableObject()->SetRender(true, false);
	find(15, 2).ExecuteCallback(unit);
	REQUIRE(g_aChannels.size() == 1);
	const int loop = g_aChannels.begin()->first;
	CHECK(g_aChannels[loop].sound == jpog::test::LOOPING_SOUND);
	CHECK(g_aChannels[loop].volume == 5.0f);
	CHECK(g_aChannels[loop].pitch == 2.0f);
	CHECK_FALSE(g_aChannels[loop].isPaused);
	CHECK(unit.GetLoopingSound(jpog::test::LOOPING_SOUND) == loop);
	CHECK(unit.GetLoopingSound(1) == -1);

	char idle[] = "idle_brth_lp";
	unit.AddAnimBreakPoint(1, 20.0f, idle);
	AAnimationState* idling = unit.GetAnimatableObject()->GetObjectType()->GetState(OBJECT_ANIM_IDLE);
	breakpoints = idling->GetAnimBreakpoints(idling->GetAnimationID("brth_lp"));
	REQUIRE(breakpoints != nullptr);
	CHECK(breakpoints->Begin()->GetBPTime() == 1.0f / 30.0f); // ignores the time
	breakpoints->Begin()->ExecuteCallback(unit);
	REQUIRE(g_aChannels.size() == 2);
	const float pitch = g_aChannels.rbegin()->second.pitch; // a random one
	CHECK(pitch >= 0.8f);
	CHECK(pitch <= 1.2f);
	CHECK(unit.GetLoopingSound(1) == -1);

	CHECK_FALSE(unit.StopLoopSound(1));
	CHECK(unit.StopLoopSound(jpog::test::LOOPING_SOUND));
	CHECK(g_aChannels.count(loop) == 0);
	unit.AddLoopSound(g_aChannels.begin()->first);
	manager->DestroyUnit(&unit);
	CHECK(g_aChannels.empty());
}
