#pragma once

#include "game/AParkEntranceComponent.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AUnitHelicopter;

// The entrance of the park: a helicopter brings the visitors (SimJP.exe).
class AHelipadEntranceComponent : public AParkEntranceComponent
{
public:
	AHelipadEntranceComponent();
	AHelipadEntranceComponent(const AHelipadEntranceComponent&) = delete;
	AHelipadEntranceComponent& operator=(const AHelipadEntranceComponent&) = delete;
	~AHelipadEntranceComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void UpdateParkState(AParkManager::ParkState state) override;

protected:
	void StartArrival() override;
	void StartDeparture() override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AUnitHelicopter* GetLastHelicopter(); // null if it has left
	void SetMainDoors(bool isOpen);
	void SetMainDoorsRepeat(bool isOpen); // starts the animation again

	int m_iMainDoorAnimation; // of the building; -1 for none
	Toshi::TManagedPtr<AUnitProxy> m_pLastHelicopter;
};
JPOG_ASSERT_SIZE(AHelipadEntranceComponent, 0x50);
