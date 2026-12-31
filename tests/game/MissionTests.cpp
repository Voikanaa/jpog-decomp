// AMissionController with the missions, their parser and their script functions. A program of its own, as the other
// tests replace the controller.

#include "game/AFeatureInfo.h"
#include "game/AGUIMenu.h"
#include "game/AMiniGameController.h"
#include "game/AMission.h"
#include "game/AMissionController.h"
#include "game/AMissionFSM.h"
#include "game/AnimationFixture.h"
#include "game/SaveFixture.h"
#include "game/SpeciesGui.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/lineshader/TLineShader.h"

#include <chrono>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>

using Toshi::TCString;

namespace jpog::test
{

struct MissionAccess
{
	static AMission& GetRunning(AMissionController& missions) { return *missions.m_oRunning.Begin(); }
	static int CountRunning(AMissionController& missions) { return missions.m_oRunning.Count(); }
	static const AParam& GetVariable(AMissionController& missions, int index)
	{
		return GetRunning(missions).m_oVariables.GetParam(index);
	}
	static std::string GetState(AMissionController& missions)
	{
		return GetRunning(missions).m_pState->m_sName.GetCString().GetString(0);
	}
};

} // namespace jpog::test

using jpog::test::MissionAccess;

namespace
{

constexpr int ACTION_MISSION = 1;
constexpr int SITE_B = 2;

const char* const LIST = R"(
MissionNames = { $Mission_Global, $Mission_First, $Mission_SiteB };
MissionFiles = { "Global.mis", "First.mis", "SiteB.mis" };
MissionDescriptions = { $Mission_Global_D, $Mission_First_D, $Mission_SiteB_D };
MissionFlags = { 1, 9, 16 };
)";

const std::string TIME_LEFT =
    "[dialog]\ntype = PGUIDialog;\nname = TimeLeftHUD;\nEnabled = true;\nVisible = true;\n"
    "widget {\ntype = PGUIDialog;\nname = TimeLeft;\nstyle = Label;\nEnabled = true;\nVisible = true;\n}\n\n";

// The renderer finds these by name, so the linker would drop them.
const jpog::test::TemporaryFolder& UseRendererClasses(const jpog::test::TemporaryFolder& folder)
{
	REQUIRE(Toshi::TClass::Find("TLineShaderHAL", nullptr) == &Toshi::TLineShaderHAL::m_sClass);
	return folder;
}

// A park whose first mission has a script of the test.
struct MissionFixture : jpog::test::SpeciesGui
{
	MissionFixture()
	    : SpeciesGui(TIME_LEFT, {{"Mission_Global", "Global"},
	                             {"Mission_First", "First mission"},
	                             {"Mission_First_D", "About it"},
	                             {"Mission_First_V", "Won"},
	                             {"Mission_First_F", "Lost"},
	                             {"Mission_SiteB", "Site B"}}),
	      animations(UseRendererClasses(folder)), missions(park.missions)
	{
		std::filesystem::create_directories(folder.Get() / "Data/Missions");
		folder.Write("Data/Models/arrow.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		Write("Missions.ini", LIST);
		jpog::test::ParkManagerAccess::SetMiniGameController(&games);
		jpog::test::g_oFeatures.ClearAll();
		REQUIRE(missions.OnCreate());
	}
	~MissionFixture()
	{
		missions.EndCurrentMission();
		jpog::test::ParkManagerAccess::SetMiniGameController(nullptr);
	}

	void Write(const char* name, const std::string& text) const
	{
		std::ofstream(folder.Get() / "Data/Missions" / name) << text;
	}
	// The rest of the script comes after the name.
	bool Start(const std::string& script, bool hasResumed = false)
	{
		Write("First.mis", "mission First\n{\n" + script + "\n}\n");
		return missions.SetCurrentMission(ACTION_MISSION) && missions.StartCurrentMission(hasResumed);
	}
	void Update() const { REQUIRE(MissionAccess::GetRunning(missions).Update()); }
	std::string GetState() const { return MissionAccess::GetState(missions); }
	int GetVariable(int index) const { return MissionAccess::GetVariable(missions, index).GetInt32(); }

	jpog::test::GameAnimations animations;
	AMiniGameController games;
	AMissionController& missions;
};

} // namespace

TEST_SUITE("AMissionController")
{
	TEST_CASE_FIXTURE(MissionFixture, "knows the missions of the list")
	{
		CHECK(AMissionController::GetInstance() == &missions);
		REQUIRE(missions.GetNumMissions() == 3);
		CHECK(missions.GetMissionName(ACTION_MISSION) == Toshi::TSystem::GetLocale()->Get("Mission_First"));
		CHECK(missions.FindMissionForFilename("SiteB.mis") == SITE_B);
		CHECK(missions.FindMissionForFilename("Other.mis") == -1);
		CHECK(missions.IsMissionAction(ACTION_MISSION));
		CHECK_FALSE(missions.IsMissionAction(SITE_B));
		CHECK(missions.IsMissionSiteB(SITE_B));

		CHECK_FALSE(missions.IsMissionOpen(ACTION_MISSION));
		missions.SetMissionOpen(ACTION_MISSION);
		CHECK(missions.IsMissionOpen(ACTION_MISSION));
		missions.SetMissionComplete(ACTION_MISSION, true);
		CHECK(missions.IsMissionComplete(ACTION_MISSION));
		missions.SetMissionComplete(ACTION_MISSION, false);
		CHECK_FALSE(missions.IsMissionComplete(ACTION_MISSION));
	}

	TEST_CASE_FIXTURE(MissionFixture, "runs a mission from its first state to the last")
	{
		REQUIRE(Start(".info \"budget\" 1234\n.info \"objectives\" 2\n.featureenable \"Lab\"\n"
		              ".var count\n.var copy\n"
		              "state One\n{\n count = 5\n copy = count\n transition { goto Two }\n}\n"
		              "state Two\n{\n action SetObjectiveStatus(1, true)\n count = GetCurrentFunds()\n"
		              " transition count == 1234 { copy = 7 direct goto Three }\n}\n"
		              "state Three\n{\n transition copy == 7 { goto Last }\n}\n"
		              "final state Last\n{\n}\n"));
		CHECK(missions.IsMissionRunning());
		CHECK(missions.GetMissionIndex() == ACTION_MISSION);
		CHECK(missions.GetObjectiveCount() == 2);
		CHECK(jpog::GetFeatureInfo().IsFeatureAvailable(jpog::test::Pooled("Lab")));
		CHECK(GetState() == "One");

		Update();
		CHECK(GetState() == "Two");
		CHECK(GetVariable(0) == 5);
		CHECK(GetVariable(1) == 5);

		CHECK_FALSE(missions.IsObjectiveComplete(0));
		Update();
		CHECK(missions.IsObjectiveComplete(0)); // the scripts count from 1
		CHECK_FALSE(missions.IsObjectiveComplete(1));
		CHECK(GetVariable(0) == 1234);
		CHECK(GetVariable(1) == 7);
		CHECK(GetState() == "Last"); // directly
		CHECK(MissionAccess::GetRunning(missions).IsVictorious());

		missions.EndCurrentMission();
		CHECK_FALSE(missions.IsMissionRunning());
		CHECK(MissionAccess::CountRunning(missions) == 0);
	}

	TEST_CASE_FIXTURE(MissionFixture, "asks the park")
	{
		REQUIRE(Start(".var open\n.var emergency\n.var species\n.var difference\n"
		              "state One\n{\n"
		              " action SetParkOpen(true)\n open = GetParkMode(0)\n"
		              " action SetEmergencyMode(true)\n emergency = GetParkMode(1)\n"
		              " species = GetBuildingCount(\"kiosk\")\n difference = 1\n action SubImm(3, 3)\n}\n"
		              "final state Last\n{\n}\n"));
		Update();
		CHECK(GetVariable(0) == 1);
		CHECK(GetVariable(1) == 1);
		CHECK(GetVariable(2) == 0);
		CHECK(GetVariable(3) == -2);
	}

	TEST_CASE_FIXTURE(MissionFixture, "answers the scripts in an empty park")
	{
		struct Call
		{
			const char* text;
			int result;
		};
		// "none" is the number of a unit that doesn't exist.
		static constexpr Call CALLS[] = {
		    {"NumCompleteObjectives()", 0},
		    {"GetObjectiveStatus(1)", 0},
		    {"IsDisplayingHelpDialog()", 0},
		    {"ClearUnitSelections()", 1},
		    {"UnitSelected(\"rangerdp\")", 0},
		    {"UnitExists(\"viscopt\")", 0},
		    {"GetSpeciesCount(\"trex\")", 0},
		    {"GetDinoCount()", 0},
		    {"GetDinoTypeCount(4)", 0},
		    {"SetDinoDNA(\"trex\", 100)", 1},
		    {"GetDinoDNA(\"trex\")", 100},
		    {"FossilsFound(\"steg\")", 0},
		    {"IsCurrentSequence(\"steg\")", 0},
		    {"IsCurrentResearch(\"Nothing\")", 0},
		    {"GetAllocatedFossilTeams(\"Nowhere\")", 0},
		    {"GetVisitorCount()", 0},
		    {"GetCurrentProfit()", 0},
		    {"GetExperienceRating(\"safari\")", 0},
		    {"GetParkMode(1)", 0},
		    {"GetCleanerCount()", 0},
		    {"RemoveAllMailMessages()", 1},
		    {"AttractionExisits(\"vent\", 0)", 0},
		    {"SetBuildingDamage(\"vent\", 0.5)", 1},
		    {"GetBuildingProximity(none, none)", 1000000},
		    {"CheckArrowProximity(none)", 1000000},
		    {"IsUnitDead(none)", 1},
		    {"FindUnitType(\"shelter\", 0)", 0},
		    {"CloseBuilding(none, true)", 0},
		    {"SelectUnit(\"viscopt\")", 0},
		    {"RemoveBuildingArrow()", 1},
		    {"SetCurrentMiniGameParamList(3)", 1},
		    {"AddMiniGameParam(\"SafariFlag\", 163)", 3},
		    {"SetMiniGameParam(\"SafariFlag\", 229)", 1},
		    {"SetJeepsAvailable(none)", 1},
		    {"SetJeepsRemaining(none)", 1},
		    {"ClearAllMiniGameParams()", 1},
		    {"EndMiniGame()", 1},
		    {"HasMiniGameEnded()", 0},
		    {"IsMiniGameUnitDestroyed()", 0},
		    {"RetrieveMiniGameUnitID()", -1},
		    {"FocusRequirementsMet()", 0},
		    {"NumHatcheriesOperating()", 0},
		    {"NumBeaconsOperating()", 0},
		    {"FindSpecialVisitor()", 0},
		    {"IsUnitBeingRescued(none)", 0},
		    {"IsUnitRescued(none)", 0},
		    {"IsJeepAtDepot(none)", 0},
		    {"IsJeepDestroyed(none)", 1},
		    {"IsCurrentTarget(\"trex\", 22500.0)", 0},
		    {"HasSafariJeepReturned()", 0},
		    {"SetAllSafariDepotsAutoSpawn()", 1},
		    {"ResetDeadJeeps()", 1},
		    {"FadeOutAndRespawnJeep()", 0},
		    {"UnlockMission(\"SiteB\")", 1},
		    {"IsCurrentGameState(\"ATacMapState\")", 0},
		    {"NotCurrentGameState(\"ATacMapState\")", 1},
		    {"ObjectivesClosed()", 1},
		    {"SetFeatureAllowed(\"Lab\")", 1},
		    {"GetIngenCEO()", 1},
		};
		std::string script = ".info \"objectives\" 1\n.var none\n.var result\n";
		int state = 0;
		for (const Call& call : CALLS)
		{
			script += "state S" + std::to_string(state) + "\n{\n none = 999\n result = " + call.text;
			++state;
			script += "\n transition { goto S" + std::to_string(state) + " }\n}\n";
		}
		script += "final state S" + std::to_string(state) + "\n{\n}\n";
		REQUIRE(Start(script));
		for (const Call& call : CALLS)
		{
			INFO(call.text);
			Update();
			CHECK(GetVariable(1) == call.result);
		}
		CHECK(missions.IsMissionOpen(SITE_B));
	}

	TEST_CASE_FIXTURE(MissionFixture, "waits for its timers")
	{
		REQUIRE(Start("state One\n{\n action StartTimer(2, 0.05)\n transition { goto Two }\n}\n"
		              "state Two\n{\n transition HasTimerElapsed(2) { goto Last }\n}\n"
		              "final state Last\n{\n}\n"));
		Update();
		Update();
		CHECK(GetState() == "Two");
		for (int i = 0; i < 1000 && GetState() == "Two"; ++i)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
			kernel->Update();
			Update();
		}
		CHECK(GetState() == "Last");
	}

	TEST_CASE_FIXTURE(MissionFixture, "refuses a wrong script")
	{
		CHECK_FALSE(Start("state One\n{\n action NoSuchFunction()\n}\nfinal state Last\n{\n}\n"));
		CHECK_FALSE(Start("state One\n{\n transition { goto Nowhere }\n}\nfinal state Last\n{\n}\n"));
		CHECK_FALSE(Start("state One\n{\n count = 1\n}\nfinal state Last\n{\n}\n"));
	}

	TEST_CASE_FIXTURE(MissionFixture, "goes on from a saved game")
	{
		const std::string script = ".info \"objectives\" 3\n.var count\n"
		                           "state One\n{\n count = 8\n transition { goto Two }\n}\n"
		                           "state Two\n{\n action SetObjectiveStatus(3, true)\n}\nfinal state Last\n{\n}\n";
		REQUIRE(Start(script));
		Update();
		Update();
		const std::string text =
		    jpog::test::SaveText(folder, [&](ASaveData& data) { CHECK(missions.Serialise(data)); });
		CHECK(text.find("Two") != std::string::npos);

		missions.EndCurrentMission();
		missions.Flush();
		CHECK(missions.GetObjectiveCount() == 0);
		jpog::test::LoadText(folder, [&](ASaveData& data) { CHECK(missions.Deserialise(data)); });
		CHECK(missions.GetMissionIndex() == ACTION_MISSION);
		CHECK(missions.GetObjectiveCount() == 3);
		CHECK(missions.IsObjectiveComplete(2));
		CHECK_FALSE(missions.IsObjectiveComplete(0));
		CHECK(GetState() == "Two");
		CHECK(GetVariable(0) == 8);
	}

	TEST_CASE_FIXTURE(MissionFixture, "reads the original scripts")
	{
		const std::filesystem::path original = std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions";
		if (!std::filesystem::exists(original))
			return;
		int count = 0;
		int endings = 0;
		for (const auto& file : std::filesystem::directory_iterator(original))
		{
			if (file.path().extension() != ".mis")
				continue;
			INFO(file.path().filename().string());
			std::filesystem::copy_file(file.path(), folder.Get() / "Data/Missions/First.mis",
			                           std::filesystem::copy_options::overwrite_existing);
			REQUIRE(missions.SetCurrentMission(ACTION_MISSION));
			const AMissionFSM* machine = missions.GetMissionFSM(ACTION_MISSION);
			REQUIRE(machine);
			CHECK(machine->m_oStates.Count() > 1);
			++count;
			endings += machine->m_pFinal != nullptr;
		}
		CHECK(count == 21);
		CHECK(endings == 17); // the others have no final state
	}
}
