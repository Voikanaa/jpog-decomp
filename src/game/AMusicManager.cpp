#include "game/AMusicManager.h"

#include "game/AOptions.h"
#include "game/ASoundManager.h"
#include "game/FmodApi.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <algorithm>
#include <new>

using namespace Toshi;

namespace
{

constexpr int kFlagDisabled = 1;
constexpr int kFlagLoop = 2;

const PPropertyValue* Find(const PProperties& properties, const char* name)
{
	return properties.GetProperty(TSystem::GetCStringPool()->Get(name));
}

} // namespace

// The version is assumed, as for the placeholder tasks (ASystemTasks.h).
TClass AMusicManager::m_sClass("AMusicManager", &TTask::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                               DeinitialiseStatic, 0x10000);

AMusicManager* AMusicManager::s_pInstance;

AMusicManager::AMusicManager()
{
	s_pInstance = this;
}

TClass& AMusicManager::GetClass() const
{
	return m_sClass;
}

bool AMusicManager::OnCreate()
{
	AOptions* options = AOptions::GetOptions();
	m_oOptionLoadListener.Connect(options->GetOptionLoadEmitter(), this, OnOptionLoad, 0);
	options->GetOption("MusicVolume", m_fMasterVolume);
	LoadMusicConfig("Data/Music/Music.ini");
	return TTask::OnCreate();
}

void AMusicManager::OnDestroy()
{
	m_oOptionLoadListener.Disconnect();
	CloseStream();
	s_pInstance = nullptr;
	TTask::OnDestroy();
}

bool TSTDCALL AMusicManager::OnOptionLoad(AMusicManager* manager, AOptions* options, AOptionLoadEvent*)
{
	float volume = manager->m_fMasterVolume;
	options->GetOption("MusicVolume", volume);
	manager->SetMasterVolume(volume);
	options->PutOption("MusicVolume", volume);
	return true;
}

bool AMusicManager::LoadMusicConfig(const char* file)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(TCString(file), properties))
		return false;
	for (auto it = properties.Begin(); it != properties.End(); ++it)
	{
		// Every entry counts, as the tracks are known by their place in the file.
		Track& track = m_aTracks.emplace_back();
		if (!(*it->GetName().GetName() == "Music"))
			continue;
		const PProperties& entry = *it->GetValue()->GetProperties();
		if (const PPropertyValue* filename = Find(entry, "filename"))
			track.oFilename = *filename->GetTPCString();
		if (const PPropertyValue* volume = Find(entry, "volume"))
			track.iVolume = static_cast<int>(volume->GetFloat() * 255.0f + 0.5f);
		if (const PPropertyValue* priority = Find(entry, "priority"))
			track.iPriority = priority->GetInteger();
		if (const PPropertyValue* flags = Find(entry, "flags"))
			track.iFlags = flags->GetInteger();
	}
	return true;
}

void AMusicManager::PlayTrack(int track, float fadeLength)
{
	if (track < 0 || track >= static_cast<int>(m_aTracks.size()) || (m_aTracks[track].iFlags & kFlagDisabled) != 0)
		return;
	m_iNext = track;
	if (m_iCurrent == NO_TRACK || m_aTracks[m_iCurrent].iPriority < m_aTracks[track].iPriority)
		FadeOut(fadeLength);
}

void AMusicManager::StopAllMusic()
{
	CloseStream();
	m_eMode = Mode::Stopped;
	m_iNext = NO_TRACK;
}

void AMusicManager::SetMasterVolume(float volume)
{
	m_fMasterVolume = volume;
	if (m_eMode == Mode::Normal)
		SetVolume(1.0f);
}

bool AMusicManager::OnUpdate(float deltaTime)
{
	if (m_pStream != nullptr && m_iChannel == -1)
	{
		PlayStream();
		return true;
	}
	m_fTime += deltaTime;
	switch (m_eMode)
	{
	case Mode::Stopped:
		break;
	case Mode::FadeOut:
		if (m_iChannel == -1 || m_fTime >= m_fFadeLength)
			StartNextTrack();
		else
			SetVolume(1.0f - m_fTime / m_fFadeLength);
		break;
	case Mode::FadeIn:
		if (m_fTime > m_fFadeLength)
		{
			m_eMode = Mode::Normal;
			// The channel starts paused while the sounds are paused.
			FSOUND_SetPaused(m_iChannel, 0);
			SetVolume(1.0f);
		}
		else
			SetVolume(m_fTime / m_fFadeLength);
		break;
	case Mode::Normal:
		if ((m_aTracks[m_iCurrent].iFlags & kFlagLoop) == 0 && GetTimeLeft() <= FADE_LENGTH)
			FadeOut(FADE_LENGTH);
		break;
	}
	return true;
}

void AMusicManager::FadeOut(float length)
{
	m_eMode = Mode::FadeOut;
	m_fTime = 0.0f;
	m_fFadeLength = length;
}

void AMusicManager::StartNextTrack()
{
	CloseStream();
	m_eMode = Mode::Stopped;
	if (m_iNext == NO_TRACK)
		return;
	const Track& track = m_aTracks[m_iNext];
	TCString path;
	path.Format("Data\\Music\\%s.ogg", static_cast<const char*>(track.oFilename));
	const unsigned int loop = (track.iFlags & kFlagLoop) != 0 ? FSOUND_LOOP_NORMAL : 0;
	m_pStream = FSOUND_Stream_OpenFile(path, FSOUND_HW2D | loop, 0);
	if (m_pStream != nullptr)
	{
		m_iCurrent = m_iNext;
		m_eMode = Mode::FadeIn;
		m_fTime = 0.0f;
		m_fFadeLength = FADE_LENGTH;
		PlayStream();
	}
	m_iNext = NO_TRACK;
}

void AMusicManager::PlayStream()
{
	m_iChannel = FSOUND_Stream_PlayEx(FSOUND_FREE, m_pStream, nullptr, ASoundManager::IsPaused() ? 1 : 0);
	SetVolume(0.0f);
}

void AMusicManager::CloseStream()
{
	if (m_pStream != nullptr)
		FSOUND_Stream_Close(m_pStream);
	m_pStream = nullptr;
	m_iChannel = -1;
	m_iCurrent = NO_TRACK;
}

void AMusicManager::SetVolume(float fade)
{
	if (m_iChannel != -1)
		FSOUND_SetVolume(m_iChannel,
		                 static_cast<int>(static_cast<float>(m_aTracks[m_iCurrent].iVolume) * m_fMasterVolume * fade));
}

float AMusicManager::GetTimeLeft() const
{
	return static_cast<float>(FSOUND_Stream_GetLengthMs(m_pStream) - FSOUND_Stream_GetTime(m_pStream)) / 1000.0f;
}

TObject* TSTDCALL AMusicManager::CreateObject()
{
	return new AMusicManager();
}

TObject* TSTDCALL AMusicManager::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AMusicManager();
}

void TSTDCALL AMusicManager::InitialiseStatic()
{
}

void TSTDCALL AMusicManager::DeinitialiseStatic()
{
}
