#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AAnimParticleLibrary.h"
#include "game/AUnitStaff.h"

class AFireParticles;
class ALensFlareLocatorParticles;
class ALocator;
class ASafariSteer;
class ASmokeParticles;
class ASplashParticles;
class AUnitComponent;
class AUnitOrders;

namespace jpog::test
{
struct VehicleAccess;
} // namespace jpog::test

// A safari's car (SimJP.exe): four wheels that follow the ground, a battery, and an end in flames when the dinosaurs
// have damaged it too much.
class AUnitVehicle : public AUnitStaff
{
public:
	enum InactiveReason : int // our names
	{
		REASON_DESTROYED,
		REASON_NO_FUEL,
		REASON_BROKEN_DOWN,
		REASON_NONE
	};

	AUnitVehicle();
	~AUnitVehicle() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	AUnitOrders* GetOrders() override;
	static AUnitOrders* TSTDCALL StaticGetOrders();
	float GetVisibility() const override;
	bool IsUnitDead() const override;
	void HurtUnit(float amount, UnitHurtType type, AUnit* attacker) override;
	bool IsSerialiseable() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	bool OnCreate() override;
	void OnDestroy() override;
	Toshi::TClass& GetSteerClass() const override;
	void SetRender(bool isRendered) override;
	void AllowUserControl(bool isAllowed) override;
	bool IsUserControlAllowed() const override;
	bool UserHasControl() const override;
	bool CmdRequestUserControl() override;
	void CmdRemoveUserControl() override;
	virtual bool IsUnitInBuilding();

	bool SoundState_IsEngineRunning();
	void SoundState_StartEngine();
	void SoundState_StopEngine();
	int GetInactiveReason();
	void SetInactiveReason(InactiveReason reason); // tells the player
	bool IsJeepInactive();
	ALocator* GetVisitorAttachPoint();
	bool FinishedBurning();
	bool HasBeenRemoved();
	bool IsAtDepot(); // always
	void ResetJeep(); // as new
	void RepairJeep();
	void SetFullHealth();
	const float& GetUnitHealth(); // of 100
	float GetNormalisedHealth();
	float GetNormalisedFuelLeft();
	float GetAnalyserScore();
	bool AreRearTyresOnGround();
	bool AreFrontTyresOnGround();
	void BreakDown();
	void MakeJeepExplode();
	void ActivateJeepRemoveState();
	bool BeepHorn(); // dinosaurs around hear it; false if it just did
	void SignalGarageDoor(bool isOpen);
	void SetState_UserControlled();
	void SetState_TRexAttack();
	bool IsUnitBegingRescuedByVehicle(AUnit* unit);
	AUnitComponent* GetOwnerComponent();
	void SetOwnerComponent(AUnitComponent* component);

	// Its orders.
	bool IsOrderAllowed_Move();
	bool ExecuteOrder_Move(); // the player drives it
	bool IsOrderAllowed_JumpToSafariDepot();
	bool ExecuteOrder_JumpToSafariDepot();
	bool IsOrderAllowed_DriveControlOrder();
	bool ExecuteOrder_DriveControlOrder();

protected:
	static void TSTDCALL InsertOrders();

	void Imp_UpdateAesthetics(float time) override;
	virtual bool Imp_IsOrderAllowed_DriveControlOrder();
	virtual bool Imp_ExecuteOrder_DriveControlOrder();

	static AUnitOrders* ms_poUnitOrders;

private:
	friend struct jpog::test::VehicleAccess; // for the tests

	enum VehicleFlags : unsigned char // our names
	{
		FLAG_EXPLODING = 0x3,
		FLAG_BURNT = 0x8,
		FLAG_REMOVED = 0x10,
		FLAG_DENTED = 0x40
	};

	enum ExplodeState : signed char // our names
	{
		EXPLODE_NONE,
		EXPLODE_START,
		EXPLODE_BANG,
		EXPLODE_BURNS,
		EXPLODE_SMOULDERS,
		EXPLODE_ENDS,
		EXPLODE_FINISHED,
		EXPLODE_REMOVE,
		EXPLODE_REMOVED,
		EXPLODE_REMOVE_WHOLE // waits first
	};

	enum EngineSound : int // our names
	{
		ENGINE_OFF,
		ENGINE_STARTS,
		ENGINE_RUNS
	};

	enum WheelEffect : int // our names
	{
		EFFECT_WATER,
		EFFECT_DUST,
		EFFECT_NONE
	};

	// The wheels and their places on the model. The tyres have another order.
	enum Wheel : int // our names
	{
		FRONT_RIGHT,
		FRONT_LEFT,
		REAR_RIGHT,
		REAR_LEFT,
		NUM_WHEELS
	};

	// How a tyre follows the ground. Heights are as in positions: y points down.
	struct TyreInfo
	{
		bool m_bOnGround;
		float m_fSpeed;
		float m_fHeight;
		float m_fGroundHeight;
	};
	enum Tyre : int // our names
	{
		TYRE_FRONT_LEFT,
		TYRE_FRONT_RIGHT,
		TYRE_REAR_LEFT,
		TYRE_REAR_RIGHT
	};

	void ResetMinMailSpamTime();
	bool HasMinMailSpamTimeElapsed();
	void RemoveFlag(unsigned char flag);
	bool IsFlag(unsigned char flag);
	void SetFlag(unsigned char flag);

	void UpdateVisuals2(float time);
	void UpdateTyre(TyreInfo& tyre, const Toshi::TVector3& position, const float& time);
	void ArrangeVehicle(const float& frontLeft, const float& frontRight, const float& rearLeft, const float& rearRight,
	                    const float& time); // by the heights of the tyres
	float AngleBetweenVectors(Toshi::TVector3 a, Toshi::TVector3 b);
	void CheckForTrees();

	void DoDustEffect(float time);
	void DoWaterSplashEffect(float time);
	void AddParticle(const Toshi::TVector3& position, AAnimParticleLibrary::AAnimParticleSetting* setting);
	ASplashParticles* CreateDustParticles(ALocator* locator);
	ASplashParticles* CreateWaterParticles(ALocator* locator);
	void StopParticles(ASplashParticles*& particles);
	void SetParticleMag(ASplashParticles* particles, float magnitude);
	void RecreateParticleState();
	void CreateSmokeParticles();
	void CreateFireParticles();
	void CreateSmoulderParticles();

	void ExplodeJeep();
	void UpdateExplodeState(float time);
	bool DoNextState(float time, float duration, signed char next); // when the current one has lasted that long
	void DoSkinTransition(float time);                              // to the burnt pictures
	void PlayExplodeAnimation();
	void UpdateBreakDownProbability(float time);
	void StartBreakDownAesthetics();
	void CleanupBreakDownAesthetics();
	void ResetBatteryLife();
	AVisibleUnit* LoadWheel(Toshi::TVector3& position);

	void Sound_Update(float time);
	void PlaySound_EngineStart();
	void PlaySound_EngineRunning();
	void SetSoundPitch_EngineRunning(const float& pitch);
	void PlaySound_Horn();
	void PlaySound_Explosion();
	void PlaySound_WaterSplash();

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// Our names.
	ASafariSteer& GetSafariSteer() const;
	Toshi::TVector3 GetSteerPosition() const;
	void ResetTyres();
	void SetWheelEffect(int wheel, WheelEffect effect);
	void EndWheelEffects(WheelEffect effect);
	void ShowWheelEffect(int wheel, float magnitude);
	float GetEffectMagnitude(float speed) const;
	void SetMaterial(signed char material, signed char nextMaterial);
	void SetMaterialAlpha(unsigned char alpha0, unsigned char alpha1);
	void PlayModelAnimation(const char* name, float loop);
	void StopFire();

	static float m_fGripLossDirtEmitTolerance;
	static float m_fGripLossDirtTimeDelta;
	static float m_fWaterSplashEmitTimeDelta;
	static float m_fEngineStartSoundLength;
	static float m_fMinHornBeepDelta;
	static float m_fRockAnimTime;
	static float sm_fUserControlledPitchModifier;
	static float sm_fAIControlledPitchModifier;
	static float sm_fMinBreakDownCalcTime;
	static float sm_fMinDustEmitDelta;
	static float sm_fMinWaterEmitDelta;

	// Our names. The original never uses the unnamed ones.
	unsigned char m_ucFlags;
	float m_fStateDuration; // since the current ExplodeState
	signed char m_eExplodeState;
	float m_fSmokeIntensity; // always 0, as the next one
	float m_fFireIntensity;
	float m_fSkinTransition; // 1 is burnt
	float m_fWheelWobble;    // always 0
	float m_fHealth;
	bool m_bUserControlAllowed;
	ALocator* m_apWheelLocators[NUM_WHEELS];
	AVisibleUnit* m_apWheels[NUM_WHEELS];
	float m_fWheelTurn;
	ASplashParticles* m_apWheelParticles[NUM_WHEELS];
	int m_aeWheelEffects[NUM_WHEELS]; // WheelEffect
	int m_iDoorSignal;                // always 3
	ASplashParticles* m_pSmoke;
	ASmokeParticles* m_pSmoulder;
	AFireParticles* m_pFire;
	int m_aiUnusedF8[2];
	ALensFlareLocatorParticles* m_pLights; // in the rain
	float m_fBatteryLife;
	AUnitComponent* m_pOwnerComponent;
	float m_fHornTime; // since the last one
	float m_fMinHornTime;
	int m_iNumFireParticles;
	int m_iNumSmokeParticles;
	int m_iNumSmoulderParticles;
	int m_eInactiveReason;
	int m_eEngineSound;
	float m_fEngineSoundTime;
	int m_iEngineChannel; // -1 without a sound
	float m_fEnginePitch;
	bool m_bWasUserControlled;
	bool m_bTRexAttacked;
	bool m_bInWater;
	float m_fMailTime; // until the player may get the next message about an attack
	float m_fRockTime;
	float m_fBreakDownTime;
	TyreInfo m_aoTyres[NUM_WHEELS];
	float m_afWheelOffsets[NUM_WHEELS]; // of the wheels on their springs, by Tyre
	float m_fSteeringAngle;
	float m_fDustTime;
	float m_fWaterTime;
	AAnimParticleLibrary::AAnimParticleSetting* m_pDustSetting;
	AAnimParticleLibrary::AAnimParticleSetting* m_pSplashSetting;
};

JPOG_ASSERT_SIZE(AUnitVehicle, 0x1A8);
