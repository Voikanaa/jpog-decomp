#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/ASample.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TMap.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AMusicManager;
class AOptionLoadEvent;
class AOptions;

namespace Toshi
{
class TFileSystem;
}

namespace jpog
{
struct SampleAccess;                      // ASample's way to the channels
constexpr int CHANNEL_INDEX_MASK = 0xFFF; // the rest of a channel counts how often it was used
} // namespace jpog

// Plays the game's sounds with FMOD (SimJP.exe), a task under ARootTask. `Data/Sound/Sound.ini` has them all; the files
// are loaded by sections, which are directories. AMusicManager is its child.
class ASoundManager : public Toshi::TTask
{
public:
	enum VOICE : int;     // which advisor speaks
	enum VOICETYPE : int; // what about
	enum : unsigned int   // of PlaySound; our names
	{
		FLAG_START_PAUSED = 1,
		FLAG_INTERRUPT = 2 // another voice
	};

	ASoundManager();
	~ASoundManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;
	static ASoundManager* TSTDCALL GetInstance() { return s_pInstance; }
	static const Toshi::TFileSystem* TSTDCALL GetFileSystem() { return s_pFileSystem; }
	static char* TSTDCALL GetStringBuffer() { return s_aSoundStringBuffer; }

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;
	void OnChildDied(const Toshi::TClass& cls, const Toshi::TTask* child) override;
	void OnActivate() override;
	void OnDeactivate() override;

	// The files of a directory in that of a class, such as a species'.
	bool LoadSection(ASample::SAMPLECLASS sampleClass, const char* name);
	bool UnLoadSection(ASample::SAMPLECLASS sampleClass, const char* name);
	bool LoadInitialSections();  // for a new park, with some at random
	bool UnLoadInGameSections(); // those of the species

	// `sound` is a place in `Sound.ini`, from 0. They return its channel, or -1 if it doesn't play. In 3D a sound that
	// doesn't loop isn't played if it is too far away.
	int PlaySound(int sound);
	int PlaySound(int sound, unsigned int flags, float volume);
	int PlaySound3D(int sound, const Toshi::TVector3& position);
	int PlaySound3D(int sound, const Toshi::TVector3& position, unsigned int flags, float volume);
	int PlayVoice(VOICE voice, VOICETYPE type);
	bool StopSound(int channel);
	void StopVoice();
	void StopSounds(ASample::SAMPLECLASS sampleClass);
	void StopAllSounds();

	// Of a channel.
	int GetSound(int channel) const;
	const Toshi::TPCString& GetSampleNameFromChannel(int channel) const;
	bool SetPosition(int channel, const Toshi::TVector3& position);
	bool SetVelocity(int channel, const Toshi::TVector3& velocity);
	bool SetVolume(int channel, float volume); // these give true also if nothing plays there
	float GetVolume(int channel) const;
	bool SetPaused(int channel, bool isPaused);
	bool GetPaused(int channel) const;
	bool SetPitch(int channel, float pitch); // not while the game is paused
	float GetPitch(int channel) const;
	bool SetPan(int channel, float pan); // -1 is left, 1 is right
	float GetPan(int channel) const;

	// Where the player hears the sounds from.
	void SetListenerPosition(const Toshi::TVector3& position);
	void SetListenerVelocity(const Toshi::TVector3& velocity);
	void SetListenerOrientation(const Toshi::TVector3& forward, const Toshi::TVector3& up);

	const Toshi::TPCString& GetSampleName(ASound::SFXID sound) const;
	float GetMinDistance(ASound::SFXID sound) const;
	static ASample* TSTDCALL GetSample(int sound);
	static bool TSTDCALL IsLoopingSample(int sound);
	static int TSTDCALL FindSampleByFilename(const char* name); // -1 if there is none
	static int TSTDCALL FindSampleByEnumName(const char* name);
	static int TSTDCALL FindSampleByEnumName(const Toshi::TPCString& name);

	// Calls nest. While paused only the GUI's sounds play, and new music starts silent.
	static void TSTDCALL Pause(bool withMusic);
	static void TSTDCALL UnPause(bool withMusic);
	static void TSTDCALL ResetPause(); // whatever paused it
	static bool TSTDCALL IsPaused() { return s_iPauseCount > 0; }

	static float TSTDCALL GetSFXVolume();
	static void TSTDCALL SetSFXVolume(float volume);
	static float TSTDCALL GetVoiceVolume();
	static void TSTDCALL SetVoiceVolume(float volume);
	static float TSTDCALL GetAmbientVolume();
	static void TSTDCALL SetAmbientVolume(float volume);
	bool SetPanSeparation(float separation); // 0 is mono
	float GetPanSeparation() const;
	static bool TSTDCALL IsHardwareMode() { return s_bUseHardware; }
	static bool TSTDCALL SetHardwareMode(bool isUsed); // from the next start on
	bool SerialiseOptions(AOptions& options);
	bool DeserialiseOptions(AOptions& options);
	void SetLocale(); // the language of the voices: all have the same directory

	bool IsReadyForMovie(); // not while a voice or a track waits to be played

	static bool TSTDCALL OnOptionLoad(ASoundManager* manager, AOptions* options, AOptionLoadEvent* event);

	static Toshi::TMap<Toshi::TPCString, ASound::SFXID, Toshi::TComparator<Toshi::TPCString>> s_oFileToEnum;

protected:
	struct AChannel
	{
		int m_iSound;     // -1 if nothing plays
		int m_iChannel;   // as FMOD names it
		int m_iFrequency; // of the sound at its normal pitch
	};

	static constexpr int SOUND_COUNT = 0x302;

	static AChannel* s_aChannels;
	static ASample* s_aSamples[SOUND_COUNT];

private:
	friend struct jpog::SampleAccess;

	bool LoadConfig(const char* file);
	static void TSTDCALL UpdatePlayingVolumes(ASample::SAMPLECLASS sampleClass);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static ASoundManager* s_pInstance;
	static Toshi::TFileSystem* s_pFileSystem;
	static Toshi::TMap<Toshi::TPCString, ASound::SFXID, Toshi::TComparator<Toshi::TPCString>> s_oNameToEnum;
	static ASound::SFXID s_aVoices[8][10]; // by VOICE and VOICETYPE
	static char s_aSoundStringBuffer[256]; // for paths
	static int s_iPauseCount;
	static int s_iPauseChannel; // unused
	static bool s_bUseHardware;
	static const int s_ciWinHardwareChannels; // unused

	float m_fPanSeparation = 1.0f;
	Toshi::TVector3 m_oListenerPosition;
	Toshi::TVector3 m_oListenerVelocity;
	Toshi::TVector3 m_oListenerForward;
	Toshi::TVector3 m_oListenerUp;
	Toshi::TTask* m_pMusicManager;
	Toshi::TListener<ASoundManager, AOptions, AOptionLoadEvent> m_oOptionLoadListener;
};

JPOG_ASSERT_SIZE(ASoundManager, 0x70);
