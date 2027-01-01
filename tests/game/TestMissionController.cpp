// Replaces AMissionController in jpog_tests, where tests choose the objectives and the kind of the current mission.
// mission_tests has the real one.

#include "game/AMission.h"
#include "game/AMissionController.h"
#include "game/AMissionFSM.h"
#include "game/TestParkManagers.h"
#include "game/TestParkState.h"
#include "game/UnitLink.h"

#include <string>

using jpog::test::g_aMissions;

namespace
{

bool IsMission(int mission)
{
	return mission >= 0 && mission < static_cast<int>(g_aMissions.size());
}

bool HasFlag(int mission, AMissionController::MissionFlag flag)
{
	return IsMission(mission) && (g_aMissions[mission].flags & flag) != 0;
}

Toshi::TLString MakeText(const std::string& text)
{
	return Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(text.c_str()));
}

} // namespace

int AMissionController::GetNumMissions() const
{
	return static_cast<int>(g_aMissions.size());
}

const Toshi::TLString& AMissionController::GetMissionName(int mission) const
{
	static Toshi::TLString name;
	name = MakeText(g_aMissions[mission].name);
	return name;
}

const Toshi::TLString& AMissionController::GetMissionDescription(int mission) const
{
	static Toshi::TLString description;
	description = MakeText("About " + g_aMissions[mission].name);
	return description;
}

Toshi::TCString AMissionController::GetMissionPreviewName(int mission) const
{
	return g_aMissions[mission].preview.c_str();
}

int AMissionController::FindMissionForName(const Toshi::TLString& name)
{
	for (int i = 0; i < GetNumMissions(); ++i)
	{
		if (GetMissionName(i) == name)
			return i;
	}
	return -1;
}

void AMissionController::OpenAllMissions()
{
}

bool AMissionController::EndCurrentMission()
{
	jpog::test::g_bMissionRunning = false;
	return true;
}

int AMissionController::GetObjectiveCount() const
{
	return static_cast<int>(jpog::test::g_aObjectives.size());
}

bool AMissionController::IsObjectiveComplete(int objective) const
{
	return jpog::test::g_aObjectives[objective].isComplete;
}

Toshi::TLString AMissionController::GetObjectiveName(int objective)
{
	return Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(jpog::test::g_aObjectives[objective].name));
}

bool AMissionController::IsWorldBuilderGame()
{
	return true;
}

bool AMissionController::IsFossilGroundUnlocked(const Toshi::TPCString& ground)
{
	return ground.GetCString() == jpog::test::g_sUnlockedGround.c_str();
}

bool AMissionController::SetCurrentMission(int mission)
{
	jpog::test::g_iChosenMission = mission;
	return true;
}

int AMissionController::FindMissionForFilename(const Toshi::TCString&)
{
	return -1;
}

bool AMissionController::IsMissionSiteB(int mission) const
{
	return jpog::test::g_bMissionSiteB || HasFlag(mission, MISSION_SITE_B);
}

bool AMissionController::IsMissionEnabled(int mission) const
{
	return HasFlag(mission, MISSION_ENABLED);
}

bool AMissionController::IsMissionOpen(int mission) const
{
	return HasFlag(mission, MISSION_OPEN);
}

bool AMissionController::IsMissionTutorial(int mission) const
{
	return HasFlag(mission, MISSION_TUTORIAL);
}

bool AMissionController::IsMissionAction(int mission) const
{
	return HasFlag(mission, MISSION_ACTION);
}

bool AMissionController::IsMissionComplete(int mission) const
{
	return HasFlag(mission, MISSION_COMPLETE);
}

bool AMissionController::IsMissionMuster(int mission) const
{
	return HasFlag(mission, MISSION_MUSTER);
}

bool AMissionController::IsMissionSafari(int mission) const
{
	return HasFlag(mission, MISSION_SAFARI);
}

bool AMissionController::IsMissionAttack(int mission) const
{
	return HasFlag(mission, MISSION_ATTACK);
}

bool AMissionController::IsMissionRescue(int mission) const
{
	return HasFlag(mission, MISSION_RESCUE);
}

bool AMissionController::IsMissionRunning()
{
	return m_iCurrentMission != 0;
}

bool AMissionController::IsPaused()
{
	return false;
}

Toshi::TClass AMissionController::m_sClass("AMissionController", &Toshi::TTask::m_sClass, nullptr, nullptr, nullptr,
                                           nullptr, 0x10000);
AMissionController* AMissionController::s_pInstance = nullptr;
int AMissionController::s_iPauseCount = 0;

AMissionController::AMissionController() = default;
AMissionController::~AMissionController() = default;

Toshi::TClass& AMissionController::GetClass() const
{
	return m_sClass;
}

bool AMissionController::OnCreate()
{
	return true;
}

bool AMissionController::OnUpdate(float)
{
	return true;
}

void AMissionController::OnActivate()
{
}

void AMissionController::OnDeactivate()
{
}

void AMissionController::OnDestroy()
{
}

bool AMissionController::IsSerialiseable()
{
	return true;
}

bool AMissionController::Serialise(ASaveData&)
{
	return true;
}

bool AMissionController::Deserialise(ASaveData&)
{
	return true;
}

bool AMissionController::StartCurrentMission(bool)
{
	return true;
}

void AMissionController::ClearFossilGrounds()
{
}
