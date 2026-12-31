// What dinosaurs and people want most. The missions that come with the game have the drives of real dinosaurs, as the
// original calculated them.

#include "game/ADriveGroups.h"
#include "game/ADriveTypes.h"
#include "game/AFlock.h"
#include "game/APerception.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/TestDinosaur.h"
#include "game/TestGameKernel.h"
#include "game/TestParkState.h"
#include "render/GameFiles.h"
#include "support/OriginalModule.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"

#include <algorithm>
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

constexpr AUnitDinosaur::EMUSTERPRIORITY PRIORITY = static_cast<AUnitDinosaur::EMUSTERPRIORITY>(0);
constexpr ADirectivesList::eDirectiveTypesEnum DIRECTIVE = static_cast<ADirectivesList::eDirectiveTypesEnum>(1);

template <class T> ADriveValue Update(const AActiveUnit& unit, unsigned int* type = nullptr)
{
	T drive;
	CHECK(drive.Create(3, unit));
	CHECK(drive.GetDriveValue().m_uiType == 3);
	if (type != nullptr)
		*type = drive.GetDriveType();
	return drive.GetDriveValue();
}
template <class T> float Value(const AActiveUnit& unit)
{
	return Update<T>(unit).m_fValue;
}

// A healthy dinosaur that wants nothing.
struct Dinosaur : jpog::test::DinosaurPark
{
	explicit Dinosaur(const char* species = "steg") : unit(CreateContent(species)), perception(*new FakePerception)
	{
		unit.SetPerception(&perception);
	}

	TestDinosaur& CreateContent(const char* species)
	{
		TestDinosaur& dinosaur = Create(species);
		std::fill_n(dinosaur.m_afVars, static_cast<int>(AActiveUnit::VAR_COUNT), 0.0f);
		for (const int full : {AActiveUnit::VAR_FOOD_ENERGY, AActiveUnit::VAR_WATER, AActiveUnit::VAR_USABLE_ENERGY,
		                       AActiveUnit::VAR_HUNT, AActiveUnit::VAR_HEALTH})
			dinosaur.m_afVars[full] = 1.0f;
		return dinosaur;
	}

	TestDinosaur& unit;
	FakePerception& perception;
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
	const AUnit& unit = dinosaur.unit;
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
	Dinosaur dinosaur;
	TestDinosaur& unit = dinosaur.unit;
	FakePerception& perception = dinosaur.perception;
	unsigned int type = 0;

	CHECK(Value<ACommandDrive>(unit) == 0.0f);
	unit.AddCommandInstruction(DIRECTIVE);
	CHECK(Value<ACommandDrive>(unit) == 0.9f);

	CHECK(Value<ADeadDrive>(unit) == 0.0f);
	unit.SetFlags(TestDinosaur::STATE_DEAD_POSE, true);
	CHECK(Value<ADeadDrive>(unit) == 2.0f);
	unit.SetFlags(TestDinosaur::STATE_DEAD_POSE, false);

	CHECK(Value<AHurtDrive>(unit) == 0.0f);
	unit.SetFlags(TestDinosaur::STATE_HURT, true);
	CHECK(Value<AHurtDrive>(unit) == 0.9f);

	CHECK(Value<AMusterDrive>(unit) == 0.0f);
	unit.MusterUnit(TVector3(0.0f, 0.0f, 0.0f), unit, PRIORITY);
	CHECK(Value<AMusterDrive>(unit) == 1.0f);

	CHECK(Value<ASedateDrive>(unit) == 0.0f);
	unit.m_afVars[AActiveUnit::VAR_SEDATE] = 0.01f;
	CHECK(Value<ASedateDrive>(unit) == 1.0f);

	unit.m_afVars[AActiveUnit::VAR_USABLE_ENERGY] = 0.25f;
	CHECK(Value<AExhaustionDrive>(unit) == 0.75f);
	unit.SetFlags(TestDinosaur::STATE_MACHINE_LOCKED, true);
	CHECK(Value<AExhaustionDrive>(unit) == 0.0f);

	unit.m_afVars[AActiveUnit::VAR_SICKNESS] = 0.5f;
	CHECK(Value<ASickDrive>(unit) == 0.0f);
	CHECK(unit.MakeSick(DISEASE_FLU_2, 1.0f)); // one that herbivores can get
	unit.m_afVars[AActiveUnit::VAR_SICKNESS] = 0.5f;
	CHECK(Value<ASickDrive>(unit) == 0.5f);

	unit.m_afVars[AActiveUnit::VAR_STRESS] = 0.5f;
	CHECK(Value<AStressDrive>(unit) == 0.5f);
	unit.SetFlags(TestDinosaur::STATE_RAMPAGING, true);
	CHECK(Value<AStressDrive>(unit) == 1.0f);

	unit.m_afVars[AActiveUnit::VAR_SOCIALIZE] = 0.25f;
	CHECK(Value<APlayDrive>(unit) == 0.0f);
	perception.m_afAvailable[APerception::AVAILABILITY_PLAY] = 0.5f; // counts twice
	CHECK(Value<APlayDrive>(unit) == 0.5f);

	perception.m_afAvailable[APerception::AVAILABILITY_LURE] = 0.5f; // 0.5 * (0.5 * 1.2)
	CHECK(Value<ALureDrive>(unit) == doctest::Approx(0.3f));

	CHECK(Value<ADefendDrive>(unit) == 0.0f);
	CHECK(Update<ADirectiveDrive>(unit, &type).m_fValue == 0.0f);
	CHECK(type == 18);
}

TEST_CASE("Drives: food and water")
{
	Dinosaur dinosaur;
	TestDinosaur& unit = dinosaur.unit;
	FakePerception& perception = dinosaur.perception;

	unit.m_afVars[AActiveUnit::VAR_FOOD_ENERGY] = 0.5f;
	CHECK(Value<AHungerDrive>(unit) == 0.45f);
	unit.m_afVars[AActiveUnit::VAR_HUNT] = 0.25f;
	unit.m_afTraits[TRAIT_PREDATOR_NEED] = 0.5f;
	CHECK(Value<AHungerDrive>(unit) == 0.45f); // not a carnivore

	unit.m_afVars[AActiveUnit::VAR_WATER] = 0.125f;
	CHECK(Value<AThirstDrive>(unit) == doctest::Approx(0.875f * 0.9f));
	perception.m_bWaterKnown = true;
	perception.m_afAvailable[APerception::AVAILABILITY_WATER] = 0.5f; // 0.9 + 0.5 * 0.4 is more than 1
	CHECK(Value<AThirstDrive>(unit) == 1.01f);
	unit.m_afVars[AActiveUnit::VAR_WATER] = 0.5f;
	CHECK(Value<AThirstDrive>(unit) == 0.5f);
}

TEST_CASE("AHungerDrive: carnivores want to hunt")
{
	Dinosaur dinosaur("raptor");
	TestDinosaur& unit = dinosaur.unit;
	unit.m_afVars[AActiveUnit::VAR_FOOD_ENERGY] = 0.5f;
	unit.m_afTraits[TRAIT_PREDATOR_NEED] = 0.5f;
	CHECK(Value<AHungerDrive>(unit) == 0.45f);
	unit.m_afVars[AActiveUnit::VAR_HUNT] = 0.25f;
	CHECK(Value<AHungerDrive>(unit) == 0.9f);
	dinosaur.perception.m_afAvailable[APerception::AVAILABILITY_FOOD] = 1.0f;
	CHECK(Value<AHungerDrive>(unit) == 1.01f);
}

TEST_CASE("AFleeDrive: who flees from what")
{
	for (const char* species : {"steg", "raptor"})
	{
		CAPTURE(species);
		Dinosaur dinosaur(species);
		TestDinosaur& unit = dinosaur.unit;
		FakePerception& perception = dinosaur.perception;
		TestDinosaur& vehicle = dinosaur.Create("steg");
		perception.m_afDanger[APerception::AVAILABILITY_AGGRESSOR] = 0.25f; // counts twice
		CHECK(Value<AFleeDrive>(unit) == 0.5f);
		perception.m_pAggressor = &vehicle;
		CHECK(Value<AFleeDrive>(unit) == 0.5f);
		vehicle.m_uiFlags |= AUnit::FLAG_VEHICLE;

		if (!unit.IsCarnivore())
		{
			CHECK(Value<AFleeDrive>(unit) == 0.0f);
			unit.m_afVars[AActiveUnit::VAR_STRESS] = 0.7f;
			CHECK(Value<AFleeDrive>(unit) == 0.5f);
		}
		else
		{
			unit.m_afTraits[TRAIT_SIZE] = 6.0f;
			CHECK(Value<AFleeDrive>(unit) == 0.5f);
			perception.m_afDanger[APerception::AVAILABILITY_COMPETITOR] = 0.2f;
			CHECK(Value<AFleeDrive>(unit) == 0.0f);
			unit.m_afTraits[TRAIT_SIZE] = 5.0f;
			CHECK(Value<AFleeDrive>(unit) == 0.5f);
		}
		unit.SetPerception(nullptr);
		CHECK(Value<AFleeDrive>(unit) == 0.0f);
	}
}

TEST_CASE("AFlockDrive: staying with the herd")
{
	Dinosaur dinosaur;
	TestDinosaur& unit = dinosaur.unit;
	TestDinosaur& alpha = dinosaur.Create("steg", TVector3(0.0f, 0.0f, 4.0f));
	unsigned int type = 0;
	unit.SetFlags(TestDinosaur::STATE_NO_FLOCK_IMPULSE, true);
	CHECK(Value<AFlockDrive>(unit) == 0.0f);

	AFlock flock;
	flock.Create(AFlock::FLOCK_MODES(), 1.0f, 1.0f, 2.0f, 4);
	unit.SetFlock(&flock);
	CHECK(Value<AFlockDrive>(unit) == 0.0f); // nobody leads it
	CHECK(flock.AddUnitInternal(alpha.GetUID()));
	flock.CalcFlockGroupParams();
	CHECK(Value<AFlockDrive>(unit) == 0.0f); // 9 are allowed
	unit.SetFlags(TestDinosaur::STATE_NO_FLOCK_IMPULSE, false);
	CHECK(Update<AFlockDrive>(unit, &type).m_fValue == 0.9f);
	CHECK(type == 20);
	unit.m_uiPrimaryDrive = 16; // enraged
	CHECK(Value<AFlockDrive>(unit) == 0.0f);
	unit.m_uiPrimaryDrive = 1;

	TVector3 position(0.0f, 0.0f, 2.0f); // just near enough
	unit.GetSteer().SetPosition(position);
	CHECK(Value<AFlockDrive>(unit) == 0.0f);
	alpha.m_uiPrimaryDrive = 25;
	CHECK(Value<AFlockDrive>(unit) == 0.0f);
	unit.SetFlags(TestDinosaur::STATE_GROUP_HUNT, true);
	CHECK(Update<AFlockDrive>(unit, &type).m_fValue == 0.9f);
	CHECK(type == 25);
	alpha.m_uiPrimaryDrive = 6;
	CHECK(Value<AFlockDrive>(unit) == 0.0f);

	alpha.SetFlock(&flock);
	CHECK(Value<AFlockDrive>(alpha) == 0.0f);
	flock.SetFlockNeed(1, true);
	CHECK(Update<AFlockDrive>(alpha, &type).m_fValue == 0.9f);
	CHECK(type == 5);
	unit.SetFlock(nullptr);
	alpha.SetFlock(nullptr);
}

TEST_CASE("ATerritoryDrive, ADefTerritoryDrive: rivals")
{
	Dinosaur dinosaur;
	TestDinosaur& rival = dinosaur.CreateContent("steg");
	TestDinosaur& unit = dinosaur.unit;
	FakePerception& perception = dinosaur.perception;
	unit.SetFlags(TestDinosaur::STATE_TERRITORIAL, true);
	unit.m_uiPrimaryDrive = 1;
	unit.m_afVars[AActiveUnit::VAR_TERRITORY] = 0.875f;
	perception.m_afDanger[APerception::AVAILABILITY_COMPETITOR] = 1.0f;
	CHECK(Value<ATerritoryDrive>(unit) == 0.0f);
	perception.m_uiCompetitor = 1000; // nobody has this number
	CHECK(Value<ATerritoryDrive>(unit) == 0.0f);
	perception.m_uiCompetitor = rival.GetUID();
	CHECK(Value<ATerritoryDrive>(unit) == 0.0f);
	rival.m_afVars[AActiveUnit::VAR_TERRITORY] = 0.75f;
	CHECK(Value<ATerritoryDrive>(unit) == 1.0f); // counts twice
	rival.SetFlags(TestDinosaur::STATE_TERRITORY_LOCKED, true);
	CHECK(Value<ATerritoryDrive>(unit) == 0.0f);
	rival.SetFlags(TestDinosaur::STATE_TERRITORY_LOCKED, false);
	unit.m_afVars[AActiveUnit::VAR_TERRITORY] = 0.625f;
	CHECK(Value<ATerritoryDrive>(unit) == 0.0f);
	unit.SetFlags(TestDinosaur::STATE_TERRITORY_SCRIPT, true);
	CHECK(Value<ATerritoryDrive>(unit) == 1.0f);

	// A new drive doesn't look for intruders for 20 seconds.
	CHECK(Value<ADefTerritoryDrive>(unit) == 0.0f);
	unit.SetFlags(TestDinosaur::STATE_DEFEND_TERRITORY, true);
	CHECK(Value<ADefTerritoryDrive>(unit) == 0.0f);
	unit.SetFlags(TestDinosaur::STATE_TERRITORIAL_DEFENSE, true);
	CHECK(Value<ADefTerritoryDrive>(unit) == 0.9f);
	unit.SetFlags(TestDinosaur::STATE_DEFEND_TERRITORY, false);
	unit.SetFlags(TestDinosaur::STATE_TERRITORY_UPDATE, true);
	CHECK(Value<ADefTerritoryDrive>(unit) == 0.9f);
}

TEST_CASE("ADriveManager: the most important drive wins")
{
	Dinosaur dinosaur;
	TestDinosaur& unit = dinosaur.unit;
	FakePerception& perception = dinosaur.perception;
	CHECK(Decide(unit) == 1);
	unit.m_afVars[AActiveUnit::VAR_SOCIALIZE] = 0.25f;
	perception.m_afAvailable[APerception::AVAILABILITY_PLAY] = 1.0f;
	CHECK(Decide(unit) == 13);
	unit.m_afVars[AActiveUnit::VAR_SLEEPYNESS] = 1.0f;
	CHECK(Decide(unit) == 8);
	unit.m_afVars[AActiveUnit::VAR_SLEEPYNESS] = 0.0f;
	unit.m_afVars[AActiveUnit::VAR_FOOD_ENERGY] = 0.0f;
	perception.m_afAvailable[APerception::AVAILABILITY_FOOD] = 1.0f;
	CHECK(Decide(unit) == 5);
	unit.m_afVars[AActiveUnit::VAR_STRESS] = 1.0f; // before the other needs of the body
	CHECK(Decide(unit) == 16);
	unit.SetFlags(TestDinosaur::STATE_HURT, true);
	CHECK(Decide(unit) == 22);
	unit.m_afVars[AActiveUnit::VAR_SEDATE] = 0.5f;
	CHECK(Decide(unit) == 4);
	unit.SetFlags(TestDinosaur::STATE_DEAD_POSE, true);
	CHECK(Decide(unit) == 2);
	unit.AddCommandInstruction(DIRECTIVE);
	CHECK(Decide(unit) == 19);
	unit.m_uiFlags &= ~AUnit::FLAG_DINOSAUR;
	unit.m_uiFlags |= AUnit::FLAG_HUMAN; // doesn't take commands
	CHECK(Decide(unit) == 2);
	unit.SetFlags(TestDinosaur::STATE_DEAD_POSE | TestDinosaur::STATE_HURT, false);
	unit.m_afVars[AActiveUnit::VAR_SEDATE] = 0.0f;
	CHECK(Decide(unit) == 5);

	unit.m_uiFlags &= ~AUnit::FLAG_HUMAN;
	ADriveManager none;
	CHECK_FALSE(none.Create(unit));
	none.CalcPrimaryDrive(unit, 5.0f);
	CHECK(none.GetPrimaryDrive() == 0);
}

TEST_CASE("ADriveManager: how often it decides")
{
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
	dinosaur.unit.GetAnimatableObject()->SetRender(true, true);
	REQUIRE(dinosaur.unit.GetAnimatableObject()->IsRender());
	manager.SetPrimaryDrive(6);
	manager.CalcPrimaryDrive(dinosaur.unit, 1.5f);
	CHECK(manager.GetPrimaryDrive() == 1);
}

TEST_CASE("Drives: saves, also those of older versions")
{
	const jpog::test::TemporaryFolder folder("jpog_drives");
	const TCString directory(("abs:" + folder.Get().generic_string()).c_str());
	Dinosaur dinosaur;
	dinosaur.unit.MusterUnit(TVector3(0.0f, 0.0f, 0.0f), dinosaur.unit, PRIORITY);
	dinosaur.unit.m_afVars[AActiveUnit::VAR_SOCIALIZE] = 0.25f; // counts twice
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
		dinosaur.unit.m_afVars[AActiveUnit::VAR_SOCIALIZE] = 0.0f;
		group.Create(dinosaur.unit);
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
