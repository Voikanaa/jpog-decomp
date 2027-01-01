#pragma once

#include "game/ADiseaseManager.h"
#include "game/AShootingUnitComponent.h"
#include "game/AUnitHelicopterCommon.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

class AAnimatableObject;
class ALocator;
class ARopeParticles;
class AUnitFactoryUnitType;

namespace jpog
{

// Shoots at dinosaurs to subdue, heal, vaccinate or retire them, drops lures and rescues visitors with a harness on a
// rope (Units.dll).
class AUnitRangerHelicopter : public AUnitHelicopterCommon
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitRangerHelicopter();
	~AUnitRangerHelicopter() override;

	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	void AllowUserControl(bool isAllowed) override;
	bool IsUserControlAllowed() const override;
	void OrdersBroken() override;
	void StaffFiredByDepot() override;
	bool AssignTask(const AServiceTarget* target) override;
	bool AddPassenger(const Toshi::TManagedPtr<AUnitProxy>& unit) override;
	void RemovePassenger(const Toshi::TManagedPtr<AUnitProxy>& unit) override;
	void CmdMiniGameGotoUnit(AUnit* unit) override;
	void CmdMiniGameGotoPosition(const Toshi::TVector3& position) override;
	void CmdMiniGameRescueUnit(AUnit* unit) override;
	void CmdMiniGameDropArtifact(const Toshi::TVector3& position, int type) override; // where it is
	bool IsRescuingVisitor() override;

protected:
	bool OnCreate() override;
	void OnPostCreate() override;
	void Imp_UpdateControl(float time) override;
	void Imp_UpdateAesthetics(float time) override;
	bool Imp_IsOrderAllowed_FlyControlOrder() const override;
	bool Imp_ExecuteOrder_FlyControlOrder() override;
	bool Imp_IsOrderAllowed_JumpToRangerDepot() override;
	bool Imp_IsOrderAllowed_JumpToDinoVetDepot() override;

private:
	enum RangerState : int // our names, as all below; the values are those in saved games
	{
		STATE_FLYING_AWAY = 3, // without a place for the sample
		STATE_MINIGAME_FOLLOWING = 6,
		STATE_RETIRING = 7,
		STATE_SUBDUING = 8,
		STATE_RESCUE_APPROACHING = 9,
		STATE_RESCUE_LOWERING = 10, // the harness
		STATE_RESCUE_FASTENING = 11,
		STATE_RESCUE_RAISING = 12,
		STATE_TAKING_SAMPLE = 14,
		STATE_BRINGING_SAMPLE = 15,
		STATE_VACCINATING = 16,
		STATE_TRANQUILISING = 17,
		STATE_HEALING = 18,
		STATE_DROPPING_LURE = 23,
		STATE_LURE_DROPPED = 24,
		STATE_MINIGAME_FLYING = 25
	};
	enum ArtifactType : int
	{
		ARTIFACT_HERBIVORE_LURE,
		ARTIFACT_CARNIVORE_LURE
	};

	void FlyToShoot(AUnit& target, AShootingUnitComponent::Weapon weapon); // as near as the weapon needs
	void Shoot(const AServiceTarget& target, AShootingUnitComponent::Weapon range,
	           AShootingUnitComponent::Weapon weapon, int type, RangerState state);
	void UpdateShooting();
	AUnit* GetSamplePlace(); // the institute, or its depot
	void DropLure();

	void StartRescue(AUnit& unit);
	void UpdateRescueApproach();
	void LowerHarness(float time);
	void RaiseHarness(float time);
	void FinishRescue();
	void CancelRescue();
	void ReturnToStart(); // after a rescue in a mini game
	void SetHarnessPosition();
	void AttachHarness(); // to the helicopter
	void AttachToHarness();
	void StopWinchSound();
	void SeatPassenger(AVisibleUnit* unit);
	void UpdatePassengerModels(); // only the first one is visible

	static const Toshi::TCString HARNESS_MODEL;
	static const Toshi::TCString HARNESS_LOCATOR; // of the helicopter
	static const Toshi::TCString HARNESS_PERSON_LOCATOR;
	static const Toshi::TCString SEAT_LOCATOR;
	static const Toshi::TCString SHOOTER_LOCATOR;
	static const Toshi::TCString PERSON_LOCATOR;

	ARopeParticles* m_pRope = nullptr;
	Toshi::TManagedPtr<AUnitProxy> m_pRescueUnit;
	Toshi::TManagedPtr<AUnitProxy> m_pUnusedUnit; // only saved
	AAnimatableObject* m_pHarness = nullptr;
	bool m_bIsUnitBeingRescued = false; // it waits for the harness
	float m_fHarnessAngle = 0.0f;       // from the middle of the helicopter
	float m_fHarnessDistance = 0.0f;
	Toshi::TVector3 m_vStartPosition;
	ALocator* m_pHarnessLocator = nullptr;
	Toshi::TVector3 m_vHarnessHome;
	Toshi::TQuaternion m_qHarnessRotation;
	float m_fHarnessPersonHeight = 0.0f;
	ALocator* m_pHarnessPersonLocator = nullptr;
	ALocator* m_pSeatLocator = nullptr;
	float m_fHarnessHeight = 0.0f;
	Toshi::TVector3 m_vRescuePosition; // the harness is there when it has the unit
	float m_fShootAngleLeft;
	float m_fShootAngleBase;
	float m_fShootAngleRight;
	bool m_bShootRight = true;
	bool m_bIsDeserialised = false; // nothing uses it
	bool m_bIsUserControlAllowed = true;
	int m_iWinchSound = -1; // a channel
	DISEASE_TYPES m_eSample = DISEASE_COUNT;
	bool m_abVaccinate[DISEASE_COUNT] = {};
	float m_fTimeSinceDrop = 0.0f;
	int m_iArtifactType = ARTIFACT_HERBIVORE_LURE;
	AUnitFactoryUnitType* m_pCarnivoreLure;
	AUnitFactoryUnitType* m_pHerbivoreLure;
};

} // namespace jpog
