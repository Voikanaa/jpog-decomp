#include "game/FeatureLock.h"

#include "game/AFeatureInfo.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"

namespace
{

constexpr const char* FEATURES[] = {
    "Path", "Build", "AResearchDialog", "AFossilHuntDialog", "AFossilMarketDialog", "ADNAInventoryDialog", "Mail",
};

} // namespace

void jpog::FeatureLock::Lock()
{
	for (int i = 0; i < FEATURE_COUNT; ++i)
	{
		const Toshi::TPCString name = Toshi::TSystem::GetCStringPool()->Get(FEATURES[i]);
		m_abWereAllowed[i] = GetFeatureInfo().IsFeatureAllowed(name);
		GetFeatureInfo().SetFeatureAllowed(name, false);
	}
}

void jpog::FeatureLock::Unlock()
{
	for (int i = 0; i < FEATURE_COUNT; ++i)
		GetFeatureInfo().SetFeatureAllowed(Toshi::TSystem::GetCStringPool()->Get(FEATURES[i]), m_abWereAllowed[i]);
}
