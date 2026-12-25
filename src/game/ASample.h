#pragma once

#include "game/ASound.h"
#include "toshi/kernel/strings/TCStringPool.h"

struct FSOUND_SAMPLE;

namespace jpog
{

// A block of `Sound.ini`.
struct SoundConfig
{
	ASound::SFXID m_eSound = ASound::SFX_NONE;
	Toshi::TPCString m_sDirectory;
	unsigned int m_uiFlags = 0;
	Toshi::TPCString m_sFileName;
	unsigned char m_uiSamples = 0;
	unsigned char m_uiPriority = 0;
	unsigned char m_uiVolume = 0; // 0 to 255
	unsigned char m_uiMaxPlaying = 0;
	float m_fMinDistance = 0.0f;
	float m_fMaxDistanceSq = 0.0f;
};

} // namespace jpog

// A sound file, or some with numbers after each other of which one plays at random (SimJP.exe). The original doesn't
// export its functions, so the names are ours.
class ASample
{
public:
	enum SAMPLECLASS : int
	{
		CLASS_NONE,
		CLASS_GENERIC,
		CLASS_DINO,
		CLASS_GUI,
		CLASS_WORLD,
		CLASS_VOICE,
		CLASS_PEOPLE,
		CLASS_COUNT
	};
	enum : unsigned int // the low ones are from `Sound.ini`
	{
		FLAG_LOOP = 1,
		FLAG_STREAMED = 2,
		FLAG_UNLOADED = 4,
		FLAG_2D = 8,
		FLAG_PAUSED = 0x800 // by its owner, so UnPause leaves it alone
	};

	explicit ASample(const jpog::SoundConfig& config);
	virtual ~ASample();
	ASample(const ASample&) = delete;
	ASample& operator=(const ASample&) = delete;

	// `section` is a directory in that of the class.
	virtual bool Load(const char* section) = 0;
	virtual bool Unload() = 0;
	// Starts it on a free channel, which it returns, or -1.
	virtual int Play(unsigned int flags) = 0;
	virtual void Stop();
	virtual void SetPaused(int channel, bool isPaused);
	void SetVolume(int channel, float volume); // of the sample's own
	virtual int GetFrequency() const = 0;
	virtual float GetMinDistance() const;
	virtual float GetMaxDistanceSq() const;

	// The place of the sound, or one of those after it at random.
	ASound::SFXID PickSound(int sound) const;

	static ASample* Create(const jpog::SoundConfig& config);
	static const char* GetDirectory(SAMPLECLASS sampleClass);
	static float GetClassVolume(SAMPLECLASS sampleClass);
	static void SetClassVolume(SAMPLECLASS sampleClass, float volume);

	// The voices, one at a time.
	static void EndVoice();
	static void UpdateVoice(); // starts the one that waits, closes one that has ended
	static bool IsVoiceWaiting();
	static void SetVoiceDirectory(const char* directory);

	unsigned int m_uiFlags;
	Toshi::TPCString m_sFileName;
	SAMPLECLASS m_eClass;
	unsigned char m_uiSamples;
	unsigned char m_uiPriority;
	unsigned char m_uiVolume;           // 0 to 255
	FSOUND_SAMPLE* m_pSample = nullptr; // null for streams

protected:
	int GetScaledVolume() const; // with that of the class
	const char* GetPath(const char* section) const;
	// Like SetPaused's: only the GUI's sounds play while the game is paused.
	bool StartsPaused(unsigned int flags);

	ASound::SFXID m_eSound;
};
