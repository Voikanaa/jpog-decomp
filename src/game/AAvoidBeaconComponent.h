#pragma once

#include "game/AAccessor.h"
#include "game/AUnitComponent.h"
#include "toshi/kernel/strings/TCString.h"

#include <vector>

class AAvoidanceBeconParticles;

// A building that keeps dinosaurs away (SimJP.exe). It emits for a while when they are near, and recharges after that.
class AAvoidBeaconComponent : public AUnitComponent
{
public:
	AAvoidBeaconComponent();
	~AAvoidBeaconComponent() override;

	Toshi::TClass& GetClass() const override;
	void OnPostCreate() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	AAccessorTable* GetAccessorTable() override;

	// For the interface.
	void GetResponseState(PPropertyValue& value); // 1 if it is switched on
	void ModifyResponseState(const PPropertyValue& value);
	void CanChangeResponseState(bool& isVisible, bool& isEnabled);
	void GetPowerLeft(PPropertyValue& value); // 1 is full
	void GetUpkeepPerMonth(PPropertyValue& value);

	void SetInstantRecharge(bool isInstant);
	void SetDamageLevel(float health); // 1 is undamaged
	bool IsDamaged() const;

	static AAccessorTable* TSTDCALL StaticGetAccessorTable();

	static Toshi::TClass m_sClass;

protected:
	void Imp_UpdateControl(float time) override;

private:
	enum BeaconResponseState : int // the names of the states are ours
	{
		BEACON_OFF,
		BEACON_ON,
		BEACON_DAMAGED
	};

	enum BeaconEmitState : int
	{
		EMIT_RECHARGING,
		EMIT_READY // or emitting, while dinosaurs are near
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void PlayEmitAnimation(); // only if it is not switched off
	void StopEmitAnimation();
	AAvoidanceBeconParticles* FindBeconParticles();
	void RefreshUnitCache();
	void StopEmitting();                                                      // our name
	float GetPowerLevel(const BeaconEmitState& state, const float& timeLeft); // the time in the other state
	bool IsDinosInRange();
	const bool& IsAnimationPlaying();
	bool IsBeaconState(const BeaconResponseState& state);
	bool IsEmitState(const BeaconEmitState& state);

	bool m_bInstRecharge = false;
	BeaconResponseState m_eBeaconState = BEACON_ON;
	BeaconEmitState m_eEmitState = EMIT_RECHARGING;
	float m_fAvoidCheckTime = 0.0f; // since the last check
	float m_fTimer = 0.0f;          // left in the emit state
	bool m_bAnimationPlaying = false;
	std::vector<Toshi::TManagedPtr<AUnitProxy>> m_aDinosaurs; // that were near; our name
	float m_fCacheUpdateTime = scm_fCacheUpdateDelta;         // since m_aDinosaurs was updated; our name

	static AAccessorTable sm_oAccessorTable;
	static const Toshi::TCString sm_sAnimationName;
	static const float scm_fCacheUpdateDelta;
};
