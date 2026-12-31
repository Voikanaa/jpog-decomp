#pragma once

#include "game/AMessagePopupState.h"
#include "game/AVisComponent.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TArray.h"

class AVisibleUnit;

// A building with a ride: safaris and balloons (SimJP.exe). Visitors queue, wait inside for the others, and all go at
// once with the ride's unit.
class AVisRideComponent : public AVisComponent
{
public:
	AVisRideComponent();
	~AVisRideComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	int GetPathCodeForName(const Toshi::TPCString& name) override;
	bool IsPathAllowed(const AUnit& unit, int path) override;
	void UnitEnteredPath(AUnit& unit, int path) override;
	void UnitExitedPath(AUnit& unit, int path) override;
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override;

	virtual Toshi::TManagedPtr<AUnitProxy>& GetRideUnit() = 0; // such as the car
	virtual Toshi::TLString GetUnitName() = 0;

	void ResetRide(); // without visitors
	void RescueUnit(AVisibleUnit* unit);
	bool IsUnitRescued(AVisibleUnit* unit); // sits in the car after its own ride broke down
	void ViewPhotos(const PPropertyValue& value);
	void CanViewPhotos(bool& canDecrease, bool& canIncrease);
	int GetMaxVisitorsOnRideCount();
	int GetVisitorsStrandedCount();
	int GetTotalVisitorsInRideCount(); // with the rescued ones
	int GetRescuedUnitCount();
	int GetVisitorsInRideCount();
	bool StartRideWithoutVisitors();
	void SetStartRideWithoutVisitors(bool isSet);

protected:
	enum RideState : int // our names
	{
		RIDE_CLOSED,
		RIDE_BOARDING,
		RIDE_STARTING,
		RIDE_RUNNING,
		RIDE_ENDING,
		RIDE_LEAVING // the visitors go
	};
	enum Path : int // our names; see GetPathCodeForName
	{
		PATH_QUEUE,
		PATH_ENTER,
		PATH_LEAVE,
		PATH_LEAVE_QUEUE
	};
	enum Status : int // our names; what the building's dialog says
	{
		STATUS_NONE,
		STATUS_READY,
		STATUS_ON_RIDE,
		STATUS_QUEUE_FULL,
		STATUS_WEATHER,
		STATUS_NO_PATH,
		STATUS_NO_UNIT,
		STATUS_CLOSED,
		STATUS_DAMAGED,
		STATUS_COUNT
	};
	using Units = Toshi::TArray<Toshi::TManagedPtr<AUnitProxy>>; // our name

	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	void Imp_UpdateControl(float time) override;

	virtual void GetGUIBuildingStatus(PPropertyValue& value);
	virtual void CanModifyBuildingStatus(bool& canDecrease, bool& canIncrease);
	virtual void ModifyBuildingStatus(const PPropertyValue& value); // opens or closes it
	virtual void GetLastDinoEvent(PPropertyValue& value);
	virtual bool CommenceRide() = 0;
	virtual bool IsRideComplete() = 0;
	virtual bool DetachVisitorsFromRide() = 0;
	virtual bool UpdateVisitorsOnRide(float time) = 0;
	virtual bool AttachVisitorsToRide() = 0;
	virtual void AttachRescuedVisitorToRide(AVisibleUnit* unit) = 0;
	virtual void PurchaseNewUnit() = 0;
	virtual bool CanRideBeOpen() = 0;
	virtual bool CanBuildingBeOpen();
	virtual bool IsRideFull();
	virtual bool IsQueueFull();
	virtual void UpdateBuildingStatus();
	virtual bool PreRideComplete();  // whether it can start
	virtual bool PostRideComplete(); // whether the visitors can leave
	virtual void CanJumpToUnit(bool& canDecrease, bool& canIncrease) = 0;
	virtual void JumpToUnit(const PPropertyValue& value) = 0;

	int GetRideState();
	int GetVisitorsInQueCount() const;
	bool IsRideExitLocked();
	bool IsRideEntryLocked();
	void SetRideExitLocked(bool isLocked);
	void SetRideEntryLocked(bool isLocked);

	// Puts all visitors on the ground around a unit; they are stranded then. The last parameter isn't used.
	void EjectVisitorsFromUnit(AUnit* unit, float distance, bool);
	void DeleteAllContainedVisitors(); // they leave the park
	void RemoveContainedVisitors();    // only from the list
	void AddVisitor(AUnit& unit);
	void RemoveVisitor(AUnit& unit);       // who also pays
	int FindUserInList(const AUnit& unit); // -1 if it isn't there
	void AddStrandedVisitor(AUnit& unit);
	void RemoveStrandedVisitor(const int& index);
	AUnit* GetStrandedVisitorsForIndex(const int& index); // always null
	void RemoveRescuedUnits();                            // they leave the park
	void CloseRideStrandVisitors();
	void JumpTo(AUnit* unit); // selects it
	void ConfirmUnitPurchase(const Toshi::TLString& question);

	static AAccessorTable sm_oAccessorTable;
	static const int* const sm_aStatusLabels; // the texts

	int m_iMinVisitors = 1; // our names; to start without a full car
	float m_fRideTime = 0.0f;
	float m_fMinWait = 0.0f; // before it starts, even when full. Balloons and saved games set it
	float m_fTimeSinceArrival = 0.0f;
	Units m_oVisitors{10, 0}; // on the ride
	Units m_oStranded{10, 0};
	Units m_oRescued{10, 0};
	int m_iMaxVisitorsOnRide = 3;
	int m_iMaxVisitorsInQueue = 5;
	Status m_eStatus = STATUS_READY;
	int m_iVisitorsInQueue = 0;
	RideState m_eRideState = RIDE_CLOSED;
	bool m_bExitLocked = false;
	bool m_bEntryLocked = true;
	int m_iUnused = 0;
	bool m_bClosed = false;        // only saved
	bool m_bCanLeaveQueue = false; // there is a path for it
	bool m_bStartsWithoutVisitors = false;
	Toshi::TListener<AVisRideComponent, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oPurchaseListener;

private:
	static bool TSTDCALL OnPurchaseMessage(AVisRideComponent* component, AMessagePopupState* state,
	                                       AMessagePopupState::ResponseEvent* event);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static float m_fRideWaitTime; // seconds without a new visitor, then it starts
};

JPOG_ASSERT_SIZE(AVisRideComponent, 0x98);
