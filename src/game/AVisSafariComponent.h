#pragma once

#include "game/AEnclosureAnalyser.h"
#include "game/AVisRideComponent.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

class ASafariNetwork;
class ASafariSteer;
class AUnitVehicle;

// A building where safaris start (SimJP.exe). Its car takes the visitors along the way that the player has built.
class AVisSafariComponent : public AVisRideComponent
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum SafariState : int // our names
	{
		SAFARI_AT_DEPOT,
		SAFARI_DOOR_OPENS,
		SAFARI_STARTS,
		SAFARI_DRIVES,
		SAFARI_IS_BACK,
		SAFARI_ENDS,
		SAFARI_DESTROYED
	};

	AVisSafariComponent();
	~AVisSafariComponent() override;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	void OnPostCreate() override;
	bool IsPathAllowed(const AUnit& unit, int path) override;
	void UnitEnteredPath(AUnit& unit, int path) override;
	void AffectTemptation(AVisitorTemptation& temptation) override;
	AAccessorTable* GetAccessorTable() override;
	bool HasPostCreatedGameState() override;
	void RunPostCreatedGameState() override; // the player builds the way
	void Imp_UpdateControl(float time) override;
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override;
	float GetServiceQuality() const override;
	const AHQualities* GetDinoHabitatQualities() const override;
	AEnclosureAnalyser* GetEnclosureAnalyser() override;
	Toshi::TManagedPtr<AUnitProxy>& GetRideUnit() override;
	Toshi::TLString GetUnitName() override;
	void CanJumpToUnit(bool& canDecrease, bool& canIncrease) override;
	void JumpToUnit(const PPropertyValue& value) override;
	virtual Toshi::TManagedPtr<AUnitProxy> GetSafariJeep();

	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	SafariState GetState() const;
	Toshi::TVector2 GetSafariStart(); // both are at the depot
	Toshi::TVector2 GetSafariEnd();
	void SetGarageDoorState(bool isOpen);
	const bool& IsGarageDoorOpen();
	void SetInitialJeepOrientation();
	void SpawnDeadJeepInFrontOfDepot(float angle);    // a new car; the angle to the building's front
	void SwitchOffUserControlledState();              // the player no longer drives its car
	void GarageHelp_EnableEntryArrow(bool isEnabled); // nothing

	// For the accessors.
	void CanCreatePath(bool& canDecrease, bool& canIncrease);
	void CreatePath(const PPropertyValue& value);
	void CanDeletePath(bool& canDecrease, bool& canIncrease);
	void DeletePath(const PPropertyValue& value);
	void CanPurchaseJeep(bool& canDecrease, bool& canIncrease);
	void PurchaseJeep(const PPropertyValue& value); // asks first
	void CanChangeUserControlledState(bool& canDecrease, bool& canIncrease);
	void GetUserControlledState(PPropertyValue& value);
	void ModifyUserControlledState(const PPropertyValue& value);
	void GetExperienceScore(PPropertyValue& value);
	void GetEnvironmentExperience(PPropertyValue& value);
	void GetViolentExperience(PPropertyValue& value);
	void GetNonviolentExperience(PPropertyValue& value);
	void SetUpgradeUmbrellas(const PPropertyValue& value); // it also drives in heavy rain
	void CanModifyPrice(bool& canDecrease, bool& canIncrease);

protected:
	bool AttachVisitorsToRide() override;
	void AttachRescuedVisitorToRide(AVisibleUnit* unit) override;

	static AAccessorTable sm_oAccessorTable;

private:
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	bool CommenceRide() override;
	bool IsRideComplete() override;
	bool DetachVisitorsFromRide() override;
	bool UpdateVisitorsOnRide(float time) override;
	void PurchaseNewUnit() override;
	bool CanRideBeOpen() override;
	void UpdateBuildingStatus() override;

	float GetDinoQuality(AQualities::QualityTypes type) const; // at most 1
	void InitialiaseJeep();                                    // makes one if there is none
	void SpawnJeep();
	void CheckJeepState(float time);
	bool IsPreventedByWeather();
	AUnitVehicle* GetJeep();
	bool NetworkComplete();       // false
	void InitialiseRoadNetwork(); // nothing

	// Our names.
	ASafariSteer& GetJeepSteer();
	bool IsWayComplete();
	Toshi::TVector3 GetFacing() const; // of the building
	void ForgetFarStrandedVisitors();

	static const float DEFAULT_VIEWING_RADIUS;
	static const float sm_fGarageDoorOpenTime;

	ASafariNetwork* m_pNetwork = nullptr; // the manager owns it
	SafariState m_eState = SAFARI_AT_DEPOT;
	Toshi::TManagedPtr<AUnitProxy> m_pJeep;
	bool m_bOwnsJeep = false;
	bool m_bRideComplete = false;
	bool m_bLoadingVisitors = false; // only saved, as the one before
	bool m_bUserControlled = false;  // the player drives
	bool m_bDoorOpen = false;        // the original leaves it unset
	float m_fStateTime = 0.0f;
	int m_iDoorAnimation = 0; // -1 for none
	AEnclosureAnalyser m_oAnalyser;
	float m_fDriveTime = 0.0f;
	float m_fDestroyedTime = 0.0f; // the original leaves it unset
	int m_iIsBurnt = 0;            // and nobody is stranded
	Toshi::TObject* m_pUnused = nullptr;
	Toshi::TVector3 m_vRestPoint{0.0f, 0.0f, 0.0f}; // in the garage; the original leaves both unset
	Toshi::TVector2 m_vConnection{0.0f, 0.0f};      // where the way starts and ends
	bool m_bHasUmbrellas = false;
};

JPOG_ASSERT_SIZE(AVisSafariComponent, 0x16C);
