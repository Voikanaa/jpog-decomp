#include "game/ASample.h"

#include "game/ASoundManager.h"
#include "game/FmodApi.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/time/THPTimer.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <initializer_list>

using Toshi::TCString;

namespace jpog
{

// What the samples need of ASoundManager.
struct SampleAccess
{
	static int GetPauseCount() { return ASoundManager::s_iPauseCount; }
	static void SetChannel(int channel, ASound::SFXID sound, int frequency)
	{
		ASoundManager::s_aChannels[channel & CHANNEL_INDEX_MASK] = {sound, channel, frequency};
	}
	// Starts the path of a sound with the folder of the game.
	static void StartPath()
	{
		ASoundManager::s_aSoundStringBuffer[0] = '\0';
		Append(ASoundManager::s_pFileSystem->GetPrefix());
		Append("\\");
	}
	static void Append(const char* text)
	{
		char* path = ASoundManager::s_aSoundStringBuffer;
		const std::size_t length = std::strlen(path);
		const std::size_t added = std::min(std::strlen(text), sizeof(ASoundManager::s_aSoundStringBuffer) - length - 1);
		std::memcpy(path + length, text, added);
		path[length + added] = '\0';
	}
};

} // namespace jpog

namespace
{

using jpog::SampleAccess;

constexpr unsigned int FORMAT = FSOUND_16BITS | FSOUND_MONO | FSOUND_SIGNED;
constexpr float MAX_VOLUME = 255.0f;
constexpr float FULL_DISTANCE = 10000.0f; // from here on a sound gets no quieter
constexpr const char* EXTENSION = ".wav";

struct SampleClass
{
	const char* directory;
	float volume; // the player's choice
};
SampleClass s_aClasses[ASample::CLASS_COUNT] = {{"", 1.0f},      {"Generic", 1.0f}, {"Dino", 1.0f},  {"GUI", 1.0f},
                                                {"World", 1.0f}, {"Voice", 0.5f},   {"People", 1.0f}};

// The voice that plays, or that waits because its channel wasn't free.
struct Voice
{
	FSOUND_STREAM* m_pStream = nullptr;
	bool m_bIsActive = false;
	int m_iPriority = -1;
	int m_iChannel = -1;
	ASound::SFXID m_eSound = ASound::SFX_NONE;
	float m_fEndTime = 0.0f;
};
Voice s_oVoice;
const char* s_szVoiceDirectory = nullptr;

constexpr int VOICE_CHANNEL_FREQUENCY = 11025;
constexpr float VOICE_BREAK = 1.0f; // seconds between voices, unless the next is more important

float GetTime()
{
	return jpog::GetGameKernel()->GetSystemTimer()->GetCurrent();
}

signed char TSTDCALL OnVoiceEnd(FSOUND_STREAM*, void*, int, void*)
{
	ASample::EndVoice();
	return 1;
}

bool StartVoice()
{
	s_oVoice.m_iChannel = FSOUND_Stream_PlayEx(s_oVoice.m_iChannel, s_oVoice.m_pStream, nullptr, 0);
	if (s_oVoice.m_iChannel == -1)
		return false;
	FSOUND_Stream_SetEndCallback(s_oVoice.m_pStream, OnVoiceEnd, nullptr);
	SampleAccess::SetChannel(s_oVoice.m_iChannel, s_oVoice.m_eSound, VOICE_CHANNEL_FREQUENCY);
	ASoundManager::GetInstance()->SetVolume(s_oVoice.m_iChannel, 1.0f);
	return true;
}

// A sound in memory, the same everywhere in the park.
class Sample2D : public ASample
{
public:
	explicit Sample2D(const jpog::SoundConfig& config) : ASample(config), m_uiMaxPlaying(config.m_uiMaxPlaying) {}

	bool Load(const char* section) override
	{
		if (m_pSample != nullptr)
			return false;
		LoadSample(section, (m_uiFlags & FLAG_LOOP) != 0 ? m_uiMode | FSOUND_LOOP_NORMAL : m_uiMode);
		if (m_pSample == nullptr)
			return false;
		m_uiFlags &= ~FLAG_UNLOADED;
		FSOUND_Sample_SetDefaults(m_pSample, -1, GetScaledVolume(), -1, m_uiPriority);
		SetUp();
		return true;
	}
	bool Unload() override
	{
		if (m_pSample != nullptr)
			FSOUND_Sample_Free(m_pSample);
		m_pSample = nullptr;
		return true;
	}
	int Play(unsigned int flags) override
	{
		if ((m_uiFlags & FLAG_UNLOADED) != 0 || m_pSample == nullptr)
			return -1;
		return FSOUND_PlaySoundEx(FSOUND_FREE, m_pSample, nullptr, StartsPaused(flags) ? 1 : 0);
	}
	int GetFrequency() const override
	{
		int frequency = 0;
		if (m_pSample != nullptr)
			FSOUND_Sample_GetDefaults(m_pSample, &frequency, nullptr, nullptr, nullptr);
		return frequency;
	}

protected:
	// What the kinds of samples set once they are loaded.
	virtual void SetUp()
	{
		if (m_uiMaxPlaying > 0)
			FSOUND_Sample_SetMaxPlaybacks(m_pSample, m_uiMaxPlaying);
	}

	unsigned int m_uiMode = FSOUND_HW2D | FORMAT;

private:
	// "NAME_SH1" shares the sample of "NAME".
	void LoadSample(const char* section, unsigned int mode)
	{
		const char* path = GetPath(section);
		const TCString name(m_sFileName.GetCString());
		ASample* shared = nullptr;
		if (name.Mid(name.Length() - 4, 3).CompareNoCase("_sh", -1) == 0)
		{
			const int base = ASoundManager::FindSampleByFilename(name.Mid(0, name.Length() - 4));
			if (base != -1)
				shared = ASoundManager::GetSample(base);
		}
		if (shared != nullptr && shared->m_pSample != nullptr)
		{
			m_pSample = shared->m_pSample;
			return;
		}
		m_pSample = FSOUND_Sample_Load(FSOUND_FREE, path, mode, 0);
		if (shared != nullptr)
			shared->m_pSample = m_pSample;
	}

	unsigned char m_uiMaxPlaying;
};

// A sound in memory at a place in the park.
class Sample3D : public Sample2D
{
public:
	explicit Sample3D(const jpog::SoundConfig& config)
	    : Sample2D(config), m_fMinDistance(config.m_fMinDistance), m_fMaxDistanceSq(config.m_fMaxDistanceSq)
	{
		m_uiMode = FSOUND_HW3D | FORMAT;
	}

	float GetMinDistance() const override { return m_fMinDistance; }
	float GetMaxDistanceSq() const override { return m_fMaxDistanceSq; }

protected:
	void SetUp() override { FSOUND_Sample_SetMinMaxDistance(m_pSample, m_fMinDistance, FULL_DISTANCE); }

private:
	float m_fMinDistance;
	float m_fMaxDistanceSq;
};

// A long sound that is read while it plays, once at a time.
class StreamedSample : public ASample
{
public:
	using ASample::ASample;

	bool Load(const char*) override { return true; }
	bool Unload() override
	{
		Stop();
		return true;
	}
	int Play(unsigned int flags) override
	{
		if (m_pStream == nullptr)
			Open();
		if (m_pStream == nullptr)
			return -1;
		return FSOUND_Stream_PlayEx(FSOUND_FREE, m_pStream, nullptr, StartsPaused(flags) ? 1 : 0);
	}
	void Stop() override
	{
		if (m_pStream != nullptr)
			FSOUND_Stream_Close(m_pStream);
		m_pStream = nullptr;
	}
	int GetFrequency() const override { return 44100; }

private:
	void Open()
	{
		const unsigned int loop = (m_uiFlags & FLAG_LOOP) != 0 ? FSOUND_LOOP_NORMAL : 0;
		m_pStream = FSOUND_Stream_OpenFile(GetPath(""), FSOUND_HW2D | loop, 0);
		if (m_pStream == nullptr)
			return;
		m_uiFlags &= ~FLAG_UNLOADED;
		FSOUND_Sample_SetMode(FSOUND_Stream_GetSample(m_pStream), FSOUND_HW2D);
	}

	FSOUND_STREAM* m_pStream = nullptr;
};

// Something that an advisor says, also streamed.
class VoiceSample : public ASample
{
public:
	explicit VoiceSample(const jpog::SoundConfig& config) : ASample(config)
	{
		m_uiVolume = 255; // that of the file doesn't count
	}

	bool Load(const char*) override { return true; }
	bool Unload() override
	{
		CloseStream();
		return true;
	}
	// A more important one interrupts the one that plays, and with FLAG_INTERRUPT any does. Else it returns the channel
	// of that one, as the original does: PlaySound then takes that for the channel of this one.
	int Play(unsigned int flags) override
	{
		if (SampleAccess::GetPauseCount() > 0 || m_eSound == s_oVoice.m_eSound)
			return -1;
		const float time = GetTime();
		const bool isUrgent = m_uiPriority > s_oVoice.m_iPriority || (flags & ASoundManager::FLAG_INTERRUPT) != 0;
		if (s_oVoice.m_iChannel != -1)
		{
			if (!isUrgent)
				return s_oVoice.m_iChannel;
			while (FSOUND_Stream_Close(s_oVoice.m_pStream) == 0)
			{
			}
			EndVoice();
			s_oVoice.m_pStream = nullptr;
		}
		else if (s_oVoice.m_pStream != nullptr || (!isUrgent && !(time - s_oVoice.m_fEndTime > VOICE_BREAK)))
			return s_oVoice.m_iChannel;

		s_oVoice.m_eSound = m_eSound;
		Open();
		if (s_oVoice.m_pStream == nullptr)
			return s_oVoice.m_iChannel;
		s_oVoice.m_bIsActive = true;
		s_oVoice.m_iPriority = m_uiPriority;
		StartVoice();
		return s_oVoice.m_iChannel;
	}
	void Stop() override
	{
		if (s_oVoice.m_pStream == nullptr)
			return;
		EndVoice();
		UpdateVoice();
	}
	int GetFrequency() const override { return 22050; }

	static void CloseStream()
	{
		if (s_oVoice.m_pStream != nullptr)
			FSOUND_Stream_Close(s_oVoice.m_pStream);
		s_oVoice.m_pStream = nullptr;
	}

private:
	void Open()
	{
		// The first three letters of the name are its folders.
		const TCString& name = m_sFileName.GetCString();
		const TCString folder = name.Mid(0, 2);
		const TCString subfolder = name.Mid(2, 1);
		SampleAccess::StartPath();
		for (const char* part : {s_szVoiceDirectory, "\\", folder.GetString(0), "\\", subfolder.GetString(0), "\\",
		                         name.GetString(0), EXTENSION})
			SampleAccess::Append(part);
		s_oVoice.m_pStream = FSOUND_Stream_OpenFile(ASoundManager::GetStringBuffer(), FSOUND_HW2D, 0);
		if (s_oVoice.m_pStream != nullptr && FSOUND_Stream_GetOpenState(s_oVoice.m_pStream) != FSOUND_STREAM_FAILED)
			m_uiFlags &= ~FLAG_UNLOADED;
	}
};

} // namespace

ASample::ASample(const jpog::SoundConfig& config)
    : m_uiFlags(config.m_uiFlags), m_sFileName(config.m_sFileName), m_eClass(CLASS_NONE),
      m_uiSamples(config.m_uiSamples), m_uiPriority(config.m_uiPriority), m_uiVolume(config.m_uiVolume),
      m_eSound(config.m_eSound)
{
	for (int i = CLASS_GENERIC; i < CLASS_COUNT; ++i)
		if (config.m_sDirectory.GetCString() == s_aClasses[i].directory)
			m_eClass = static_cast<SAMPLECLASS>(i);
}

ASample::~ASample() = default;

void ASample::Stop()
{
}

void ASample::SetPaused(int channel, bool isPaused)
{
	if (isPaused)
	{
		if ((m_uiFlags & FLAG_2D) != 0)
			return;
		m_uiFlags |= FLAG_PAUSED;
		FSOUND_SetPaused(channel, 1);
		return;
	}
	m_uiFlags &= ~FLAG_PAUSED;
	if (SampleAccess::GetPauseCount() <= 0 || m_eClass == CLASS_GUI)
		FSOUND_SetPaused(channel, 0);
}

void ASample::SetVolume(int channel, float volume)
{
	const float scaled = static_cast<float>(static_cast<unsigned char>(GetScaledVolume())) * volume;
	FSOUND_SetVolume(channel, static_cast<int>(scaled > MAX_VOLUME ? MAX_VOLUME : scaled));
}

float ASample::GetMinDistance() const
{
	return 0.0f;
}

float ASample::GetMaxDistanceSq() const
{
	return 0.0f;
}

int ASample::GetScaledVolume() const
{
	return static_cast<int>(static_cast<float>(m_uiVolume) * s_aClasses[m_eClass].volume);
}

const char* ASample::GetPath(const char* section) const
{
	SampleAccess::StartPath();
	for (const char* part : {"Data\\Sound\\", s_aClasses[m_eClass].directory, "\\"})
		SampleAccess::Append(part);
	if (section[0] != '\0')
	{
		SampleAccess::Append(section);
		SampleAccess::Append("\\");
	}
	SampleAccess::Append(m_sFileName.GetCString());
	SampleAccess::Append(EXTENSION);
	return ASoundManager::GetStringBuffer();
}

bool ASample::StartsPaused(unsigned int flags)
{
	if ((flags & ASoundManager::FLAG_START_PAUSED) == 0)
	{
		const bool isGui = m_eClass == CLASS_GUI && (m_uiFlags & (FLAG_2D | FLAG_STREAMED)) == FLAG_2D;
		return SampleAccess::GetPauseCount() > 0 && !isGui;
	}
	m_uiFlags |= FLAG_PAUSED;
	return true;
}

ASound::SFXID ASample::PickSound(int sound) const
{
	if (sound >= 0 && m_uiSamples > 1)
		sound += jpog::GetGameRandom().GetInt(m_uiSamples);
	return static_cast<ASound::SFXID>(sound);
}

ASample* ASample::Create(const jpog::SoundConfig& config)
{
	if ((config.m_uiFlags & FLAG_STREAMED) != 0)
	{
		if (config.m_sDirectory.GetCString() == s_aClasses[CLASS_VOICE].directory)
			return new VoiceSample(config);
		return new StreamedSample(config);
	}
	if ((config.m_uiFlags & FLAG_2D) != 0)
		return new Sample2D(config);
	return new Sample3D(config);
}

const char* ASample::GetDirectory(SAMPLECLASS sampleClass)
{
	return s_aClasses[sampleClass].directory;
}

float ASample::GetClassVolume(SAMPLECLASS sampleClass)
{
	return s_aClasses[sampleClass].volume;
}

void ASample::SetClassVolume(SAMPLECLASS sampleClass, float volume)
{
	s_aClasses[sampleClass].volume = volume;
}

void ASample::EndVoice()
{
	s_oVoice.m_bIsActive = false;
	s_oVoice.m_iChannel = -1;
	s_oVoice.m_eSound = ASound::SFX_NONE;
	s_oVoice.m_fEndTime = GetTime();
}

void ASample::UpdateVoice()
{
	if (s_oVoice.m_pStream == nullptr)
		return;
	if (!s_oVoice.m_bIsActive)
	{
		if (FSOUND_Stream_Close(s_oVoice.m_pStream) != 0)
			s_oVoice.m_pStream = nullptr;
	}
	else if (SampleAccess::GetPauseCount() > 0)
	{
		if (FSOUND_Stream_Close(s_oVoice.m_pStream) == 0)
			return;
		EndVoice();
		s_oVoice.m_pStream = nullptr;
	}
	else if (s_oVoice.m_iChannel == -1)
		StartVoice();
}

bool ASample::IsVoiceWaiting()
{
	return s_oVoice.m_pStream != nullptr && s_oVoice.m_iChannel == -1;
}

void ASample::SetVoiceDirectory(const char* directory)
{
	s_szVoiceDirectory = directory;
}
