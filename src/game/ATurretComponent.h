#pragma once

#include "common/layout.h"
#include "game/ASecurityCameraComponent.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/strings/TCString.h"

class AAnimatableObject;
class AServoMotor;

// A gun on a building that comes out of the ground when it sees dinosaurs, or that the player aims (SimJP.exe). It is
// the camera unit of the security camera.
class ATurretComponent : public ASecurityCameraComponent
{
public:
	ATurretComponent();
	~ATurretComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	void OnPostCreate() override;
	AAccessorTable* GetAccessorTable() override;
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();

	// For the accessors: which dinosaurs it shoots at, and taking over the gun.
	virtual void GetTargetState(PPropertyValue& value);
	virtual void CanChangeTargetState(bool& canDecrease, bool& canIncrease);
	virtual void ModifyTargetState(const PPropertyValue& value);
	virtual void CanSetControlTurretState(bool& canDecrease, bool& canIncrease);
	virtual void ControlTurret(const PPropertyValue& value);

	// For the player. The first three return whether they could.
	bool RaiseTurret();
	bool LowerTurret();
	bool FireTurret(Toshi::TInputInterface::EventType event);
	void TurnTurret(const float& amount);
	void PitchTurret(const float& amount);

	void StopServoMotorSounds();
	const float& GetBulletsLeft();
	Toshi::TVector3 GetFacing();
	const Toshi::TVector2& GetFacing2D();
	void SetState_AutoControlled();
	void SetState_UserControlled();
	bool CanControlGun();
	const Toshi::TQuaternion& GetQuat(); // never set

protected:
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	void Imp_UpdateControl(float time) override;
	void LookAtTarget(const Toshi::TVector3& target) override;
	void SetFollowTarget(AUnit* unit) override;
	void CreateCameraObject() override;

	virtual void CreateMuzzleFlashObject();
	virtual void AttachTurretToParent();
	virtual void PlayEmergAnimations(float time);
	virtual void PlaySubmergAnimations(float time);
	virtual void ForceEmergedAnimations(); // if the player has it
	virtual void Update_AIControlled(float time);
	virtual void Update_UserControlled(float time);
	virtual void DoIdleState(float time);
	virtual void DoTargettingState(float time);
	virtual void DoFiringState(float time);
	virtual void DoUserControlledFiringState(float time);
	virtual void DoSubmergedState(float time);
	virtual void DoGunEmergingState(float time, const float& duration); // or submerging
	virtual void DoPrepareToSubmergeState(float time);
	virtual bool FollowTarget(float time); // whether it points there
	virtual bool TryToFindValidTarget();
	virtual void DebugRender();
	virtual void AlignTurret();
	virtual void FireGun(); // both barrels flash at every other shot
	virtual void EjectShell();
	virtual void HideMuzzleFlashs(bool isHidden); // always hides them

	bool CanFireGun();

	enum ControlState : int // our names
	{
		CONTROL_AUTO,
		CONTROL_USER
	};
	enum TurretState : int // our names
	{
		TURRET_SUBMERGED,
		TURRET_EMERGING,
		TURRET_IDLE,
		TURRET_TARGETTING,
		TURRET_FIRING,
		TURRET_SUBMERGING,
		TURRET_TURNING_BACK // before it submerges
	};
	enum BurstState : int // our names
	{
		BURST_FIRING,
		BURST_ECHO,
		BURST_SILENT
	};
	enum TargetState : int // our names
	{
		TARGET_NONE,
		TARGET_CARNIVORES,
		TARGET_HERBIVORES,
		TARGET_ALL,
		NUM_TARGET_STATES
	};

	ControlState m_eControlState;
	int m_iTurretState;
	BurstState m_eBurstState;
	bool m_bHasUnitTarget;
	float m_fMaxIdleTime; // these two aren't used
	float m_fIdleTime;
	Toshi::TVector2 m_vInitialFacing;
	float m_fAnimationWaitTime; // how long it takes to come out
	float m_fAnimationPlayTime;
	float m_fFireFrameDelta; // between flashes, in updates
	float m_fDamageDeltaTime;
	float m_fFamesSinceLastFired;
	float m_fGunDamage;
	bool m_bBarrelToggle;
	Toshi::TManagedPtr<AUnitProxy> m_apMuzzleFlashes[2];
	ALocator* m_apMuzzleLocators[2];
	ALocator* m_apShellLocators[2]; // of the second barrel first
	float m_fBurstTime;
	float m_fBurstDuration;
	float m_fEchoTime;
	float m_fSilenceTime;
	float m_fSilenceDuration;
	int m_iTargetState;
	float m_fBulletsLeft;
	bool m_bIsReloading;
	bool m_bHasFired;
	bool m_bHasClicked; // the sound of an empty magazine
	bool m_bHasEchoed;
	float m_fReloadTime;
	AServoMotor* m_pTurnMotor;
	AServoMotor* m_pPitchMotor;
	Toshi::TQuaternion m_oQuat;
	float m_f124;
	float m_fPitchMotorSpeed;
	float m_fTurnMotorSpeed;
	float m_fSubmergedTime; // since it looked for dinosaurs

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void PlayFireSound();
	void PlayEchoSound();
	void PlayEmergeSound(bool isSubmerging); // plays nothing, as in the original
	float GetRandomSilenceTime();
	float GetRandomBurstTime();
	AAnimatableObject* GetOwnerAnimation();
	AAnimatableObject* GetGunAnimation();

	static float m_fMaxGunTurnRate;
	static float m_fMinGunTurnRate;
	static float m_fDamageRate;
	static float sm_fSubmergedUpdateDelta;
	static float m_fShellEjectionPitch;
	static const Toshi::TCString m_sForcedClosedAnimation;
	static const Toshi::TCString m_sForcedOpenAnimation;
	static const Toshi::TCString m_sTurrentSubmergAnimation;
	static const Toshi::TCString m_sDoorCloseAnimation;
	static const Toshi::TCString m_sTurrentEmergAnimation;
	static const Toshi::TCString m_sDoorOpenAnimation;
	static const Toshi::TCString m_sMuzzleFlashUnitName;
	static const Toshi::TCString m_sTurretUnitName;
	static AAccessorTable sm_oAccessorTable;
};

JPOG_ASSERT_SIZE(ATurretComponent, 0x134);
