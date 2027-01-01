#include "game/TestSoundManager.h"

#include "game/AOptions.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCStringPool.h"

using jpog::test::g_aChannels;
using jpog::test::TestSound;
using Toshi::TPCString;

Toshi::TClass ASoundManager::m_sClass("ASoundManager", &Toshi::TTask::m_sClass, nullptr, nullptr, nullptr, nullptr,
                                      0x10000);
ASoundManager* ASoundManager::s_pInstance;
int ASoundManager::s_iPauseCount;
bool ASoundManager::s_bUseHardware = true;

namespace
{

float s_fSFXVolume = 1.0f;
float s_fVoiceVolume = 0.5f;
float s_fAmbientVolume = 1.0f;

} // namespace

ASoundManager::ASoundManager()
    : m_oListenerPosition(0.0f, 0.0f, 0.0f), m_oListenerVelocity(0.0f, 0.0f, 0.0f),
      m_oListenerForward(0.0f, 0.0f, 1.0f), m_oListenerUp(0.0f, -1.0f, 0.0f), m_pMusicManager(nullptr)
{
	s_pInstance = this;
	g_aChannels.clear();
}

ASoundManager::~ASoundManager() = default;

void ASoundManager::OnChildDied(const Toshi::TClass&, const Toshi::TTask*)
{
}

void ASoundManager::OnActivate()
{
	TTask::OnActivate();
}

void ASoundManager::OnDeactivate()
{
	TTask::OnDeactivate();
}

Toshi::TClass& ASoundManager::GetClass() const
{
	return m_sClass;
}

bool ASoundManager::OnCreate()
{
	return TTask::OnCreate();
}

bool ASoundManager::OnUpdate(float)
{
	return true;
}

void ASoundManager::OnDestroy()
{
	TTask::OnDestroy();
}

bool ASoundManager::LoadSection(ASample::SAMPLECLASS, const char* name)
{
	jpog::test::g_aSections.push_back(name);
	return true;
}

int ASoundManager::PlaySound(int sound)
{
	return PlaySound3D(sound, Toshi::TVector3(0.0f, 0.0f, 0.0f), 0, 1.0f);
}

int ASoundManager::PlayVoice(VOICE voice, VOICETYPE)
{
	return static_cast<int>(voice);
}

int ASoundManager::PlaySound3D(int sound, const Toshi::TVector3& position, unsigned int, float)
{
	if (sound == -1)
		return -1;
	static int channel = 0;
	g_aChannels[++channel].sound = sound;
	g_aChannels[channel].position = position;
	return channel;
}

int ASoundManager::PlaySound3D(int sound, const Toshi::TVector3& position)
{
	return PlaySound3D(sound, position, 0, 1.0f);
}

int ASoundManager::PlaySound(int sound, unsigned int priority, float volume)
{
	return PlaySound3D(sound, Toshi::TVector3(0.0f, 0.0f, 0.0f), priority, volume);
}

bool ASoundManager::SetPosition(int channel, const Toshi::TVector3& position)
{
	g_aChannels.at(channel).position = position;
	return true;
}

bool ASoundManager::SetVelocity(int channel, const Toshi::TVector3&)
{
	return g_aChannels.count(channel) != 0;
}

void ASoundManager::SetListenerPosition(const Toshi::TVector3& position)
{
	jpog::test::g_oListener.position = position;
}

void ASoundManager::SetListenerOrientation(const Toshi::TVector3& forward, const Toshi::TVector3& up)
{
	jpog::test::g_oListener.forward = forward;
	jpog::test::g_oListener.up = up;
}

bool ASoundManager::SetVolume(int channel, float volume)
{
	if (channel == -1)
		return false;
	g_aChannels.at(channel).volume = volume;
	return true;
}

bool ASoundManager::SetPitch(int channel, float pitch)
{
	if (channel == -1)
		return false;
	g_aChannels.at(channel).pitch = pitch;
	return true;
}

bool ASoundManager::SetPaused(int channel, bool isPaused)
{
	if (channel == -1)
		return false;
	g_aChannels.at(channel).isPaused = isPaused;
	return true;
}

bool ASoundManager::StopSound(int channel)
{
	return g_aChannels.erase(channel) != 0;
}

int ASoundManager::GetSound(int channel) const
{
	const auto found = g_aChannels.find(channel);
	return found == g_aChannels.end() ? -1 : found->second.sound;
}

bool TSTDCALL ASoundManager::IsLoopingSample(int sound)
{
	return sound == jpog::test::LOOPING_SOUND;
}

void TSTDCALL ASoundManager::Pause(bool)
{
	++s_iPauseCount;
}

void TSTDCALL ASoundManager::UnPause(bool)
{
	--s_iPauseCount;
}

void ASoundManager::StopAllSounds()
{
	g_aChannels.clear();
}

int TSTDCALL ASoundManager::FindSampleByEnumName(const char* name)
{
	return FindSampleByEnumName(Toshi::TSystem::GetCStringPool()->Get(name));
}

int TSTDCALL ASoundManager::FindSampleByEnumName(const TPCString& name)
{
	if (name.GetCString() == "SFX_ONCE")
		return 1;
	return name.GetCString() == "SFX_LOOP" ? jpog::test::LOOPING_SOUND : -1;
}

float TSTDCALL ASoundManager::GetSFXVolume()
{
	return s_fSFXVolume;
}

void TSTDCALL ASoundManager::SetSFXVolume(float volume)
{
	s_fSFXVolume = volume;
}

float TSTDCALL ASoundManager::GetVoiceVolume()
{
	return s_fVoiceVolume;
}

void TSTDCALL ASoundManager::SetVoiceVolume(float volume)
{
	s_fVoiceVolume = volume;
}

float TSTDCALL ASoundManager::GetAmbientVolume()
{
	return s_fAmbientVolume;
}

void TSTDCALL ASoundManager::SetAmbientVolume(float volume)
{
	s_fAmbientVolume = volume;
}

bool TSTDCALL ASoundManager::SetHardwareMode(bool isUsed)
{
	s_bUseHardware = isUsed;
	return true;
}

bool ASoundManager::SerialiseOptions(AOptions& options)
{
	options.PutOption("SFXVolume", s_fSFXVolume);
	return true;
}

void ASoundManager::ResetPause()
{
}

void ASample::EndVoice()
{
}

void ASoundManager::StopVoice()
{
}

void ASoundManager::SetLocale()
{
}

bool ASoundManager::LoadInitialSections()
{
	++jpog::test::g_iInitialSounds;
	return true;
}
