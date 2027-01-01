#include "game/TestParkManagers.h"

#include "game/APhotoAlbum.h"
#include "game/ASteer.h"
#include "game/AUnit.h"
#include "game/AVisRideComponent.h"
#include "game/TestVisitors.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"

#include <doctest/doctest.h>

AParkManager::AParkManager()
    : m_bIsDrawCollisionBoxesEnabled(false), m_bIsTimeCritical(false), m_fGameTimeScale(1.0f),
      m_fBuildingFlattenHeight(0.0f), m_i30(0), m_eParkState(PARK_CLOSED), m_pFloatHudElement(nullptr),
      m_iSirenChannel(-1), m_bPlayedOpenMovie(false), m_bIsNewGame(false), m_b86(false), m_bSaveAsMission(false),
      m_bRecievedVisitorFatalityWarning(false), m_oParkStateEvent(this)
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

void jpog::FadeInHeadOfficeEvent(int type)
{
	jpog::test::g_aEventDialogs.push_back(type);
}

class AElectricFenceParticles
{
};

AElectricFenceParticles* jpog::CreateElectricFence(const Toshi::TVector3&, int, bool)
{
	++test::g_iElectricFences;
	return new AElectricFenceParticles;
}

void jpog::StopElectricFence(AElectricFenceParticles* particles)
{
	--test::g_iElectricFences;
	delete particles;
}

void jpog::RefreshMinimap(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	jpog::test::g_aRefreshed.push_back({left, top, right, bottom});
}

void AEnvironmentManager::SetGlobalButterflyMag(float magnitude, float)
{
	jpog::test::g_fButterflies = magnitude;
}

void AAmbientSoundManager::SetNewWeather(ESOUNDWEATHER weather, float)
{
	jpog::test::g_iAmbientWeather = weather;
}

void AParkManager::TriggerTornadoPopup()
{
	jpog::test::g_aEvents.push_back(jpog::test::EVENT_TORNADO_POPUP);
}
