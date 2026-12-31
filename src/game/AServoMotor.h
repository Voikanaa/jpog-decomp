#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TVector3.h"

// The sound of a small motor, whose pitch follows its speed (SimJP.exe).
class AServoMotor : public Toshi::TObject
{
public:
	AServoMotor();
	~AServoMotor() override;

	Toshi::TClass& GetClass() const override;

	void CreateSound(const Toshi::TVector3& position);
	void DestroySound();
	void SetMotorSpeed(const float& speed);
	void SetVolume(const float& volume);
	const int& GetSoundChannel();                  // -1 without a sound
	void SetMinSpeedTolerance(const float& speed); // silent up to this
	// The pitch is (speed + base) * scale, from a bit above the minimum to the maximum.
	void SetPitchScale(const float& scale);
	void SetBasePitchLevel(const float& pitch);
	void SetMinPitchLevel(const float& pitch);
	void SetMaxPitchLevel(const float& pitch);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool SoundPlaying();

	int m_iChannel;
	float m_fBasePitch;
	float m_fMinPitch;
	float m_fMaxPitch;
	float m_fPitchScale;
	float m_fVolume;
	bool m_bIsSilent;
	float m_fMinSpeed;
};

JPOG_ASSERT_SIZE(AServoMotor, 0x24);
