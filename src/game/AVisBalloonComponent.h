#pragma once

#include "game/AEnclosureAnalyser.h"
#include "game/AVisRideComponent.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TNodeList.h"

class ABalloonSteer;
class AUnitStaff;

// A building where balloon rides start (SimJP.exe). The balloon flies over the waypoints that the player has placed.
class AVisBalloonComponent : public AVisRideComponent
{
	JPOG_DECLARE_GAME_CLASS()

public:
	using Waypoints = Toshi::TNodeList<Toshi::TNodeWrapper<AUnit>>; // our name

	AVisBalloonComponent();
	~AVisBalloonComponent() override;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	void OnPostCreate() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	void AffectTemptation(AVisitorTemptation& temptation) override;
	AAccessorTable* GetAccessorTable() override;
	bool HasPostCreatedGameState() override;
	void RunPostCreatedGameState() override;  // the player places the waypoints
	void DebugCreateAllSlaveUnits() override; // as many waypoints as possible
	void Imp_UpdateControl(float time) override;
	Toshi::TManagedPtr<AUnitProxy>& GetRideUnit() override;
	Toshi::TLString GetUnitName() override;

	bool StartCrash(bool withLightning); // false if it can't crash now
	void SetTimeUntilCrash(float time);
	void SetPathComplete();

protected:
	bool AttachVisitorsToRide() override;
	void AttachRescuedVisitorToRide(AVisibleUnit* unit) override; // nothing
	bool CanRideBeOpen() override;
	void UpdateBuildingStatus() override;

	static AAccessorTable sm_oAccessorTable;

private:
	enum BalloonState : int // our names
	{
		BALLOON_NONE, // the player has to buy one
		BALLOON_AT_DEPOT,
		BALLOON_RETURNS,
		BALLOON_LANDS,
		BALLOON_FLIES,
		BALLOON_CRASHES
	};

	AEnclosureAnalyser* GetEnclosureAnalyser() override;
	bool CommenceRide() override;
	bool IsRideComplete() override;
	bool DetachVisitorsFromRide() override;
	bool UpdateVisitorsOnRide(float time) override;
	void PurchaseNewUnit() override;
	bool PreRideComplete() override;
	bool PostRideComplete() override;
	void CanJumpToUnit(bool& canDecrease, bool& canIncrease) override;
	void JumpToUnit(const PPropertyValue& value) override;
	virtual bool AttachUnit(AUnit* unit); // a visitor to the balloon
	virtual bool DetachUnit(AUnit* unit);

	ABalloonSteer& GetBalloonSteer();
	AUnitStaff* GetBalloonUnit() const;
	bool BalloonExists() const;
	void SpawnBalloon();
	void SetRideDoorsOpen(bool isOpen);    // of the building
	void SetBalloonDoorOpen(bool isOpen);  // of the balloon
	bool IsBalloonDoorAnimPlaying() const; // of the balloon
	void GetLandingData(Toshi::TVector3& position, Toshi::TVector3& facing) const;
	void ReturnToDepot();
	bool IsCloseRideWeather() const;

	void CalcNextCrashTime();
	bool UpdateCrashProbability(float time); // whether it is time
	bool CanCrashBalloon();                  // only in bad weather, and not over buildings, roads or water
	void Imp_StartCrash();
	void FinishCrash(); // our name

	AUnitStaff* CreateWaypointUnit() const;
	void DeleteWaypoints();

	// For the accessors.
	void CanCreatePath(bool& canDecrease, bool& canIncrease);
	void CreatePath(const PPropertyValue& value);
	void CanPurchaseBalloon(bool& canDecrease, bool& canIncrease);
	void PurchaseBalloon(const PPropertyValue& value); // asks first
	void GetExperienceScore(PPropertyValue& value);
	void GetEnvironmentExperience(PPropertyValue& value);
	void GetViolentExperience(PPropertyValue& value);
	void GetNonviolentExperience(PPropertyValue& value);

	static const Toshi::TCString m_scoBalloonVisitorLocatorName;
	static const Toshi::TCString m_scoWaypointUnitName;
	static const Toshi::TCString m_scoBalloonLocatorName;
	static const Toshi::TCString m_scoDoorUpAnimName;
	static const Toshi::TCString m_scoDoorDownAnimName;
	static const float m_scfDefaultViewingRadius;
	static const float sm_cfWaypointHeightIncrease;

	bool m_bPathComplete = false;
	bool m_bRideDoorsOpen = false;
	int m_iRideDoorAnimation = -1;
	bool m_bBalloonDoorOpen = false;
	BalloonState m_eState = BALLOON_AT_DEPOT;
	Waypoints m_oWaypoints;
	Toshi::TNodeWrapper<AUnit>* m_pNextWaypoint = nullptr; // or the list's end
	Toshi::TManagedPtr<AUnitProxy> m_pBalloon;
	bool m_bRideComplete = false;
	float m_fTimeUntilCrash = 0.0f; // of flying in bad weather
	AEnclosureAnalyser m_oAnalyser;
	int m_iUnused = 0;
};

JPOG_ASSERT_SIZE(AVisBalloonComponent, 0x15C);
