#include "game/AInteriorNetworkNames.h"

#include "toshi/kernel/TSystem.h"

namespace
{

constexpr const char* NAMES[AInteriorNetworkNames::NETWORK_TYPE_COUNT] = {"none", "vis",  "sp", "ex",
                                                                          "cln",  "dino", "aux"};

} // namespace

AInteriorNetworkNames::NetworkTypes jpog::FindNetworkType(const char* name)
{
	for (int i = 1; i < AInteriorNetworkNames::NETWORK_TYPE_COUNT; ++i)
	{
		if (Toshi::TSystem::StringCompareNoCase(name, NAMES[i], -1) == 0)
			return static_cast<AInteriorNetworkNames::NetworkTypes>(i);
	}
	return AInteriorNetworkNames::NETWORK_NONE;
}

const char* jpog::GetNetworkTypeName(AInteriorNetworkNames::NetworkTypes type)
{
	return NAMES[type];
}
