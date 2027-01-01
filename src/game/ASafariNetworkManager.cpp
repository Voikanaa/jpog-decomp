#include "game/ASafariNetworkManager.h"

#include "game/ABuildingAnimationSystem.h"
#include "game/AParkManager.h"
#include "game/ASafariNetwork.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitProxy.h"
#include "game/AVisSafariComponent.h"
#include "game/AWallManager.h"
#include "game/AWallUnitNode.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TManagedPtr;
using Toshi::TObject;
using Toshi::TVector2;

JPOG_DEFINE_CLASS(ASafariNetworkManager, TObject)

namespace
{

TVector2 ToPosition(unsigned int x, unsigned int z)
{
	return TVector2(static_cast<float>(x), static_cast<float>(z));
}

} // namespace

ASafariNetworkManager::ASafariNetworkManager() = default;

ASafariNetworkManager::~ASafariNetworkManager()
{
	m_aGates.clear();
	while (!m_apNetworks.empty())
	{
		ASafariNetwork* network = m_apNetworks.front();
		m_apNetworks.erase(m_apNetworks.begin());
		delete network;
	}
}

bool ASafariNetworkManager::Create()
{
	return true;
}

ASafariNetwork* ASafariNetworkManager::CreateNetwork()
{
	auto* network = static_cast<ASafariNetwork*>(ASafariNetwork::m_sClass.CreateObject());
	m_apNetworks.push_back(network);
	return network;
}

// Quirk `safari-network-cells`: the original doesn't refresh the terrain after it has found the network, so cells that
// others share become free.
void ASafariNetworkManager::RemoveNetwork(ASafariNetwork* network)
{
	const auto found = std::find(m_apNetworks.begin(), m_apNetworks.end(), network);
	if (found == m_apNetworks.end())
	{
		RefreshTerrainFlags();
		return;
	}
	m_apNetworks.erase(found);
	delete network;
}

ASafariNetwork* ASafariNetworkManager::GetNetworkFromPosition(unsigned int x, unsigned int z, bool flag)
{
	for (ASafariNetwork* network : m_apNetworks)
		if (network->GetRoadPoint(ToPosition(x, z), flag))
			return network;
	return nullptr;
}

void ASafariNetworkManager::RefreshTerrainFlags()
{
	for (ASafariNetwork* network : m_apNetworks)
		network->RefreshTerrainFlags();
}

void ASafariNetworkManager::RemoveRoadDecal(unsigned int x, unsigned int z)
{
	for (ASafariNetwork* network : m_apNetworks)
		network->RemoveRoadDecal(x, z);
}

bool ASafariNetworkManager::IsOccupiedByMultipleNetworks(unsigned int x, unsigned int z)
{
	return std::count_if(m_apNetworks.begin(), m_apNetworks.end(), [&](ASafariNetwork* network)
	                     { return network->GetRoadPoint(ToPosition(x, z), false) != nullptr; }) > 1;
}

// Gates

bool ASafariNetworkManager::CanPlaceGate(unsigned int x, unsigned int z, TVector2 direction)
{
	if (!AParkManager::GetTerrain()->IsSafariPoint(x, z) || IsOccupiedByMultipleNetworks(x, z))
		return false;
	ASafariNetwork* network = GetNetworkFromPosition(x, z, false);
	return network && network->CanPlaceGate(x, z, direction);
}

TVector2 ASafariNetworkManager::PlaceGate(unsigned int x, unsigned int z)
{
	AWallManager& walls = *AParkManager::GetWallManager();
	const int wallX = static_cast<int>(x);
	const int wallZ = static_cast<int>(z);
	AWallUnitNode* wall = walls.GetWall(wallX, wallZ, WALLDIR_POSZ, true);
	if (!walls.GetAddonAtPos(wallX, wallZ))
	{
		wall = walls.ChangeWallIntoAddon(wall, AWallManager::WALLADDON_GATE, false, nullptr);
		AParkManager::GetBuildingAnimSys()->AddBuilding(wall->GetAddonUnit(),
		                                                ABuildingAnimationSystem::BUILDINGANIM_PLACED);
	}
	const TVector2 place(wall->GetPosition().x, wall->GetPosition().z);
	ASafariNetwork* network = GetNetworkFromPosition(x, z, true);
	network->ModifyNetworkToFitGate(ToPosition(x, z), place, wall->GetAddonUnit());
	ReferenceGate(place, network);
	return place;
}

bool ASafariNetworkManager::CanDemolishGate(const TVector2& position)
{
	return !FindGateOwner(position);
}

void ASafariNetworkManager::ReferenceGate(const TVector2& position, ASafariNetwork* owner)
{
	m_aGates.push_back({position, owner});
}

ASafariNetwork* ASafariNetworkManager::FindGateOwner(const TVector2& position)
{
	for (const OwnedGate& gate : m_aGates)
		if (gate.oPosition.IsEqual(position))
			return gate.pOwner;
	return nullptr;
}

void ASafariNetworkManager::RemoveOwnersReferencedGates(ASafariNetwork* owner)
{
	std::erase_if(m_aGates, [owner](const OwnedGate& gate) { return gate.pOwner == owner; });
}

void ASafariNetworkManager::RemoveReferencedGate(const TVector2& position, ASafariNetwork*)
{
	const auto found = std::find_if(m_aGates.begin(), m_aGates.end(),
	                                [&](const OwnedGate& gate) { return gate.oPosition.IsEqual(position); });
	if (found != m_aGates.end())
		m_aGates.erase(found);
}

// Buildings

void ASafariNetworkManager::AddSafariComponentReference(AUnitComponent* component)
{
	m_apComponents.push_back(component);
}

void ASafariNetworkManager::RemoveSafariComponentReference(AUnitComponent* component)
{
	const auto found = std::find(m_apComponents.begin(), m_apComponents.end(), component);
	if (found != m_apComponents.end())
		m_apComponents.erase(found);
}

void ASafariNetworkManager::SwitchUserControlledState(AUnitComponent* component)
{
	for (AUnitComponent* other : m_apComponents)
		if (other != component)
			static_cast<AVisSafariComponent*>(other)->SwitchOffUserControlledState();
}

TManagedPtr<AUnitProxy> ASafariNetworkManager::GetFirstAvailableSafariJeep()
{
	if (m_apComponents.empty())
		return TManagedPtr<AUnitProxy>();
	return static_cast<AVisSafariComponent*>(m_apComponents.front())->GetSafariJeep();
}
