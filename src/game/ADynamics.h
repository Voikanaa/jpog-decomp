#pragma once

#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"

class ASaveData;

// Something that tumbles over the ground until it lies still, such as a wreck (SimJP.exe). Up is -y.
class ADynamics : public Toshi::TObject
{
public:
	ADynamics();
	~ADynamics() override;

	Toshi::TClass& GetClass() const override;

	void Initialise(); // does nothing
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	bool OnUpdate(float deltaTime); // true when it comes to rest

	void StartTumbleEffect(const Toshi::TVector3& velocity);
	void TumbleEffect_EmitDust(bool isOn); // when it hits the ground
	void UseIntegration_Euler();           // without it nothing moves
	void UseIntegration_RungeKutter();     // never written

	void SetCurrentPosition(const Toshi::TVector3& position);
	void SetCurrentOrientation(const Toshi::TQuaternion& orientation);
	void SetCurrentVelocity(const Toshi::TVector3& velocity);
	void SetEuler(const float& yaw, const float& roll);
	void SetCollisionRadius(const float& radius);
	void SetBounceFactor(const float& factor);
	void SetFriction(const float& friction); // 0 to 1
	// How fast it turns: the base plus the ratio times its speed.
	void SetYawSpeedBase(const float& speed); // not used: yawing takes the base of rolling
	void SetYawSpeedToVelocityRatio(const float& ratio);
	void SetRollSpeedBase(const float& speed);
	void SetRollSpeedToVelocityRatio(const float& ratio);

	const Toshi::TVector3& CurrentPosition();
	const Toshi::TQuaternion& CurrentOrientation();
	bool IsAtRest();

	static Toshi::TClass m_sClass;

protected:
	// False if it would be in the ground, unless this is the last try.
	virtual bool UpdateTumbleEffect(float deltaTime, bool& isAtRest, bool& isLastTry);
	virtual bool UpdateTumbleEffect_Integrate(float deltaTime); // finds the next position
	virtual void Effect_EmitDust(const Toshi::TVector3& position);

	static float m_fMinimumIntegrationTime;
	static float m_fVelocityThreshold; // slower is at rest

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const float ms_cfAtRestTolerance;

	enum Flags : unsigned int
	{
		FLAG_DUST = 1U << 0U,
		FLAG_EULER = 1U << 1U,
		FLAG_RUNGE_KUTTA = 1U << 2U
	};

	enum EffectState : int
	{
		EFFECT_NONE,
		EFFECT_TUMBLE
	};

	Toshi::TManagedPtr<AUnitProxy> m_pUnit; // only saved
	unsigned int m_uiFlags;
	int m_eEffectState;
	Toshi::TVector3 m_vVelocity;
	float m_fYaw;
	float m_fRoll;
	Toshi::TQuaternion m_qOrientation;
	Toshi::TVector3 m_vPosition;
	Toshi::TVector3 m_vNextPosition;
	float m_fRadius;
	float m_fBounceFactor;
	float m_fSpeedKept; // 1 - friction
	float m_fRollSpeedBase;
	float m_fYawSpeedBase;
	float m_fRollSpeedRatio;
	float m_fYawSpeedRatio;
	bool m_bIsAtRest;
};

JPOG_ASSERT_SIZE(ADynamics, 0x6C);
