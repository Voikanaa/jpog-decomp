#pragma once

#include "game/ADynamics.h"
#include "game/AUnitStaff.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/strings/TCString.h"

class ABalloonSteer;

// The balloon of a balloon ride (Units.dll). The unit's model is the capsule, which the balloon hangs on to. When it
// crashes, the capsule tumbles over the ground and the balloon flies away.
class AUnitBalloon : public AUnitStaff
{
public:
	AUnitBalloon();
	~AUnitBalloon() override;

	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitOrders* GetOrders() override;
	static AUnitOrders* TSTDCALL StaticGetOrders();
	void HurtUnit(float amount, UnitHurtType type, AUnit* attacker) override; // does nothing
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	bool IsSerialiseable() override;
	bool OnCreate() override;
	// Called until it returns false: then the capsule has come to rest.
	bool CmdCrashBalloon() override;

protected:
	static void TSTDCALL InsertOrders();
	bool IsOrderAllowed_JumpToBalloonRideDepot();
	bool ExecuteOrder_JumpToBalloonRideDepot();
	bool IsOrderAllowed_TakePhotos(); // while it flies
	bool ExecuteOrder_TakePhotos();

	void Imp_UpdateControl(float time) override;
	void Imp_UpdateAesthetics(float time) override;
	Toshi::TClass& GetSteerClass() const override;
	ABalloonSteer& GetBalloonSteer();

	static AUnitOrders* ms_poUnitOrders;

private:
	enum State : int // our names
	{
		STATE_FLYING,
		STATE_CRASH,
		STATE_CRASHING,
		STATE_CRASHED,
		STATE_WAITING_TO_DISAPPEAR,
		STATE_DISAPPEAR,
		STATE_GONE
	};

	void UpdateSway(float time); // our names
	void StartCrash();
	void UpdateCrash(float time);
	void SetModelsPosition();
	void SetBalloonVisible(bool isVisible);

	static const float m_scfDetachedBalloonAccel;
	static const float m_scfDetachedBalloonMaxHeight;
	static const Toshi::TCString m_scoBalloonAnimName;
	static const Toshi::TCString m_scoBalloonLocatorName;

	AAnimatableObject* m_pBalloon = nullptr;
	// Roll, pitch, yaw and height.
	Toshi::TVector4 m_vNoisePosition{1000.0f, 1300.0f, 3200.0f, 9000.0f};
	Toshi::TVector4 m_vNoiseSpeed{60.0f, 60.0f, 60.0f, 60.0f};
	Toshi::TVector4 m_vSwaySize;
	Toshi::TVector4 m_vSway{0.0f, 0.0f, 0.0f, 0.0f};
	Toshi::TVector3 m_vModelPosition; // of the capsule
	Toshi::TQuaternion m_qModelRotation;
	Toshi::TVector3 m_vBalloonPosition; // when it flies away
	Toshi::TQuaternion m_qBalloonRotation;
	float m_fBalloonSpeed = 0.0f;
	float m_fTimeToDisappear = 0.0f;
	State m_eState = STATE_FLYING;
	ADynamics m_oDynamics; // of the capsule
	float m_fNextSoundTime = 0.0f;
};

JPOG_ASSERT_SIZE(AUnitBalloon, 0x178);
