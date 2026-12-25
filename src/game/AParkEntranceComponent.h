#pragma once

#include "game/AParkManager.h"
#include "game/AVisComponent.h"
#include "toshi/kernel/containers/TNodeList.h"

// Where visitors come to the park, one after the other (SimJP.exe). The subclass brings them, such as by helicopter:
// it calls HaveArrival when they are there, and HaveDeparted when the next ones can come.
class AParkEntranceComponent : public AVisComponent, public Toshi::TNodeList<AParkEntranceComponent>::TNode
{
public:
	AParkEntranceComponent();
	AParkEntranceComponent(const AParkEntranceComponent&) = delete;
	AParkEntranceComponent& operator=(const AParkEntranceComponent&) = delete;
	~AParkEntranceComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void AffectTemptation(AVisitorTemptation& temptation) override;
	AAccessorTable* GetAccessorTable() override;
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override;
	int GetBaseExpectedFee() const override;

	virtual void UpdateParkState(AParkManager::ParkState state);

	void InitiateArrival(unsigned int visitors, unsigned int entryFee);
	void HaveArrival();
	void HaveDeparted();
	bool IsArrivalInProgress() const;
	bool IsArrivalBlocked() const; // nobody could leave the building
	bool FreeForArrival() const;

	// For the accessors.
	void GetParkNextArrival(PPropertyValue& value); // a text
	void SetUpgradeATM(const PPropertyValue& value);
	void SetUpgradeUmbrellas(const PPropertyValue& value);

protected:
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	void Imp_UpdateControl(float time) override;

	virtual void StartArrival() = 0;
	virtual void SetVisitorInPark(AVisitorInterface* visitor);
	virtual void StartDeparture() = 0; // all visitors have left it

	void CancelArrival();

	static AAccessorTable sm_oAccessorTable;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void ArrivalEvent(); // one visitor
	void SetTimerToArrival(float delay);

	float m_fFirstDelay; // before the first visitor, and before each of the others
	float m_fNextDelay;
	float m_fArrivalTime; // of the next visitor, in the park's time
	bool m_bHasUmbrellas;
	bool m_bHasATM;
	int m_iNumArriving; // visitors to come; -1 without an arrival
	unsigned int m_uiEntryFee;
};
JPOG_ASSERT_SIZE(AParkEntranceComponent, 0x48);
