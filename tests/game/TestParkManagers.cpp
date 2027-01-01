#include "game/TestParkManagers.h"

#include "game/APhotoAlbum.h"
#include "game/ASteer.h"
#include "game/AUnit.h"
#include "game/AVisRideComponent.h"
#include "game/TestVisitors.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"

#include <doctest/doctest.h>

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
