#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AOptionLoadEvent;
class AOptions;
struct FSOUND_STREAM;

namespace jpog
{
struct MissionProgress;
struct MusicTracks; // our parts of AMusicManager
} // namespace jpog

struct AMusic
{
	// The place in `Music.ini`, whose names are these.
	enum MUSICID : int
	{
		MUSICID_NONE = -1, // our name
		MUSICID_FLYBY = 28,
		MUSICID_WELCOME = 29
	};
};

// Plays the music (SimJP.exe), a task under ASoundManager: one track of `Music.ini` at a time, faded in and out. The
// first ones of the file, up to one with another type than 0, are the park's ambient music, which plays shuffled and
// with silence in between.
class AMusicManager : public Toshi::TTask
{
public:
	enum : unsigned int // of PlayTrack; our names
	{
		FLAG_AMBIENT_AFTER = 0x80, // the ambient music goes on after the track
		FLAG_LOOP = 0x100
	};

	AMusicManager();
	~AMusicManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;
	static AMusicManager* TSTDCALL GetInstance();

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;

	// It comes next. With `interrupts` a current one of lower priority fades out for it in `fadeLength` seconds.
	void PlayTrack(AMusic::MUSICID track, unsigned int flags, float fadeLength, bool interrupts);
	void EndCurrentTrack();
	void StopAllMusic(float fadeLength); // at once: it doesn't use the length
	void PauseTrack();                   // both fade
	void ResumeTrack();
	void StartAmbientLoop();
	AMusic::MUSICID GetCurrentTrack();
	float GetTimeLeft() const; // of the track, or of what it does now
	bool IsReadyForMovie();    // not while a track waits to be played

	void SetMasterVolume(float volume); // 0 to 1
	float GetMasterVolume();
	bool SerialiseOptions(AOptions& options);
	bool DeserialiseOptions(AOptions& options);

private:
	friend class AMission;
	friend class AMissionController;
	friend struct jpog::MissionProgress;
	friend struct jpog::MusicTracks;

	// Bits, some of which stay set together with others.
	enum MUSICMODE : unsigned int // our names
	{
		MODE_STOPPED = 0x1,
		MODE_PAUSED = 0x2,
		MODE_SILENT = 0x4, // before the next ambient track
		MODE_NORMAL = 0x8,
		MODE_FADE_OUT = 0x10,
		MODE_FADE_IN = 0x20,
		MODE_AMBIENT = 0x40
	};
	struct AMusicAttrib
	{
		enum : unsigned int // our names
		{
			FLAG_DISABLED = 1,
			FLAG_LOOP = 2
		};

		Toshi::TPCString m_sFilename;
		int m_iType; // 0 for ambient music
		unsigned char m_ucVolume;
		unsigned char m_ucPriority;
		unsigned int m_uiFlags;
	};
	static constexpr int TRACK_COUNT = 31;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static bool TSTDCALL OnOptionLoad(AMusicManager* manager, AOptions* options, AOptionLoadEvent* event);
	void Initialise();
	bool LoadMusicConfig(const char* file);

	void CreateAmbientLoop(); // in a new order
	int SelectNextAmbient();

	FSOUND_STREAM* OpenStream(int track, bool isLooped, bool);
	void CloseStream(FSOUND_STREAM* stream); // always the current one

	void SetMode(MUSICMODE mode, float length);
	void ModeStopped(float deltaTime);
	void ModePaused(float deltaTime);
	void ModeSilent(float deltaTime);
	void ModeNormal(float deltaTime);
	void ModeFadeOut(float deltaTime);
	void ModeFadeIn(float deltaTime);

	void SetSurroundLevels(int volume); // 0 to 255

	static AMusicManager* s_pInstance;
	static AMusicAttrib s_aMusicAttribs[];
	static const char* const s_sDefMusicDir;
	static const int s_ciSilenceFrequency; // in percent
	static const int s_ciSilenceMin;
	static const int s_ciSilenceMax;
	static const float s_cfFadeLength;
	static const float s_cfPauseFadeOut;
	static const float s_cfPauseFadeIn;
	static const float s_cfMusicRearVolume; // not used

	FSOUND_STREAM* m_pStream;
	unsigned int m_uiFlags; // MUSICMODE and the flags of PlayTrack
	int m_iCurrent;
	int m_iNext;
	int m_iAmbient;       // the place in the order
	int m_iAmbientResume; // after a track with FLAG_AMBIENT_AFTER
	int m_iAmbientCount = 0;
	int* m_piAmbientOrder = nullptr;
	int m_iChannel; // -1 without one
	float m_fMasterVolume = 0.75f;
	float m_fTime; // since the fade began, or until something ends
	float m_fFadeRate;
	float m_fFadeLength;
	float m_fSilence; // seconds until the next track
	int m_iStreamCount;
	Toshi::TListener<AMusicManager, AOptions, AOptionLoadEvent> m_oOptionLoadListener;
};

JPOG_ASSERT_SIZE(AMusicManager, 0x74);
