#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/ASteerInteraction.h"
#include "game/ASteerKinematics.h"
#include "game/TestGameKernel.h"
#include "game/TestParkState.h"
#include "game/TestUnit.h"
#include "ppropertyparser/PProperties.h"
#include "render/GameFiles.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TManagedPtr;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

std::vector<std::string> s_aLog;

// Its facing and velocity can be set.
class TestKinematics : public ASteerKinematicsSimple2D
{
public:
	const TVector3& GetFacingDir() override { return m_oFacing; }
	TVector3 GetVelocity() override { return m_oVelocity; }

	TVector3 m_oFacing = TVector3(1.0f, 0.0f, 0.0f);
	TVector3 m_oVelocity = TVector3(0.0f, 0.0f, 0.0f);
};

class TestSteer : public ASteer
{
public:
	using ASteer::CalcPathFollowSteer;
	using ASteer::CalcPathFollowSteer2D;
	using ASteer::DeserialiseKinematics;
	using ASteer::GetRelativeToVehicle2D;
	using ASteer::SerialiseKinematics;

	ASteerKinematics* GetSteerKinematics() override { return &m_oKinematics; }
	ASteerInteraction* GetCurrentSteerInteraction() override { return m_pInteraction.get(); }
	bool AssignSteerInteraction(ASteerInteraction* interaction) override
	{
		if (m_pInteraction)
			return false;
		m_pInteraction.reset(interaction);
		return true;
	}
	bool CancelSteerInteraction() override
	{
		s_aLog.emplace_back("cancelled");
		return true;
	}

	TestKinematics m_oKinematics;
	std::unique_ptr<ASteerInteraction> m_pInteraction;
	int m_iLOD = -1;

protected:
	bool Imp_Update(float time) override { return time > 0.0f; }
	bool Imp_Create(const ASteerTraits& traits, const TVector3& position, int lod) override
	{
		m_iLOD = lod;
		return m_oKinematics.Create(position, position, traits, 1.0f);
	}
	bool Imp_Create(ASteer& other, int lod) override
	{
		m_iLOD = lod;
		return m_oKinematics.Create(other);
	}
	int Imp_GetMaxLOD() const override { return 2; }
	void Imp_ChangedLOD(int lod) override { m_iLOD = lod; }
};

class TestInteraction : public ASteerInteraction
{
public:
	TestInteraction(ASteerInteractionNode* node, ASteer* steer) : ASteerInteraction(node, steer) {}
	void Update(float, ASteer*) override { s_aLog.emplace_back("update"); }
	bool IsFinished(ASteer*) override { return m_bIsFinished; }

	bool m_bIsFinished = false;
};

class TestInteractionNode : public ASteerInteractionNode
{
public:
	TClass& GetClass() const override { return m_sClass; }
	bool Initialise(const PProperties* properties) override
	{
		const PPropertyValue* name = properties->GetProperty(Toshi::TSystem::GetCStringPool()->Get("Name"));
		if (name == nullptr)
			return false;
		m_sName = name->GetTPCString().GetCString().GetString(0);
		return true;
	}
	ASteerInteraction* CheckForNewInteraction(ASteer* steer) override
	{
		s_aLog.push_back(m_sName);
		return m_sName == "never" ? nullptr : new TestInteraction(this, steer);
	}
	void InteractionDestroyed(ASteerInteraction*) override { s_aLog.push_back(m_sName + " destroyed"); }

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject() { return new TestInteractionNode(); }
	static TObject* TSTDCALL CreateObjectInPlace(void*) { return nullptr; }
	static void TSTDCALL InitialiseStatic() {}
	static void TSTDCALL DeinitialiseStatic() {}

	std::string m_sName;
};

TClass TestInteractionNode::m_sClass("TestInteractionNode", &ASteerInteractionNode::m_sClass, CreateObject,
                                     CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);

} // namespace

TEST_CASE("AUIDMap: units by their ids")
{
	AUIDMap map;
	TManagedPtr<AUnitProxy> early;
	map.Retrieve(7, early); // before the unit exists
	CHECK(early->GetUnit() == nullptr);
	CHECK(!map.Exists(7));
	{
		TestUnit unit(map, 7);
		TestUnit sameList(map, 7 + 2048);
		CHECK(jpog::GetUnitProxy(unit).Get() == early.Get());
		CHECK(early->GetUnit() == &unit);
		CHECK(map.Exists(7));
		CHECK(map.RetrieveTempPtr(7 + 2048) == &sameList);
		CHECK(map.RetrieveTempPtr(8) == nullptr);
	}
	CHECK(!map.Exists(7));
	CHECK(early->GetRefCount() == 1);
	const AUnitProxy* const released = early.Get();
	early = TManagedPtr<AUnitProxy>();
	map.Retrieve(9, early);
	CHECK(early.Get() == released); // used again
}

TEST_CASE("ASteerKinematicsSimple2D: goes straight to a point")
{
	AUIDMap map;
	TestUnit unit(map, 1);
	unit.m_oSteerTraits.m_fMaxSpeed = 8.0f;
	unit.m_oSteerTraits.m_fMaxTurnRate = 3.0f;
	ASteerKinematicsSimple2D kinematics;
	const TVector3 start(1.0f, 0.0f, 0.0f);
	const TVector3 target(5.0f, 0.0f, 3.0f); // 5 away
	kinematics.Create(start, start, unit.m_oSteerTraits, 2.0f);
	CHECK(kinematics.GetSpeedRatio() == 0.25f);
	CHECK(kinematics.GetSpeedFromModifier(0.5f) == 4.0f);
	CHECK(kinematics.GetMaxTurnRate() == 3.0f);
	CHECK(!kinematics.IsSeekingConstant());
	kinematics.SetSeekConstant(target);
	CHECK(kinematics.IsSeekingConstant());
	kinematics.Update(1.0f, nullptr);
	CHECK(kinematics.GetPosition() == start);
	TVector3 exact;
	kinematics.ReconstructExactPosition(exact);
	CHECK(exact.x == doctest::Approx(2.6f)); // 2 of 5 done
	CHECK(exact.z == doctest::Approx(1.2f));
	kinematics.ReconstructExactFacing(exact);
	CHECK(exact.x == doctest::Approx(0.8f));

	TestSteer steer;
	steer.Create(target, unit, 0);
	steer.m_oKinematics.SetPosition(start);
	steer.m_oKinematics.SetSeekConstant(target);
	ASteerKinematicsSimple2D other;
	other.Create(steer); // of a derived class
	CHECK(other.IsSeekingConstant());
	CHECK(other.GetSpeed() == 1.0f);
	CHECK(other.GetSeekTarget() == target);

	kinematics.Update(1.5f, nullptr);
	CHECK(!kinematics.IsSeekingConstant());
	CHECK(kinematics.GetPosition() == target);
	kinematics.SetFullSpeed();
	CHECK(kinematics.GetSpeed() == 8.0f);
	unit.m_oSteerTraits.m_fMaxSpeed = 0.0f;
	CHECK(kinematics.GetSpeedRatio() == 0.0f);
}

TEST_CASE("ASteer: units, speeds and levels of detail")
{
	AUIDMap map;
	TestUnit unit(map, 3);
	unit.m_oSteerTraits.m_fMaxSpeed = 10.0f;
	TestSteer steer;
	const TVector3 position(1.0f, 2.0f, 3.0f);
	CHECK(steer.Create(position, unit, 9));
	CHECK(steer.m_iLOD == 2);
	CHECK(&steer.GetParentUnit() == &unit);
	CHECK(&steer.GetTraits() == &unit.m_oSteerTraits);
	CHECK(steer.ASteer::GetPosition() == position);
	CHECK(!steer.SetSpeedModifier(-1.0f));
	CHECK(steer.SetSpeedModifier(0.5f));
	steer.SetToCurrentFullSpeed();
	CHECK(steer.GetSpeed() == 5.0f);
	CHECK(steer.GetSpeedRatio() == 0.5f);
	steer.SetLOD(5, 2); // both are the highest
	CHECK(steer.m_iLOD == 2);
	steer.SetLOD(2, 1);
	CHECK(steer.m_iLOD == 1);
	CHECK(steer.Update(1.0f));
	CHECK(steer.Command_SetPushed(position, 1.0f));
	CHECK(!steer.Command_StandStill());
	CHECK(!steer.HasArrived());

	TestSteer next;
	CHECK(next.Create(steer, -4));
	CHECK(next.m_iLOD == 0);
	CHECK(&next.GetParentUnit() == &unit);
	CHECK(next.GetSpeedModifier() == 0.5f);
	CHECK(jpog::GetUnitProxy(unit)->GetRefCount() == 3);

	ASteer::ToggleDebugFlag(4);
	CHECK(ASteer::sm_fDebugFlags == 4);
	ASteer::ToggleDebugFlag(4);
	CHECK(ASteer::sm_fDebugFlags == 0);
}

TEST_CASE("ASteer: following a path")
{
	TestSteer steer;
	steer.m_oKinematics.SetPosition(TVector3(2.0f, 0.0f, 3.0f));
	steer.m_oKinematics.m_oVelocity = TVector3(2.0f, 0.0f, 0.0f); // so it will be at 4
	const TVector3 from(0.0f, 0.0f, 0.0f);
	const TVector3 to(10.0f, 0.0f, 0.0f);
	bool isPastEnd = true;
	TVector3 direction;
	CHECK(steer.CalcPathFollowSteer(isPastEnd, direction, from, to, 1.0f));
	CHECK(!isPastEnd);
	CHECK(direction == TVector3(0.0f, 0.0f, -1.0f));
	CHECK(!steer.CalcPathFollowSteer(isPastEnd, direction, from, to, 3.0f)); // near enough

	TVector2 direction2D(1.0f, 0.0f);
	const TVector2 from2D(0.0f, 0.0f);
	CHECK(steer.CalcPathFollowSteer2D(isPastEnd, direction2D, from2D, TVector2(2.0f, 0.0f), 1.0f));
	CHECK(isPastEnd);
	CHECK(direction2D == TVector2(0.0f, -1.0f));
	direction2D = TVector2(-1.0f, 0.0f); // backwards
	CHECK(steer.CalcPathFollowSteer2D(isPastEnd, direction2D, from2D, TVector2(10.0f, 0.0f), 5.0f));
	TVector2 expected(1.0f, 0.0f);
	expected.SetPerpendicular();
	expected.Negate();
	CHECK(direction2D == expected);

	steer.m_oKinematics.m_oFacing = TVector3(0.0f, 5.0f, 2.0f);
	CHECK(steer.GetRelativeToVehicle2D(TVector2(0.0f, 3.0f)).y == 3.0f);
	CHECK(steer.GetRelativeToVehicle2D(TVector2(0.0f, 3.0f)).x == 0.0f);
}

TEST_CASE("ASteer: saved and loaded")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_save_steer");
	const TCString path(("abs:" + folder.Get().generic_string()).c_str());
	AUIDMap map;
	TestUnit unit(map, 3);
	TestSteer steer;
	steer.Create(TVector3(1.0f, 2.0f, 3.0f), unit, 0);
	steer.SetSpeedModifier(0.75f);
	{
		ASaveData data(false);
		REQUIRE(data.CreateNew(path, TCString("test"), Toshi::TWString(""), ASaveData::SAVEFILE_TEXT));
		jpog::test::g_fnRootTask = [&](ASaveData& game)
		{
			steer.Serialise(game, unit, 0);
			steer.SerialiseKinematics(game);
		};
		CHECK(data.Serialise());
	}
	TestSteer loaded;
	ASaveData data(true);
	REQUIRE(data.Open(path, TCString("test"), Toshi::TWString("")));
	jpog::test::g_fnRootTask = [&](ASaveData& game)
	{
		loaded.Deserialise(game, unit, 0);
		const std::unique_ptr<ASteerKinematics> kinematics(
		    loaded.DeserialiseKinematics(game, &ASteerKinematicsSimple2D::m_sClass));
		CHECK(&kinematics->GetTraits() == &unit.m_oSteerTraits);
	};
	CHECK(data.Deserialise());
	CHECK(loaded.GetSpeedModifier() == 0.75f);
	CHECK(&loaded.GetParentUnit() == &unit);
}

TEST_CASE("ASteerInteractionManager: kinds of interactions from a file")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_interactions");
	std::filesystem::create_directories(folder.Get() / "Data");
	const std::string text = "Interaction { Class = TestInteractionNode; Name = \"never\"; }\n"
	                         "Interaction { Class = TestInteractionNode; }\n" // doesn't initialise
	                         "Interaction { Class = Unknown; Name = \"unknown\"; }\n"
	                         "Interaction { Class = TestInteractionNode; Name = \"road\"; Type = \"atroadpoint\"; }\n"
	                         "Interaction { Class = TestInteractionNode; Name = \"always\"; }\n";
	folder.Write("Data/IntnList.ini", {text.begin(), text.end()});
	ASteerInteractionManager manager;
	auto* files = Toshi::TFileManager::GetFileManager()->FindFileSystem("local");
	REQUIRE(files != nullptr);
	files->SetPrefix(folder.Get().string().c_str());
	const bool isCreated = manager.Create();
	REQUIRE(isCreated);

	using Log = std::vector<std::string>;
	s_aLog.clear();
	TestSteer steer;
	CHECK(!manager.CheckForNewInteraction(&steer)); // no time has passed
	manager.Update(0.5f);
	CHECK(manager.CheckForNewInteraction(&steer));
	CHECK(s_aLog == Log{"never", "always"});
	CHECK(!manager.CheckForNewInteractionAtRoadPoint(&steer)); // it is busy
	CHECK(s_aLog == Log{"never", "always", "road", "road destroyed"});

	s_aLog.clear();
	auto& interaction = static_cast<TestInteraction&>(*steer.m_pInteraction);
	CHECK(!interaction.UpdateCheckFinished(1.0f, &steer));
	interaction.m_bIsFinished = true;
	CHECK(interaction.UpdateCheckFinished(1.0f, &steer));
	steer.m_pInteraction.reset();
	CHECK(s_aLog == Log{"update", "cancelled", "always destroyed"});
}

TEST_CASE("AManualInteraction: stops a unit")
{
	TestSteer steer;
	steer.SetSpeed(4.0f);
	auto* interaction = new AManualInteraction(&steer);
	CHECK(steer.AssignSteerInteraction(interaction));
	CHECK(steer.GetSpeed() == 0.0f);
	steer.SetSpeed(1.0f);
	CHECK(!interaction->IsUnitStopped(&steer)); // still slowing down
	steer.SetSpeed(0.0f);
	CHECK(interaction->IsUnitStopped(&steer));
	CHECK(!interaction->IsFinished(&steer));
	interaction->SetFinished();
	CHECK(interaction->IsFinished(&steer));

	TestSteer other;
	AManualInteraction unassigned(&other);
	CHECK(unassigned.IsFinished(&other));
}
