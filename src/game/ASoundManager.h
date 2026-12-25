#pragma once

#include "common/abi.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/strings/TCString.h"

#include <vector>

namespace Toshi
{
class TPCString;
class TVector3;
} // namespace Toshi

class AOptionLoadEvent;
class AOptions;
struct FSOUND_SAMPLE;

// Plays the game's sounds with FMOD (SimJP.exe), a task under ARootTask; AMusicManager is its
// child. So far only the GUI's sounds: the original also plays the park's, in 3D. The samples are
// kept in a simpler way than the original's ASample classes, and the layout is not the original's.
class ASoundManager : public Toshi::TTask
{
public:
	ASoundManager();

	Toshi::TClass& GetClass() const override;
	static ASoundManager* GetInstance() { return s_pInstance; }

	// Loads the GUI's sounds.
	void LoadInitialSections();
	// `sound` is a place in `Sound.ini`, from 0. Returns its channel, or -1 if it did not play.
	int PlaySound(int sound);

	// Not written yet: the park's sounds.
	enum SampleClass : int // our names
	{
		SAMPLES_UNITS = 2
	};
	bool LoadSection(int sampleClass, const char* name); // a directory of them, such as a species'
	// With an odd priority it starts paused.
	int PlaySound3D(int sound, const Toshi::TVector3& position);
	int PlaySound3D(int sound, const Toshi::TVector3& position, unsigned int priority, float volume);
	int PlaySound(int sound, unsigned int priority, float volume);
	bool SetPosition(int channel, const Toshi::TVector3& position);
	bool SetVelocity(int channel, const Toshi::TVector3& velocity);
	bool SetVolume(int channel, float volume);
	bool SetPitch(int channel, float pitch);
	bool SetPaused(int channel, bool isPaused);
	bool StopSound(int channel);
	int GetSound(int channel) const;
	// Where the player hears the sounds from.
	void SetListenerPosition(const Toshi::TVector3& position);
	void SetListenerOrientation(const Toshi::TVector3& forward, const Toshi::TVector3& up);
	enum VOICE : int;
	enum VOICETYPE : int;
	int PlayVoice(VOICE voice, VOICETYPE type);
	static bool TSTDCALL IsLoopingSample(int sound);
	static int TSTDCALL FindSampleByEnumName(const Toshi::TPCString& name); // -1 if there is none
	static int TSTDCALL FindSampleByEnumName(const char* name);

	// Calls nest. While paused only the GUI's sounds play, and new music starts silent.
	static void TSTDCALL Pause(bool isSmooth);
	static void TSTDCALL UnPause(bool isSmooth);
	void StopAllSounds();
	static bool TSTDCALL IsPaused() { return s_iPauseCount > 0; }
	// Not used yet, except for the GUI's sounds.
	static float TSTDCALL GetSFXVolume();
	static void TSTDCALL SetSFXVolume(float volume);
	static float TSTDCALL GetVoiceVolume();
	static void TSTDCALL SetVoiceVolume(float volume);
	static float TSTDCALL GetAmbientVolume();
	static void TSTDCALL SetAmbientVolume(float volume);
	static bool TSTDCALL IsHardwareMode();
	static bool TSTDCALL SetHardwareMode(bool isUsed); // from the next start on
	bool SerialiseOptions(AOptions& options);
	bool DeserialiseOptions(AOptions& options);

	static Toshi::TClass m_sClass;

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;

private:
	struct Sound
	{
		Toshi::TCString oFilename;
		Toshi::TCString oDirectory;
		int iVolume = 0; // 0 to 255
		int iFlags = 0;
		FSOUND_SAMPLE* pSample = nullptr;
	};

	static bool TSTDCALL OnOptionLoad(ASoundManager* manager, AOptions* options, AOptionLoadEvent* event);
	bool LoadConfig(const char* file);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static ASoundManager* s_pInstance;
	static int s_iPauseCount;
	static bool s_bUseHardware;
	static float s_fSFXVolume;
	static float s_fVoiceVolume;
	static float s_fAmbientVolume;

	Toshi::TListener<ASoundManager, AOptions, AOptionLoadEvent> m_oOptionLoadListener;
	std::vector<Sound> m_aSounds;
	bool m_bInitialised = false; // whether FMOD runs
};
