// What dinosaurs and people want most. The missions that come with the game have the drives of real dinosaurs, as the
// original calculated them.

#include "game/ADriveGroups.h"
#include "game/ADriveTypes.h"
#include "game/ASaveData.h"
#include "game/TestActiveUnit.h"
#include "game/TestGameKernel.h"
#include "game/TestParkState.h"
#include "render/GameFiles.h"
#include "support/OriginalModule.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <string>

using Toshi::TCString;
using Toshi::TVector3;
using Toshi::TWString;

namespace
{

enum Variable
{
	FOOD_ENERGY,
	WATER,
	WASTE,
	SLEEPINESS,
	SEDATE,
	USABLE_ENERGY,
	SOCIALISE,
	STRESS,
	SICKNESS,
	TERRITORY,
	HUNT = 12
};

class FakePerception : public APerception
{
public:
	float GetDanger(AvailabilityType type, const AUnit&, AUnit** other) override
	{
		if (other != nullptr)
			*other = m_pAggressor;
		return m_afDanger[type];
	}
	float GetTerritoryRating(const AUnit&) const override { return 0.0f; }
	float GetHighestAvailability(AvailabilityType type, const AUnit&) override { return m_afAvailable[type]; }
	using APerception::GetHighestUnitUID;
	unsigned int GetHighestUnitUID(AvailabilityType type, const AUnit&) override
	{
		return type == AVAILABILITY_COMPETITOR ? m_uiCompetitor : 0;
	}
	unsigned int GetHighestUnitUID_PosOffset(AvailabilityType type, const AUnit&, const TVector3& position) override
	{
		return type == AVAILABILITY_COMPETITOR && position.x == 5.0f ? m_uiCompetitor : 0;
	}
	bool GetHighestAvailabilityPos(AvailabilityType type, const AUnit&, TVector3&) override
	{
		return type == AVAILABILITY_WATER && m_bWaterKnown;
	}
	float GetSpeciesCrowding(const AUnit&) override { return 0.0f; }

	AUnit* m_pAggressor = nullptr;
	float m_afDanger[AVAILABILITY_COUNT] = {};
	float m_afAvailable[AVAILABILITY_COUNT] = {};
	unsigned int m_uiCompetitor = 0;
	bool m_bWaterKnown = false;
};

// A healthy dinosaur that wants nothing.
struct Dinosaur
{
	explicit Dinosaur(unsigned int id = 7) : unit(map, id)
	{
		unit.m_bDinosaur = true;
		unit.m_pPerception = &perception;
		unit.m_afVars[FOOD_ENERGY] = unit.m_afVars[WATER] = unit.m_afVars[USABLE_ENERGY] = unit.m_afVars[HUNT] = 1.0f;
	}

	template <class T> ADriveValue Update(unsigned int* type = nullptr) const
	{
		T drive;
		CHECK(drive.Create(3, unit));
		CHECK(drive.GetDriveValue().m_uiType == 3);
		if (type != nullptr)
			*type = drive.GetDriveType();
		return drive.GetDriveValue();
	}
	template <class T> float Value() const { return Update<T>().m_fValue; }

	AUIDMap map;
	FakePerception perception;
	AActiveUnit unit;
};

class TestDrive : public ADrive
{
public:
	explicit TestDrive(unsigned int type = 0)
	{
		m_uiType = type;
		m_fN = 1.0f;
	}
	float Need(const AActiveUnit&) override { return m_fNeed; }
	float Avail(const AActiveUnit&) override { return m_fAvailable; }
	void Set(float value) { m_oValue.m_fValue = value; }
	void SetNA(float n, float a)
	{
		m_fN = n;
		m_fA = a;
	}

	float m_fNeed = 0.0f;
	float m_fAvailable = 0.0f;
};

class TestGroup : public ADriveGroup
{
public:
	using ADriveGroup::Clamp;
	using ADriveGroup::Hysteresis;
	using ADriveGroup::InitHysteresis;
	using ADriveGroup::Max;
	using ADriveGroup::Threshold;
	bool Create(const AActiveUnit&) override { return true; }
	ADriveValue CalcDriveGroup() override { return {0, 0.0f}; }
};

unsigned char Decide(const AActiveUnit& unit)
{
	ADriveManager manager;
	REQUIRE(manager.Create(unit));
	CHECK(manager.GetPrimaryDrive() == 0);
	manager.CalcPrimaryDrive(unit, 3.5f);
	return manager.GetPrimaryDrive();
}

} // namespace

TEST_CASE("APerception: names of what is available, and what the base class knows")
{
	const TestGameKernel kernel;
	CHECK(APerception::GetAvailabilityTypeFromName(TCString("friend")) == APerception::AVAILABILITY_FRIEND);
	CHECK(APerception::GetAvailabilityTypeFromName(TCString("aggressor")) == APerception::AVAILABILITY_AGGRESSOR);
	CHECK(APerception::GetAvailabilityTypeFromName(TCString("lure")) == APerception::AVAILABILITY_LURE);
	CHECK(APerception::GetAvailabilityTypeFromName(TCString("danger")) == APerception::AVAILABILITY_COUNT);

	Dinosaur dinosaur;
	const AUnit& unit = dinosaur.unit.m_oUnit;
	APerception& perception = dinosaur.perception;
	CHECK(perception.GetHighestUnitUID(APerception::AVAILABILITY_FOOD, unit, nullptr) == 0);
	CHECK(perception.GetHighestUnitUID(unit, nullptr) == 0);
	CHECK(perception.GetAvailabilityCount(APerception::AVAILABILITY_FOOD) == 0);
	CHECK(perception.GetUnitCount(unit, nullptr) == 0);
	TVector3 position(1.0f, 2.0f, 3.0f);
	CHECK_FALSE(perception.GetClosestWaterHeight(unit, position, 1.0f));
	CHECK(position.x == 1.0f);
}

TEST_CASE("ADrive: a need counts for more if what is needed is there")
{
	const TestGameKernel kernel;
	const Dinosaur dinosaur;
	TestDrive drive(9);
	drive.SetNA(0.5f, 0.25f);
	drive.m_fNeed = 0.5f;
	CHECK(drive.Create(2, dinosaur.unit));
	CHECK(drive.GetDriveValue().m_uiType == 2);
	CHECK(drive.GetDriveValue().m_fValue == 0.25f);
	drive.m_fAvailable = 0.5f; // 0.5 * (0.5 + 0.5 * 0.75)
	drive.Update(dinosaur.unit);
	CHECK(drive.GetDriveValue().m_fValue == 0.4375f);
	drive.m_fAvailable = 1.0f; // never more than the need
	drive.Update(dinosaur.unit);
	CHECK(drive.GetDriveValue().m_fValue == 0.5f);
	CHECK(drive.GetLastDriveValue() == 0.0f);
	CHECK(drive.GetDriveType() == 9);
	CHECK(drive.GetDriveTypeA() == 9);
	CHECK(drive.GetN() == 0.5f);
	CHECK(drive.GetA() == 0.25f);
}

TEST_CASE("ADriveGroup: how values are combined")
{
	const TestGameKernel kernel;
	TestGroup group;
	TestDrive drive;

	const ADriveValue best = group.Max(3, ADriveValue{1, 0.5f}, ADriveValue{2, 0.75f}, ADriveValue{3, 0.75f});
	CHECK(best.m_uiType == 2);
	CHECK(best.m_fValue == 0.75f);
	CHECK(group.Threshold({4, 0.5f}, 0.5f).m_fValue == 0.0f);
	CHECK(group.Threshold({4, 0.75f}, 0.5f).m_fValue == 0.75f);
	CHECK(group.Clamp({4, 0.75f}, 0.5f).m_fValue == 0.5f);
	CHECK(group.Clamp({4, 0.25f}, 0.5f).m_fValue == 0.25f);

	// Rising: small until it passes the upper limit. Falling: large until it passes the lower one.
	drive.Set(0.125f);
	CHECK(group.Hysteresis(drive, 0.25f, 0.75f).m_fValue == 0.125f);
	drive.Set(0.5f);
	CHECK(group.Hysteresis(drive, 0.25f, 0.75f).m_fValue == 0.125f);
	drive.Set(0.875f);
	CHECK(group.Hysteresis(drive, 0.25f, 0.75f).m_fValue == 0.875f);
	drive.Set(0.5f);
	CHECK(group.Hysteresis(drive, 0.25f, 0.75f).m_fValue == 0.875f);

	const float starts[][2] = {{0.125f, 0.125f}, {0.875f, 0.875f}, {0.375f, 0.25f}, {0.625f, 0.75f}, {0.5f, 0.75f}};
	for (const auto& start : starts)
	{
		drive.Set(start[0]);
		group.InitHysteresis(drive, 0.25f, 0.75f);
		CHECK(drive.GetLastDriveValue() == start[1]);
	}
}

TEST_CASE("Drives: what a dinosaur needs")
{
	const TestGameKernel kernel;
	Dinosaur dinosaur;
	AActiveUnit& unit = dinosaur.unit;
	FakePerception& perception = dinosaur.perception;
	unsigned int type = 0;

	CHECK(dinosaur.Value<ACommandDrive>() == 0.0f);
	unit.m_bHasCommand = true;
	CHECK(dinosaur.Value<ACommandDrive>() == 0.9f);

	CHECK(dinosaur.Value<ADeadDrive>() == 0.0f);
	unit.m_bUnitDead = true;
	CHECK(dinosaur.Value<ADeadDrive>() == 2.0f);
	unit.m_bUnitDead = false;

	CHECK(dinosaur.Value<AHurtDrive>() == 0.0f);
	unit.m_bHurt = true;
	CHECK(dinosaur.Value<AHurtDrive>() == 0.9f);

	CHECK(dinosaur.Value<AMusterDrive>() == 0.0f);
	unit.m_bMusterTarget = true;
	CHECK(dinosaur.Value<AMusterDrive>() == 1.0f);

	CHECK(dinosaur.Value<ASedateDrive>() == 0.0f);
	unit.m_afVars[SEDATE] = 0.01f;
	CHECK(dinosaur.Value<ASedateDrive>() == 1.0f);

	unit.m_afVars[USABLE_ENERGY] = 0.25f;
	CHECK(dinosaur.Value<AExhaustionDrive>() == 0.75f);
	unit.m_bMachineLocked = true;
	CHECK(dinosaur.Value<AExhaustionDrive>() == 0.0f);

	unit.m_afVars[SICKNESS] = 0.5f;
	CHECK(dinosaur.Value<ASickDrive>() == 0.0f);
	unit.m_bSick = true;
	CHECK(dinosaur.Value<ASickDrive>() == 0.5f);

	unit.m_afVars[STRESS] = 0.5f;
	CHECK(dinosaur.Value<AStressDrive>() == 0.5f);
	unit.m_bStressed = true;
	CHECK(dinosaur.Value<AStressDrive>() == 1.0f);

	unit.m_afVars[SOCIALISE] = 0.25f;
	CHECK(dinosaur.Value<APlayDrive>() == 0.0f);
	perception.m_afAvailable[APerception::AVAILABILITY_PLAY] = 0.5f; // counts twice
	CHECK(dinosaur.Value<APlayDrive>() == 0.5f);

	perception.m_afAvailable[APerception::AVAILABILITY_LURE] = 0.5f; // 0.5 * (0.5 * 1.2)
	CHECK(dinosaur.Value<ALureDrive>() == doctest::Approx(0.3f));

	CHECK(dinosaur.Value<ADefendDrive>() == 0.0f);
	CHECK(dinosaur.Update<ADirectiveDrive>(&type).m_fValue == 0.0f);
	CHECK(type == 18);
}

TEST_CASE("Drives: food and water")
{
	const TestGameKernel kernel;
	Dinosaur dinosaur;
	AActiveUnit& unit = dinosaur.unit;
	FakePerception& perception = dinosaur.perception;

	unit.m_afVars[FOOD_ENERGY] = 0.5f;
	CHECK(dinosaur.Value<AHungerDrive>() == 0.45f);
	unit.m_bCarnivore = true;
	unit.m_afTraits[49] = 0.5f;
	CHECK(dinosaur.Value<AHungerDrive>() == 0.45f);
	unit.m_afVars[HUNT] = 0.25f; // wants to hunt
	CHECK(dinosaur.Value<AHungerDrive>() == 0.9f);
	perception.m_afAvailable[APerception::AVAILABILITY_FOOD] = 1.0f;
	CHECK(dinosaur.Value<AHungerDrive>() == 1.01f);

	unit.m_afVars[WATER] = 0.125f;
	CHECK(dinosaur.Value<AThirstDrive>() == doctest::Approx(0.875f * 0.9f));
	perception.m_bWaterKnown = true;
	perception.m_afAvailable[APerception::AVAILABILITY_WATER] = 0.5f; // 0.9 + 0.5 * 0.4 is more than 1
	CHECK(dinosaur.Value<AThirstDrive>() == 1.01f);
	unit.m_afVars[WATER] = 0.5f;
	CHECK(dinosaur.Value<AThirstDrive>() == 0.5f);
}

TEST_CASE("AFleeDrive: who flees from what")
{
	const TestGameKernel kernel;
	Dinosaur dinosaur;
	AActiveUnit& unit = dinosaur.unit;
	FakePerception& perception = dinosaur.perception;
	AUnit vehicle(dinosaur.map, 8);
	perception.m_afDanger[APerception::AVAILABILITY_AGGRESSOR] = 0.25f; // counts twice
	CHECK(dinosaur.Value<AFleeDrive>() == 0.5f);
	perception.m_pAggressor = &vehicle;
	CHECK(dinosaur.Value<AFleeDrive>() == 0.5f);

	jpog::test::g_pVehicle = &vehicle;
	CHECK(dinosaur.Value<AFleeDrive>() == 0.0f);
	unit.m_afVars[STRESS] = 0.7f;
	CHECK(dinosaur.Value<AFleeDrive>() == 0.5f);

	unit.m_bCarnivore = true;
	unit.m_afTraits[6] = 6.0f;
	CHECK(dinosaur.Value<AFleeDrive>() == 0.5f);
	perception.m_afDanger[APerception::AVAILABILITY_COMPETITOR] = 0.2f;
	CHECK(dinosaur.Value<AFleeDrive>() == 0.0f);
	unit.m_afTraits[6] = 5.0f;
	CHECK(dinosaur.Value<AFleeDrive>() == 0.5f);
	unit.m_pPerception = nullptr;
	CHECK(dinosaur.Value<AFleeDrive>() == 0.0f);
	jpog::test::g_pVehicle = nullptr;
}

TEST_CASE("AFlockDrive: staying with the herd")
{
	const TestGameKernel kernel;
	Dinosaur dinosaur;
	AActiveUnit& unit = dinosaur.unit;
	unsigned int type = 0;
	unit.m_oFlock.radius = 10.0f;
	unit.m_oFlock.centreMass = TVector3(0.0f, 0.0f, 20.0f);
	CHECK(dinosaur.Value<AFlockDrive>() == 0.0f);

	unit.m_bHasFlock = true;
	CHECK(dinosaur.Value<AFlockDrive>() == 0.0f); // 45 are allowed
	unit.m_bWantFlockImpulse = true;
	CHECK(dinosaur.Update<AFlockDrive>(&type).m_fValue == 0.9f);
	CHECK(type == 20);
	unit.m_bEnraged = true;
	CHECK(dinosaur.Value<AFlockDrive>() == 0.0f);
	unit.m_bEnraged = false;

	unit.m_vPosition = TVector3(0.0f, 0.0f, 10.0f); // just near enough
	CHECK(dinosaur.Value<AFlockDrive>() == 0.0f);
	unit.m_oFlock.alphaDrive = 25;
	CHECK(dinosaur.Value<AFlockDrive>() == 0.0f);
	unit.m_bGroupHunt = true;
	CHECK(dinosaur.Update<AFlockDrive>(&type).m_fValue == 0.9f);
	CHECK(type == 25);
	unit.m_oFlock.alphaDrive = 6;
	CHECK(dinosaur.Value<AFlockDrive>() == 0.0f);

	unit.m_bFlockAlpha = true;
	CHECK(dinosaur.Value<AFlockDrive>() == 0.0f);
	unit.m_oFlock.needsFood = true;
	CHECK(dinosaur.Update<AFlockDrive>(&type).m_fValue == 0.9f);
	CHECK(type == 5);
}

TEST_CASE("ATerritoryDrive, ADefTerritoryDrive: rivals")
{
	const TestGameKernel kernel;
	Dinosaur dinosaur;
	Dinosaur rival(9);
	AActiveUnit& unit = dinosaur.unit;
	FakePerception& perception = dinosaur.perception;
	unit.m_bTerritoryAllowed = unit.m_bTerritorial = unit.m_bTerritory = true;
	unit.m_afVars[TERRITORY] = 0.875f;
	perception.m_afDanger[APerception::AVAILABILITY_COMPETITOR] = 1.0f;
	CHECK(dinosaur.Value<ATerritoryDrive>() == 0.0f);
	perception.m_uiCompetitor = 9;
	CHECK(dinosaur.Value<ATerritoryDrive>() == 0.0f);
	jpog::test::g_pRival = &rival.unit;
	CHECK(dinosaur.Value<ATerritoryDrive>() == 0.0f);
	rival.unit.m_afVars[TERRITORY] = 0.75f;
	CHECK(dinosaur.Value<ATerritoryDrive>() == 1.0f); // counts twice
	rival.unit.m_bTerritorialLocked = true;
	CHECK(dinosaur.Value<ATerritoryDrive>() == 0.0f);
	rival.unit.m_bTerritorialLocked = false;
	unit.m_afVars[TERRITORY] = 0.625f;
	CHECK(dinosaur.Value<ATerritoryDrive>() == 0.0f);
	unit.m_bTerritoryScriptRunning = true;
	CHECK(dinosaur.Value<ATerritoryDrive>() == 1.0f);
	jpog::test::g_pRival = nullptr;

	// A new drive doesn't look for intruders for 20 seconds.
	CHECK(dinosaur.Value<ADefTerritoryDrive>() == 0.0f);
	unit.m_bDefendTerritory = true;
	CHECK(dinosaur.Value<ADefTerritoryDrive>() == 0.0f);
	unit.m_bTerritorialDefense = true;
	CHECK(dinosaur.Value<ADefTerritoryDrive>() == 0.9f);
	unit.m_bDefendTerritory = false;
	unit.m_bTerritoryUpdateNeeded = true;
	CHECK(dinosaur.Value<ADefTerritoryDrive>() == 0.9f);
}

TEST_CASE("ADriveManager: the most important drive wins")
{
	const TestGameKernel kernel;
	Dinosaur dinosaur;
	AActiveUnit& unit = dinosaur.unit;
	FakePerception& perception = dinosaur.perception;
	CHECK(Decide(unit) == 1);
	unit.m_afVars[SOCIALISE] = 0.25f;
	perception.m_afAvailable[APerception::AVAILABILITY_PLAY] = 1.0f;
	CHECK(Decide(unit) == 13);
	unit.m_afVars[SLEEPINESS] = 1.0f;
	CHECK(Decide(unit) == 8);
	unit.m_afVars[SLEEPINESS] = 0.0f;
	unit.m_afVars[FOOD_ENERGY] = 0.0f;
	perception.m_afAvailable[APerception::AVAILABILITY_FOOD] = 1.0f;
	CHECK(Decide(unit) == 5);
	unit.m_afVars[STRESS] = 1.0f; // before the other needs of the body
	CHECK(Decide(unit) == 16);
	unit.m_bHurt = true;
	CHECK(Decide(unit) == 22);
	unit.m_afVars[SEDATE] = 0.5f;
	CHECK(Decide(unit) == 4);
	unit.m_bUnitDead = true;
	CHECK(Decide(unit) == 2);
	unit.m_bHasCommand = true;
	CHECK(Decide(unit) == 19);
	unit.m_bDinosaur = false;
	unit.m_bHuman = true; // doesn't take commands
	CHECK(Decide(unit) == 2);
	unit.m_bUnitDead = unit.m_bHurt = false;
	unit.m_afVars[SEDATE] = 0.0f;
	CHECK(Decide(unit) == 5);

	unit.m_bHuman = false;
	ADriveManager none;
	CHECK_FALSE(none.Create(unit));
	none.CalcPrimaryDrive(unit, 5.0f);
	CHECK(none.GetPrimaryDrive() == 0);
}

TEST_CASE("ADriveManager: how often it decides")
{
	const TestGameKernel kernel;
	Dinosaur dinosaur;
	ADriveManager manager; // starts with 0 to 1 second
	REQUIRE(manager.Create(dinosaur.unit));
	manager.CalcPrimaryDrive(dinosaur.unit, 2.0f);
	CHECK(manager.GetPrimaryDrive() == 0);
	manager.CalcPrimaryDrive(dinosaur.unit, 1.5f);
	CHECK(manager.GetPrimaryDrive() == 1);
	manager.SetPrimaryDrive(6);
	manager.CalcPrimaryDrive(dinosaur.unit, 3.0f);
	CHECK(manager.GetPrimaryDrive() == 6);
	manager.ForceRefresh();
	manager.CalcPrimaryDrive(dinosaur.unit, 0.5f);
	CHECK(manager.GetPrimaryDrive() == 1);
	dinosaur.unit.m_bUpdatedOften = true;
	manager.SetPrimaryDrive(6);
	manager.CalcPrimaryDrive(dinosaur.unit, 1.5f);
	CHECK(manager.GetPrimaryDrive() == 1);
}

TEST_CASE("Drives: saves, also those of older versions")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_drives");
	const TCString directory(("abs:" + folder.Get().generic_string()).c_str());
	Dinosaur dinosaur;
	dinosaur.unit.m_bMusterTarget = true;
	dinosaur.unit.m_afVars[SOCIALISE] = 0.25f; // counts twice
	dinosaur.perception.m_afAvailable[APerception::AVAILABILITY_PLAY] = 1.0f;

	{
		ASaveData data(false);
		REQUIRE(data.CreateNew(directory, TCString("test"), TWString(""), ASaveData::SAVEFILE_TEXT));
		jpog::test::g_fnRootTask = [&](ASaveData& save)
		{
			ADriveManager manager;
			manager.Create(dinosaur.unit);
			manager.SetPrimaryDrive(19); // commands aren't saved
			manager.Serialise(save);
			APlayDrive play;
			play.Create(0, dinosaur.unit);
			ADefTerritoryDrive territory;
			ACommunicateDrive communicate;
			AMateDrive mate;
			save.StartSubSection("DriveGroup");
			for (ADrive* drive : {static_cast<ADrive*>(&play), static_cast<ADrive*>(&territory),
			                      static_cast<ADrive*>(&communicate), static_cast<ADrive*>(&mate)})
				drive->Serialise(save);
			save.EndSubSection("DriveGroup");
			save.PutValue("After", 5);
		};
		CHECK(data.Serialise());
	}

	const std::filesystem::path path = folder.Get() / "test.sav";
	std::ifstream stream(path, std::ios::binary);
	std::string text(std::istreambuf_iterator<char>(stream), {});
	stream.close();
	const auto replace = [&text](const std::string& from, const std::string& to)
	{
		const std::size_t position = text.find(from);
		REQUIRE(position != std::string::npos);
		text.replace(position, from.size(), to);
	};
	replace("APsychologicalDriveGroup = 131072u", "APsychologicalDriveGroup = 65536u");
	replace("AMusterDrive = 65538u", "AMusterDrive = 65537u");
	folder.Write("test.sav", jpog::test::Bytes(text.begin(), text.end()));

	ASaveData data(true);
	REQUIRE(data.Open(directory, TCString("test"), TWString("")));
	jpog::test::g_fnRootTask = [&](ASaveData& save)
	{
		// The manager's groups have the new layout: only its own value can be read here.
		unsigned char primary = 0;
		save.StartSubSection("DriveManager");
		CHECK(save.GetValue("Drive", primary));
		CHECK(primary == 1);
		save.EndSubSection("DriveManager");

		APsychologicalDriveGroup group;
		group.Create(Dinosaur().unit);
		CHECK(group.Result().m_fValue == 0.0f);
		CHECK(group.Deserialise(save));
		CHECK(group.Result().m_fValue == 0.5f);
		CHECK(group.Result().m_uiType == 13);
		AMusterDrive muster; // was not in the save, so nothing is read
		muster.Create(0, dinosaur.unit);
		CHECK(muster.GetDriveValue().m_fValue == 1.0f);
		CHECK(muster.Deserialise(save));
		CHECK(muster.GetDriveValue().m_uiType == 6);
		CHECK(muster.GetDriveValue().m_fValue == 0.0f);
		int after = 0;
		CHECK(save.GetValue("After", after));
		CHECK(after == 5);
	};
	CHECK(data.Deserialise());
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_CASE("ADriveSystem: the dinosaurs in the game's missions decide as in the original")
{
	const std::filesystem::path missions = jpog::test::OriginalModuleDirectory() / "Data/Missions/Islands";
	if (!std::filesystem::exists(missions))
	{
		MESSAGE("skipped: no original game");
		return;
	}
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_drives");
	const Dinosaur dinosaur;
	int count = 0;
	int skipped = 0;
	int different = 0;
	for (const auto& entry : std::filesystem::directory_iterator(missions))
	{
		if (entry.path().extension() != ".sav")
			continue;
		std::ifstream stream(entry.path(), std::ios::binary);
		const std::string mission(std::istreambuf_iterator<char>(stream), {});
		// Only the drives, one after another.
		std::string text = mission.substr(0, mission.find("\tAGameController {"));
		int dinosaurs = 0;
		for (std::size_t start = 0; (start = mission.find("DriveManager {", start)) != std::string::npos; ++dinosaurs)
		{
			const std::size_t indent = start - (mission.rfind('\n', start) + 1);
			const std::string end = "\n" + std::string(indent, '\t') + "}";
			const std::size_t stop = mission.find(end, start) + end.size();
			text += "\t" + mission.substr(start, stop - start) + "\r\n";
			start = stop;
		}
		if (dinosaurs == 0)
			continue;
		text += "}\r\n";
		folder.Write("test.sav", jpog::test::Bytes(text.begin(), text.end()));

		jpog::test::g_fnRootTask = [&](ASaveData& data)
		{
			for (int i = 0; i < dinosaurs; ++i)
			{
				unsigned char drive = 0;
				float interval = 0.0f;
				ADinosaurDriveSystem system;
				system.Create(dinosaur.unit);
				data.StartSubSection("DriveManager");
				data.GetValue("Drive", drive);
				data.GetValue("UpdateInterval", interval);
				system.Deserialise(data);
				data.EndSubSection("DriveManager");
				const unsigned char ours = system.CalcPrimaryDrive();
				// Saving stops commands, and a drive of 0 was never calculated.
				if (drive == 0 || (drive == 1 && ours == 19))
					++skipped;
				else if (ours != drive)
				{
					++different;
					MESSAGE(entry.path().stem().string(), " ", i, ": ", int(drive), " ", int(ours));
				}
				++count;
			}
		};
		ASaveData data(true);
		REQUIRE(data.Open(TCString(("abs:" + folder.Get().generic_string()).c_str()), TCString("test"), TWString("")));
		CHECK(data.Deserialise());
	}
	CHECK(count == 468);
	CHECK(skipped == 17);
	CHECK(different == 0);
}

#endif
