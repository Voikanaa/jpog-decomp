// The park for jpog_tests: the tests give it its managers (ParkManagerAccess). ParkManagerTests.cpp has the real one.
#include "game/AParkManager.h"
#include "game/TestParkManagers.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TTask;

JPOG_DEFINE_CLASS_WITH_VERSION(AParkManager, TTask, 0x10006)

AParkManager::AParkManager()
    : m_bIsDrawCollisionBoxesEnabled(false), m_bIsTimeCritical(false), m_fGameTimeScale(1.0f),
      m_fBuildingFlattenHeight(0.0f), m_iPauseCount(0), m_eParkState(PARK_CLOSED), m_aStaffLists(10, 0),
      m_pFloatHudElement(nullptr), m_iSirenChannel(-1), m_bPlayedOpenMovie(false), m_bIsNewGame(false),
      m_bJustOpened(false), m_bSaveAsMission(false), m_bRecievedVisitorFatalityWarning(false), m_oParkStateEvent(this)
{
}

AParkManager::~AParkManager() = default;

ARangerControllerList* AParkManager::GetRangerControllerList()
{
	return &jpog::test::g_oRangers;
}

ACleanerControllerList* AParkManager::GetCleanerControllerList()
{
	return &jpog::test::g_oCleaners;
}

AActualStaffControllerList* AParkManager::GetStaffControllerList(int index)
{
	AActualStaffControllerList* const lists[] = {&jpog::test::g_oCleaners, &jpog::test::g_oRangers,
	                                             &jpog::test::g_oVets};
	return lists[index];
}

void AParkManager::FillAccessorCollection(AAccessorCollection& collection)
{
	if (jpog::test::g_fillParkAccessors)
		jpog::test::g_fillParkAccessors(collection);
}

void AParkManager::Pause(bool isSet)
{
	jpog::test::g_iPauses += isSet ? 1 : -1;
}

void AParkManager::TriggerTornadoPopup()
{
	jpog::test::g_aEvents.push_back(jpog::test::EVENT_TORNADO_POPUP);
}

bool AParkManager::OnCreate()
{
	return true;
}

bool AParkManager::OnUpdate(float)
{
	return true;
}

void AParkManager::OnActivate()
{
}

void AParkManager::OnDeactivate()
{
}

void AParkManager::OnDestroy()
{
}

void AParkManager::ResetFossilHunt()
{
}

void AParkManager::ResetResearchManager()
{
}

void AParkManager::TriggerDinoRampagePopup()
{
}

void AParkManager::TriggerFenceBreakPopup()
{
}

bool AParkManager::Serialise(ASaveData&)
{
	return true;
}

bool AParkManager::Deserialise(ASaveData&)
{
	return true;
}
