// Replaces AMissionController in jpog_tests, where tests choose the objectives and the kind of the current mission.
// mission_tests has the real one.

#include "game/AMission.h"
#include "game/AMissionController.h"
#include "game/AMissionFSM.h"
#include "game/TestParkManagers.h"
#include "game/TestParkState.h"
#include "game/UnitLink.h"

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

bool AMissionController::HasFlag(int, MissionFlag flag) const
{
	return flag == MISSION_SITE_B && jpog::test::g_bMissionSiteB;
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
