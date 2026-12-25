#include "game/ASoundManager.h"

#include "game/AApplication.h"
#include "game/AMusicManager.h"
#include "game/AOptions.h"
#include "game/ARootTask.h"
#include "game/FmodApi.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

#include <new>

using namespace Toshi;

namespace
{

constexpr int kMixRate = 44100;
constexpr int kSoftwareChannels = 32;
constexpr int kStreamBuffer = 2000; // milliseconds
constexpr int kMixBuffer = 100;     // milliseconds
constexpr int kFlagLoop = 1;
constexpr int kFlagStreamed = 2;

const PPropertyValue* Find(const PProperties& properties, const char* name)
{
	return properties.GetProperty(TSystem::GetCStringPool()->Get(name));
}

} // namespace

// The version is assumed, as for the placeholder tasks (ASystemTasks.h).
TClass ASoundManager::m_sClass("ASoundManager", &TTask::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                               DeinitialiseStatic, 0x10000);

ASoundManager* ASoundManager::s_pInstance;
int ASoundManager::s_iPauseCount;
bool ASoundManager::s_bUseHardware = true;
float ASoundManager::s_fSFXVolume = 1.0f;
float ASoundManager::s_fVoiceVolume = 0.5f;
float ASoundManager::s_fAmbientVolume = 1.0f;

ASoundManager::ASoundManager()
{
	s_pInstance = this;
}

TClass& ASoundManager::GetClass() const
{
	return m_sClass;
}

bool ASoundManager::OnCreate()
{
	AOptions* options = AOptions::GetOptions();
	m_oOptionLoadListener.Connect(options->GetOptionLoadEmitter(), this, OnOptionLoad, 0);
	DeserialiseOptions(*options);

	auto* renderer = static_cast<TRenderD3DInterface*>(TRenderInterface::GetInterface());
	// FMOD wants its settings before FSOUND_Init. The original makes some of these calls after it.
	if (!s_bUseHardware)
		FSOUND_SetMaxHardwareChannels(0);
	FSOUND_SetBufferSize(kMixBuffer);
	FSOUND_SetHWND(renderer->GetMSWindow()->GetHWND());
	m_bInitialised = FSOUND_Init(kMixRate, kSoftwareChannels, 0) != 0;
	FSOUND_Stream_SetBufferSize(kStreamBuffer);
	FSOUND_SetSFXMasterVolume(255);

	LoadConfig("Data/Sound/Sound.ini");
	// The original creates it in the constructor.
	g_oTheApp.GetKernel()->GetScheduler()->CreateTask(AMusicManager::m_sClass, this)->Create();
	return TTask::OnCreate();
}

bool ASoundManager::OnUpdate(float)
{
	if (m_bInitialised)
		FSOUND_Update();
	return true;
}

void ASoundManager::OnDestroy()
{
	m_oOptionLoadListener.Disconnect();
	// Frees the samples too.
	if (m_bInitialised)
		FSOUND_Close();
	m_bInitialised = false;
	m_aSounds.clear();
	s_pInstance = nullptr;
	TTask::OnDestroy();
}

bool TSTDCALL ASoundManager::OnOptionLoad(ASoundManager* manager, AOptions* options, AOptionLoadEvent*)
{
	manager->DeserialiseOptions(*options);
	return true;
}

bool ASoundManager::SerialiseOptions(AOptions& options)
{
	options.PutOption("SFXVolume", s_fSFXVolume);
	options.PutOption("AmbientVolume", s_fAmbientVolume);
	options.PutOption("VoiceVolume", s_fVoiceVolume);
	options.PutOption("Hardware", s_bUseHardware);
	return true;
}

bool ASoundManager::DeserialiseOptions(AOptions& options)
{
	options.GetOption("SFXVolume", s_fSFXVolume);
	options.GetOption("AmbientVolume", s_fAmbientVolume);
	options.GetOption("VoiceVolume", s_fVoiceVolume);
	options.GetOption("Hardware", s_bUseHardware);
	return true;
}

bool ASoundManager::LoadConfig(const char* file)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(TCString(file), properties))
		return false;
	for (auto it = properties.Begin(); it != properties.End(); ++it)
	{
		// Every entry counts, as the sounds are known by their place in the file.
		Sound& sound = m_aSounds.emplace_back();
		if (!(*it->GetName().GetName() == "Sound"))
			continue;
		const PProperties& entry = *it->GetValue()->GetProperties();
		if (const PPropertyValue* filename = Find(entry, "filename"))
			sound.oFilename = *filename->GetTPCString();
		if (const PPropertyValue* directory = Find(entry, "directory"))
			sound.oDirectory = *directory->GetTPCString();
		if (const PPropertyValue* volume = Find(entry, "volume"))
			sound.iVolume = static_cast<int>(volume->GetFloat() * 255.0f);
		if (const PPropertyValue* flags = Find(entry, "flags"))
			sound.iFlags = flags->GetInteger();
	}
	return true;
}

// TODO(#21): the original also loads the generic dinosaur and world sounds, and picks one set of
// world and people's sounds at random.
void ASoundManager::LoadInitialSections()
{
	if (!m_bInitialised)
		return;
	for (Sound& sound : m_aSounds)
	{
		if (!(sound.oDirectory == "GUI") || sound.pSample != nullptr || (sound.iFlags & kFlagStreamed) != 0)
			continue;
		TCString path;
		path.Format("Data\\Sound\\GUI\\%s.wav", static_cast<const char*>(sound.oFilename));
		const unsigned int loop = (sound.iFlags & kFlagLoop) != 0 ? FSOUND_LOOP_NORMAL : FSOUND_LOOP_OFF;
		sound.pSample = FSOUND_Sample_Load(FSOUND_FREE, path, FSOUND_2D | loop, 0);
	}
}

int ASoundManager::PlaySound(int sound)
{
	if (sound < 0 || sound >= static_cast<int>(m_aSounds.size()) || m_aSounds[sound].pSample == nullptr)
		return -1;
	const Sound& entry = m_aSounds[sound];
	const int channel = FSOUND_PlaySoundEx(FSOUND_FREE, entry.pSample, nullptr, 1);
	if (channel == -1)
		return -1;
	FSOUND_SetVolume(channel, static_cast<int>(static_cast<float>(entry.iVolume) * s_fSFXVolume));
	FSOUND_SetPaused(channel, 0);
	return channel;
}

// TODO(#116): the park's sounds. Until then no unit has any.
bool ASoundManager::LoadSection(int, const char*)
{
	return false;
}

int ASoundManager::PlayVoice(VOICE, VOICETYPE)
{
	return -1;
}

int ASoundManager::PlaySound3D(int, const TVector3&, unsigned int, float)
{
	return -1;
}

int ASoundManager::PlaySound(int, unsigned int, float)
{
	return -1;
}

bool ASoundManager::SetPosition(int, const TVector3&)
{
	return true;
}

void ASoundManager::SetListenerPosition(const TVector3&)
{
}

void ASoundManager::SetListenerOrientation(const TVector3&, const TVector3&)
{
}

bool ASoundManager::SetVelocity(int, const TVector3&)
{
	return true;
}

bool ASoundManager::SetVolume(int, float)
{
	return true;
}

bool ASoundManager::SetPitch(int, float)
{
	return false;
}

bool ASoundManager::SetPaused(int, bool)
{
	return true;
}

bool ASoundManager::StopSound(int)
{
	return true;
}

int ASoundManager::GetSound(int) const
{
	return -1;
}

bool TSTDCALL ASoundManager::IsLoopingSample(int)
{
	return false;
}

int TSTDCALL ASoundManager::FindSampleByEnumName(const TPCString&)
{
	return -1;
}

int TSTDCALL ASoundManager::FindSampleByEnumName(const char*)
{
	return -1;
}

// The original also pauses the sounds that are playing, except the GUI's; we have no others.
void TSTDCALL ASoundManager::Pause(bool)
{
	++s_iPauseCount;
}

void TSTDCALL ASoundManager::UnPause(bool)
{
	if (s_iPauseCount > 0)
		--s_iPauseCount;
}

// TODO: only the GUI's sounds play so far, and those end by themselves.
void ASoundManager::StopAllSounds()
{
}

TObject* TSTDCALL ASoundManager::CreateObject()
{
	return new ASoundManager();
}

TObject* TSTDCALL ASoundManager::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) ASoundManager();
}

void TSTDCALL ASoundManager::InitialiseStatic()
{
}

void TSTDCALL ASoundManager::DeinitialiseStatic()
{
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

bool TSTDCALL ASoundManager::IsHardwareMode()
{
	return s_bUseHardware;
}

bool TSTDCALL ASoundManager::SetHardwareMode(bool isUsed)
{
	s_bUseHardware = isUsed;
	return true;
}
