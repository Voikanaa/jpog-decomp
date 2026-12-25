#pragma once

// The kinds of paths inside buildings (SimJP.exe).
class AInteriorNetworkNames
{
public:
	enum NetworkTypes : int // our names, after those in the .ini files
	{
		NETWORK_NONE,
		NETWORK_VISITORS,
		NETWORK_SPECIAL,
		NETWORK_EXIT,
		NETWORK_CLEANERS,
		NETWORK_DINOSAURS,
		NETWORK_AUXILIARY,
		NETWORK_TYPE_COUNT
	};
};

namespace jpog
{

AInteriorNetworkNames::NetworkTypes FindNetworkType(const char* name); // NETWORK_NONE if there is none
const char* GetNetworkTypeName(AInteriorNetworkNames::NetworkTypes type);

} // namespace jpog
