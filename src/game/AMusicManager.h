#pragma once

#include "common/abi.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/strings/TCString.h"

#include <vector>

class AOptionLoadEvent;
class AOptions;
struct FSOUND_STREAM;

// Plays the music (SimJP.exe), a task under ASoundManager: one track of `Music.ini` at a time,
// faded in and out. Not yet: the park's shuffled ambient music and pausing. The layout is not the
// original's.
class AMusicManager : public Toshi::TTask
{
public:
	static constexpr float FADE_LENGTH = 0.25f; // seconds
	static constexpr int NO_TRACK = -1;

	AMusicManager();

	Toshi::TClass& GetClass() const override;
	static AMusicManager* GetInstance() { return s_pInstance; }

	// `track` is a place in `Music.ini`, from 0. It replaces a track of lower priority, which fades
	// out in `fadeLength` seconds; otherwise it waits for the current one to end.
	void PlayTrack(int track, float fadeLength);
	// At once, without a fade.
	void StopAllMusic();
	int GetCurrentTrack() const { return m_iCurrent; }
	void SetMasterVolume(float volume);

	static Toshi::TClass m_sClass;

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;

private:
	enum class Mode
	{
		Stopped,
		FadeOut,
		FadeIn,
		Normal,
	};

	struct Track
	{
		Toshi::TCString oFilename;
		int iVolume = 0; // 0 to 255
		int iPriority = 0;
		int iFlags = 0;
	};

	static bool TSTDCALL OnOptionLoad(AMusicManager* manager, AOptions* options, AOptionLoadEvent* event);
	bool LoadMusicConfig(const char* file);
	void FadeOut(float length);
	// Starts the next track, or stops when there is none.
	void StartNextTrack();
	// FMOD may not be ready to play a stream at once; OnUpdate tries again.
	void PlayStream();
	void CloseStream();
	// `fade` is from 0 (silent) to 1.
	void SetVolume(float fade);
	float GetTimeLeft() const;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static AMusicManager* s_pInstance;

	Toshi::TListener<AMusicManager, AOptions, AOptionLoadEvent> m_oOptionLoadListener;
	std::vector<Track> m_aTracks;
	FSOUND_STREAM* m_pStream = nullptr;
	int m_iChannel = -1;
	int m_iCurrent = NO_TRACK;
	int m_iNext = NO_TRACK;
	Mode m_eMode = Mode::Stopped;
	float m_fMasterVolume = 0.75f;
	float m_fTime = 0.0f; // since the fade began
	float m_fFadeLength = 0.0f;
};
