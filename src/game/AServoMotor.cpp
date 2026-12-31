#include "game/AServoMotor.h"

#include "game/ASoundManager.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AServoMotor, TObject)

namespace
{

constexpr int SOUND_MOTOR = 0x2E7;
constexpr int NO_CHANNEL = -1;
constexpr float PITCH_ABOVE_MIN = 0.1f;

} // namespace

AServoMotor::AServoMotor()
    : m_iChannel(NO_CHANNEL), m_fBasePitch(0.0f), m_fMinPitch(0.0f), m_fMaxPitch(1.0f), m_fPitchScale(1.0f),
      m_fVolume(0.3f), m_bIsSilent(true), m_fMinSpeed(0.2f)
{
}

AServoMotor::~AServoMotor()
{
	DestroySound();
}

void AServoMotor::CreateSound(const Toshi::TVector3& position)
{
	if (!SoundPlaying())
		m_iChannel = ASoundManager::GetInstance()->PlaySound3D(SOUND_MOTOR, position, 1, 0.0f);
}

void AServoMotor::DestroySound()
{
	if (!SoundPlaying())
		return;
	ASoundManager::GetInstance()->StopSound(m_iChannel);
	m_iChannel = NO_CHANNEL;
}

void AServoMotor::SetMotorSpeed(const float& speed)
{
	if (!SoundPlaying())
		return;
	ASoundManager& sounds = *ASoundManager::GetInstance();
	if (!(speed > m_fMinSpeed))
	{
		sounds.SetVolume(m_iChannel, 0.0f);
		m_bIsSilent = true;
	}
	else if (m_bIsSilent)
	{
		sounds.SetVolume(m_iChannel, m_fVolume);
		m_bIsSilent = false;
	}
	float pitch = (speed + m_fBasePitch) * m_fPitchScale;
	Toshi::TMath::Clip(pitch, m_fMinPitch + PITCH_ABOVE_MIN, m_fMaxPitch);
	sounds.SetPitch(m_iChannel, pitch);
	sounds.SetPaused(m_iChannel, false);
}

void AServoMotor::SetVolume(const float& volume)
{
	m_fVolume = volume;
	if (!SoundPlaying())
		return;
	ASoundManager& sounds = *ASoundManager::GetInstance();
	sounds.SetVolume(m_iChannel, volume);
	sounds.SetPaused(m_iChannel, false);
}

const int& AServoMotor::GetSoundChannel()
{
	return m_iChannel;
}

void AServoMotor::SetMinSpeedTolerance(const float& speed)
{
	m_fMinSpeed = speed;
}

void AServoMotor::SetPitchScale(const float& scale)
{
	m_fPitchScale = scale;
}

void AServoMotor::SetBasePitchLevel(const float& pitch)
{
	m_fBasePitch = pitch;
}

void AServoMotor::SetMinPitchLevel(const float& pitch)
{
	m_fMinPitch = pitch;
}

void AServoMotor::SetMaxPitchLevel(const float& pitch)
{
	m_fMaxPitch = pitch;
}

bool AServoMotor::SoundPlaying()
{
	return m_iChannel != NO_CHANNEL;
}
