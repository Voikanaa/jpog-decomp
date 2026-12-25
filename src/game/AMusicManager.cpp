#include "game/AMusicManager.h"

#include "game/AOptions.h"
#include "game/ASoundManager.h"
#include "game/FmodApi.h"
#include "game/ParkState.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <utility>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TTask;

JPOG_DEFINE_CLASS(AMusicManager, TTask)

namespace
{

constexpr int NO_TRACK = AMusic::MUSICID_NONE;
constexpr int NO_CHANNEL = -1;
constexpr const char* VOLUME_OPTION = "MusicVolume";

// How the original turns numbers into volumes.
unsigned char ToByte(float value)
{
	return static_cast<unsigned char>(static_cast<long long>(value));
}

} // namespace

struct jpog::MusicTracks
{
	static void Start(AMusicManager& music); // tries again in the next update if FMOD isn't ready
	static int TakeNext(AMusicManager& music);
	static int GetFullVolume(const AMusicManager& music); // of the current one
};

AMusicManager* AMusicManager::s_pInstance;
AMusicManager::AMusicAttrib AMusicManager::s_aMusicAttribs[TRACK_COUNT];
const char* const AMusicManager::s_sDefMusicDir = "Data\\Music\\";
const int AMusicManager::s_ciSilenceFrequency = 25;
const int AMusicManager::s_ciSilenceMin = 120;
const int AMusicManager::s_ciSilenceMax = 180;
const float AMusicManager::s_cfFadeLength = 0.25f;
const float AMusicManager::s_cfPauseFadeOut = 1.0f;
const float AMusicManager::s_cfPauseFadeIn = 1.5f;
const float AMusicManager::s_cfMusicRearVolume = 0.75f;

AMusicManager::AMusicManager()
{
	Initialise();
	s_pInstance = this;
}

AMusicManager::~AMusicManager()
{
	if (s_pInstance == this) // the original leaves it
		s_pInstance = nullptr;
}

void AMusicManager::Initialise()
{
	m_pStream = nullptr;
	m_uiFlags = MODE_STOPPED;
	m_iCurrent = NO_TRACK;
	m_iNext = NO_TRACK;
	m_iAmbient = -1;
	m_iAmbientResume = NO_TRACK;
	m_iChannel = NO_CHANNEL;
	m_fTime = 0.0f;
	m_fFadeRate = 0.0f; // the original leaves it undefined
	m_fFadeLength = 0.0f;
	m_fSilence = 0.0f;
	m_iStreamCount = 0;
}

AMusicManager* TSTDCALL AMusicManager::GetInstance()
{
	return s_pInstance;
}

bool AMusicManager::OnCreate()
{
	m_oOptionLoadListener.Connect(AOptions::GetOptions()->GetOptionLoadEmitter(), this, OnOptionLoad, 0);
	LoadMusicConfig("local:Data/Music/Music.ini");
	m_iAmbientCount = 0;
	while (m_iAmbientCount < TRACK_COUNT - 1 && s_aMusicAttribs[m_iAmbientCount].m_iType == 0)
		++m_iAmbientCount;
	delete[] m_piAmbientOrder;
	m_piAmbientOrder = new int[static_cast<unsigned int>(m_iAmbientCount)];
	CreateAmbientLoop();
	return TTask::OnCreate();
}

void AMusicManager::OnDestroy()
{
	m_oOptionLoadListener.Disconnect();
	delete[] m_piAmbientOrder;
	m_piAmbientOrder = nullptr;
	m_iAmbientCount = 0;
	CloseStream(m_pStream);
	TTask::OnDestroy();
}

bool TSTDCALL AMusicManager::OnOptionLoad(AMusicManager* manager, AOptions* options, AOptionLoadEvent*)
{
	manager->DeserialiseOptions(*options);
	manager->SerialiseOptions(*options); // the options have it from now on
	return true;
}

bool AMusicManager::SerialiseOptions(AOptions& options)
{
	options.PutOption(VOLUME_OPTION, m_fMasterVolume);
	return true;
}

bool AMusicManager::DeserialiseOptions(AOptions& options)
{
	float volume = m_fMasterVolume; // undefined in the original
	options.GetOption(VOLUME_OPTION, volume);
	SetMasterVolume(volume);
	return true;
}

// Every entry of the file counts as a track.
bool AMusicManager::LoadMusicConfig(const char* file)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(TCString(file), properties))
		return false;
	Toshi::TCStringPool& strings = *TSystem::GetCStringPool();
	const TPCString music = strings.Get("Music");
	const TPCString filename = strings.Get("filename");
	const TPCString type = strings.Get("type");
	const TPCString volume = strings.Get("volume");
	const TPCString priority = strings.Get("priority");
	const TPCString flags = strings.Get("flags");
	int track = 0;
	for (auto it = properties.Begin(); it != properties.End(); ++it, ++track)
	{
		if (track >= TRACK_COUNT) // the original writes beyond the array
			break;
		if (it->GetName().GetName() != music)
			continue;
		const PProperties& entry = *it->GetValue()->GetProperties();
		AMusicAttrib& attributes = s_aMusicAttribs[track];
		if (const PPropertyValue* value = entry.GetProperty(filename))
			attributes.m_sFilename = value->GetTPCString();
		if (const PPropertyValue* value = entry.GetProperty(type))
			attributes.m_iType = value->GetInteger();
		if (const PPropertyValue* value = entry.GetProperty(volume))
		{
			if (value->GetType() == PPropertyValue::TYPE_FLOAT)
				attributes.m_ucVolume = ToByte(value->GetFloat() * 255.0f);
			else if (value->GetType() == PPropertyValue::TYPE_INT)
				attributes.m_ucVolume = ToByte(static_cast<float>(value->GetInteger()) * 255.0f);
			attributes.m_ucVolume = ToByte(static_cast<float>(attributes.m_ucVolume) * 0.5f);
		}
		if (const PPropertyValue* value = entry.GetProperty(priority))
			attributes.m_ucPriority = static_cast<unsigned char>(value->GetInteger());
		if (const PPropertyValue* value = entry.GetProperty(flags))
		{
			if (value->GetType() == PPropertyValue::TYPE_UINT32)
				attributes.m_uiFlags = value->GetUINT32();
			else if (value->GetType() == PPropertyValue::TYPE_INT)
				attributes.m_uiFlags = static_cast<unsigned int>(value->GetInteger());
		}
	}
	return true;
}

void AMusicManager::CreateAmbientLoop()
{
	if (m_iAmbientCount <= 0)
		return; // the original still draws random numbers
	for (int i = 0; i < m_iAmbientCount; ++i)
		m_piAmbientOrder[i] = i;
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (int i = 0; i < 100; ++i)
	{
		const int first = random.GetInt(m_iAmbientCount);
		const int second = random.GetInt(m_iAmbientCount);
		std::swap(m_piAmbientOrder[first], m_piAmbientOrder[second]);
	}
}

int AMusicManager::SelectNextAmbient()
{
	if (m_iAmbientCount <= 0)
		return NO_TRACK; // the original reads in front of the order
	int place = m_iAmbient + 1;
	while (place < m_iAmbientCount &&
	       (s_aMusicAttribs[m_piAmbientOrder[place]].m_uiFlags & AMusicAttrib::FLAG_DISABLED) != 0)
		++place;
	if (place >= m_iAmbientCount)
	{
		CreateAmbientLoop();
		place = 0;
	}
	m_iAmbient = place;
	return m_piAmbientOrder[place];
}

FSOUND_STREAM* AMusicManager::OpenStream(int track, bool isLooped, bool)
{
	unsigned int mode = FSOUND_HW2D;
	if (isLooped || (s_aMusicAttribs[track].m_uiFlags & AMusicAttrib::FLAG_LOOP) != 0)
	{
		m_uiFlags |= FLAG_LOOP;
		mode |= FSOUND_LOOP_NORMAL;
	}
	TCString path = Toshi::TFileManager::GetFileManager()->FindFileSystem(TCString("local"))->GetPrefix();
	path += "\\";
	path += s_sDefMusicDir;
	path += s_aMusicAttribs[track].m_sFilename.GetCString();
	path += ".ogg";
	FSOUND_STREAM* stream = FSOUND_Stream_OpenFile(path.GetString(0), mode, 0);
	if (stream)
		++m_iStreamCount;
	return stream;
}

void AMusicManager::CloseStream(FSOUND_STREAM*)
{
	m_iCurrent = NO_TRACK;
	if (!m_pStream)
		return;
	SetSurroundLevels(0);
	if (!FSOUND_Stream_Close(m_pStream))
		return;
	m_pStream = nullptr;
	m_iChannel = NO_CHANNEL;
	--m_iStreamCount;
}

void jpog::MusicTracks::Start(AMusicManager& music)
{
	music.m_iChannel = FSOUND_Stream_PlayEx(FSOUND_FREE, music.m_pStream, nullptr, ASoundManager::IsPaused() ? 1 : 0);
	if (music.m_iChannel == NO_CHANNEL)
		return;
	music.SetSurroundLevels(0);
	if ((music.m_uiFlags & AMusicManager::MODE_AMBIENT) == 0)
		return;
	if (music.m_iAmbientResume == NO_TRACK)
	{
		music.m_iNext = music.SelectNextAmbient();
		return;
	}
	music.m_iNext = music.m_iAmbientResume;
	music.m_iAmbientResume = NO_TRACK;
}

int jpog::MusicTracks::GetFullVolume(const AMusicManager& music)
{
	return ToByte(static_cast<float>(AMusicManager::s_aMusicAttribs[music.m_iCurrent].m_ucVolume) *
	              music.m_fMasterVolume);
}

int jpog::MusicTracks::TakeNext(AMusicManager& music)
{
	int next = music.m_iNext;
	if (next == NO_TRACK && (music.m_uiFlags & AMusicManager::MODE_AMBIENT) != 0)
		next = music.SelectNextAmbient();
	music.m_iNext = NO_TRACK;
	return next;
}

bool AMusicManager::OnUpdate(float deltaTime)
{
	if (m_pStream && m_iCurrent == NO_TRACK)
	{
		if (FSOUND_Stream_Close(m_pStream))
		{
			m_pStream = nullptr;
			m_iChannel = NO_CHANNEL;
			--m_iStreamCount;
		}
		return TTask::OnUpdate(deltaTime);
	}
	if (m_pStream && m_iChannel == NO_CHANNEL)
	{
		jpog::MusicTracks::Start(*this);
		return TTask::OnUpdate(deltaTime);
	}

	if ((m_uiFlags & MODE_FADE_OUT) != 0)
		ModeFadeOut(deltaTime);
	else if ((m_uiFlags & MODE_STOPPED) != 0)
		ModeStopped(deltaTime);
	else if ((m_uiFlags & MODE_PAUSED) != 0)
		ModePaused(deltaTime);
	else if ((m_uiFlags & MODE_SILENT) != 0)
		ModeSilent(deltaTime);
	else if ((m_uiFlags & MODE_FADE_IN) != 0)
		ModeFadeIn(deltaTime);
	else if ((m_uiFlags & MODE_NORMAL) != 0)
		ModeNormal(deltaTime);
	return TTask::OnUpdate(deltaTime);
}

void AMusicManager::PlayTrack(AMusic::MUSICID track, unsigned int flags, float fadeLength, bool interrupts)
{
	const AMusicAttrib& attributes = s_aMusicAttribs[track];
	if ((attributes.m_uiFlags & AMusicAttrib::FLAG_DISABLED) != 0)
		return;
	if ((m_uiFlags & MODE_AMBIENT) != 0)
	{
		const int ambient = m_iNext == NO_TRACK ? SelectNextAmbient() : m_iNext;
		if (m_iAmbientResume == NO_TRACK)
			m_iAmbientResume = ambient;
		m_uiFlags &= ~static_cast<unsigned int>(MODE_AMBIENT);
	}
	m_iNext = track;
	if (!interrupts)
		return;
	if (m_iCurrent != NO_TRACK && attributes.m_ucPriority <= s_aMusicAttribs[m_iCurrent].m_ucPriority)
		return;
	m_uiFlags = (m_uiFlags | flags) & ~static_cast<unsigned int>(MODE_STOPPED | MODE_SILENT);
	SetMode(MODE_FADE_OUT, fadeLength);
}

void AMusicManager::EndCurrentTrack()
{
	SetMode(MODE_FADE_OUT, 1.5f);
}

void AMusicManager::StopAllMusic(float)
{
	m_uiFlags = MODE_STOPPED;
	CloseStream(m_pStream);
	m_iNext = NO_TRACK;
	m_iAmbient = -1;
	m_iAmbientResume = NO_TRACK;
	FSOUND_Update();
}

void AMusicManager::PauseTrack()
{
	m_uiFlags |= MODE_PAUSED;
	if (m_iChannel != NO_CHANNEL)
		SetMode(MODE_PAUSED, s_cfPauseFadeOut);
}

void AMusicManager::ResumeTrack()
{
	m_uiFlags &= ~static_cast<unsigned int>(MODE_PAUSED);
	if (m_iChannel == NO_CHANNEL)
		return;
	FSOUND_SetPaused(m_iChannel, 0);
	SetMode(MODE_FADE_IN, s_cfPauseFadeIn);
}

void AMusicManager::StartAmbientLoop()
{
	m_uiFlags = (m_uiFlags | MODE_AMBIENT) & ~static_cast<unsigned int>(MODE_STOPPED);
	if (m_iAmbientCount <= 0)
		return;
	m_iNext = SelectNextAmbient();
	if (m_iCurrent == NO_TRACK)
		SetMode(MODE_SILENT, s_cfFadeLength);
	else
		SetMode(MODE_FADE_OUT, 1.0f);
}

AMusic::MUSICID AMusicManager::GetCurrentTrack()
{
	return static_cast<AMusic::MUSICID>(m_iCurrent);
}

float AMusicManager::GetTimeLeft() const
{
	return m_fTime;
}

bool AMusicManager::IsReadyForMovie()
{
	return !m_pStream || m_iChannel != NO_CHANNEL;
}

float AMusicManager::GetMasterVolume()
{
	return m_fMasterVolume;
}

void AMusicManager::SetMasterVolume(float volume)
{
	m_fMasterVolume = volume;
	if (m_iCurrent != NO_TRACK && m_iChannel != NO_CHANNEL)
		SetSurroundLevels(jpog::MusicTracks::GetFullVolume(*this));
}

void AMusicManager::SetSurroundLevels(int volume)
{
	if (m_iChannel != NO_CHANNEL)
		FSOUND_SetVolume(m_iChannel, volume);
}

void AMusicManager::SetMode(MUSICMODE mode, float length)
{
	m_uiFlags |= mode;
	switch (mode)
	{
	case MODE_STOPPED:
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_LOOP);
		m_iNext = NO_TRACK;
		if (m_iCurrent != NO_TRACK)
			SetMode(MODE_FADE_OUT, length);
		break;
	case MODE_PAUSED:
		SetMode(MODE_FADE_OUT, length);
		break;
	case MODE_SILENT:
	{
		m_iCurrent = NO_TRACK;
		m_iChannel = NO_CHANNEL;
		Toshi::TRandom random; // a copy: the game's stays as it is
		random = jpog::GetGameRandom();
		m_fSilence = static_cast<float>(s_ciSilenceMin);
		if (random.GetInt(100) < s_ciSilenceFrequency)
			m_fSilence = static_cast<float>(random.GetInt(s_ciSilenceMin, s_ciSilenceMax));
		break;
	}
	case MODE_NORMAL:
		m_fTime = static_cast<float>(FSOUND_Stream_GetLengthMs(m_pStream));
		m_fTime = (-static_cast<float>(FSOUND_Stream_GetTime(m_pStream)) + m_fTime) / 1000.0f;
		break;
	case MODE_FADE_OUT:
		if (m_iChannel != NO_CHANNEL && (m_uiFlags & MODE_PAUSED) == 0)
			m_uiFlags &= ~static_cast<unsigned int>(FLAG_LOOP);
		m_fTime = length;
		m_fFadeRate = 1.0f / length;
		break;
	case MODE_FADE_IN:
	{
		m_uiFlags &= ~static_cast<unsigned int>(MODE_FADE_OUT);
		if (m_pStream)
		{
			SetSurroundLevels(0);
		}
		else
		{
			if (m_iCurrent != NO_TRACK)
				m_pStream = OpenStream(m_iCurrent, (m_uiFlags & FLAG_LOOP) != 0, true);
			if (m_pStream)
				jpog::MusicTracks::Start(*this);
			else
				SetMode(MODE_SILENT, s_cfFadeLength);
		}
		const int trackLength = FSOUND_Stream_GetLengthMs(m_pStream);
		const int time = FSOUND_Stream_GetTime(m_pStream);
		const float timeLeft = (static_cast<float>(trackLength) + -static_cast<float>(time)) / 1000.0f;
		m_fFadeLength = length > timeLeft ? timeLeft : length;
		m_fFadeRate = 1.0f / m_fFadeLength;
		m_fTime = 0.0f;
		break;
	}
	default:
		break;
	}
}

void AMusicManager::ModeStopped(float)
{
}

void AMusicManager::ModePaused(float)
{
}

void AMusicManager::ModeSilent(float deltaTime)
{
	if (m_fSilence > deltaTime)
	{
		m_fSilence = m_fSilence + -deltaTime;
		return;
	}
	m_iCurrent = jpog::MusicTracks::TakeNext(*this);
	m_uiFlags &= ~static_cast<unsigned int>(MODE_SILENT);
	SetMode(MODE_FADE_IN, s_cfFadeLength);
}

// Until the track has to fade out.
void AMusicManager::ModeNormal(float deltaTime)
{
	if (m_iChannel == NO_CHANNEL)
		return;
	m_fTime = -deltaTime + m_fTime;
	if ((m_uiFlags & FLAG_LOOP) != 0)
	{
		if (m_fTime < 0.0f)
			SetMode(MODE_NORMAL, s_cfFadeLength);
		return;
	}
	if (m_fTime > s_cfFadeLength)
		return;
	m_uiFlags &= ~static_cast<unsigned int>(MODE_NORMAL);
	SetMode(m_iNext == NO_TRACK ? MODE_STOPPED : MODE_FADE_OUT, s_cfFadeLength);
}

void AMusicManager::ModeFadeOut(float deltaTime)
{
	m_fTime = -deltaTime + m_fTime;
	if (m_iChannel == NO_CHANNEL)
	{
		m_uiFlags &= ~static_cast<unsigned int>(MODE_FADE_OUT);
		if ((m_uiFlags & MODE_PAUSED) != 0)
			return;
		m_iCurrent = jpog::MusicTracks::TakeNext(*this);
		SetMode(m_iCurrent == NO_TRACK ? MODE_STOPPED : MODE_FADE_IN, s_cfFadeLength);
		return;
	}
	if (m_fTime > 0.0f)
	{
		SetSurroundLevels(
		    static_cast<int>(m_fTime * static_cast<float>(jpog::MusicTracks::GetFullVolume(*this)) * m_fFadeRate));
		return;
	}

	m_uiFlags &= ~static_cast<unsigned int>(MODE_FADE_OUT);
	if ((m_uiFlags & MODE_PAUSED) != 0)
	{
		FSOUND_SetPaused(m_iChannel, 1);
		return;
	}
	CloseStream(m_pStream);
	if ((m_uiFlags & MODE_STOPPED) != 0)
		return;
	if ((m_uiFlags & MODE_AMBIENT) != 0 || m_iNext == NO_TRACK)
	{
		SetMode(MODE_SILENT, s_cfFadeLength);
		return;
	}
	m_iCurrent = jpog::MusicTracks::TakeNext(*this);
	SetMode(MODE_FADE_IN, s_cfFadeLength);
}

void AMusicManager::ModeFadeIn(float deltaTime)
{
	m_fTime = m_fTime + deltaTime;
	if (m_iChannel == NO_CHANNEL)
	{
		m_uiFlags &= ~static_cast<unsigned int>(MODE_FADE_IN);
		SetMode(MODE_STOPPED, s_cfFadeLength);
		return;
	}
	const int volume = jpog::MusicTracks::GetFullVolume(*this);
	if (m_fTime <= m_fFadeLength)
	{
		SetSurroundLevels(static_cast<int>(m_fTime * m_fFadeRate * static_cast<float>(volume)));
		return;
	}
	m_uiFlags &= ~static_cast<unsigned int>(MODE_FADE_IN);
	if ((m_uiFlags & FLAG_AMBIENT_AFTER) != 0)
	{
		m_uiFlags = (m_uiFlags & ~static_cast<unsigned int>(FLAG_AMBIENT_AFTER)) | MODE_AMBIENT;
		m_iNext = m_iAmbientResume;
		m_iAmbientResume = NO_TRACK;
	}
	SetMode(MODE_NORMAL, s_cfFadeLength);
	FSOUND_SetPaused(m_iChannel, 0);
	SetSurroundLevels(volume);
}
