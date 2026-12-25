#pragma once

#include "common/abi.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TVector2.h"

#include <vector>

class ASafariNetwork;
class AUnitComponent;
class AUnitProxy;

// The ways of all safaris (SimJP.exe) and the gates where they go through fences.
class ASafariNetworkManager : public Toshi::TObject
{
public:
	ASafariNetworkManager();
	ASafariNetworkManager(const ASafariNetworkManager&) = delete;
	ASafariNetworkManager& operator=(const ASafariNetworkManager&) = delete;
	~ASafariNetworkManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Create(); // nothing

	ASafariNetwork* CreateNetwork(); // the manager owns it
	void RemoveNetwork(ASafariNetwork* network);
	ASafariNetwork* GetNetworkFromPosition(unsigned int x, unsigned int z, bool); // that with a point there, or null
	void RefreshTerrainFlags();                                                   // the cells that the ways take
	void RemoveRoadDecal(unsigned int x, unsigned int z);

	// `direction` is that of the way through the fence.
	bool CanPlaceGate(unsigned int x, unsigned int z, Toshi::TVector2 direction);
	Toshi::TVector2 PlaceGate(unsigned int x, unsigned int z); // instead of the fence there; gives its place
	bool CanDemolishGate(const Toshi::TVector2& position);     // not while a safari uses it
	void RemoveOwnersReferencedGates(ASafariNetwork* owner);
	void RemoveReferencedGate(const Toshi::TVector2& position, ASafariNetwork*); // whoever owns it

	// The AVisSafariComponents of the buildings.
	void AddSafariComponentReference(AUnitComponent* component);
	void RemoveSafariComponentReference(AUnitComponent* component);
	void SwitchUserControlledState(AUnitComponent* component);    // off for all others
	Toshi::TManagedPtr<AUnitProxy> GetFirstAvailableSafariJeep(); // of the first building; null without one

private:
	struct OwnedGate
	{
		Toshi::TVector2 oPosition;
		ASafariNetwork* pOwner;
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool IsOccupiedByMultipleNetworks(unsigned int x, unsigned int z);
	void ReferenceGate(const Toshi::TVector2& position, ASafariNetwork* owner);
	ASafariNetwork* FindGateOwner(const Toshi::TVector2& position); // or null

	std::vector<ASafariNetwork*> m_apNetworks;
	std::vector<AUnitComponent*> m_apComponents;
	std::vector<OwnedGate> m_aGates;
};
