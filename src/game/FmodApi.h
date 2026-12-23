#pragma once

// The functions of the original FMOD 3 sound library (fmod.dll) that the game uses.
struct FSOUND_SAMPLE;
struct FSOUND_STREAM;
struct FSOUND_DSPUNIT;

constexpr int FSOUND_FREE = -1; // any channel, or any sample slot
constexpr int FSOUND_ALL = -3;  // every channel

constexpr unsigned int FSOUND_LOOP_OFF = 0x1;
constexpr unsigned int FSOUND_LOOP_NORMAL = 0x2;
constexpr unsigned int FSOUND_2D = 0x2000;
constexpr unsigned int FSOUND_HW2D = 0x80000;

extern "C"
{
	signed char __stdcall FSOUND_Init(int mixRate, int softwareChannels, unsigned int flags);
	void __stdcall FSOUND_Close();
	void __stdcall FSOUND_Update();
	signed char __stdcall FSOUND_SetHWND(void* window);
	signed char __stdcall FSOUND_SetBufferSize(int milliseconds);
	signed char __stdcall FSOUND_SetMaxHardwareChannels(int count);
	void __stdcall FSOUND_SetSFXMasterVolume(int volume);
	int __stdcall FSOUND_GetMaxChannels();

	FSOUND_SAMPLE* __stdcall FSOUND_Sample_Load(int index, const char* file, unsigned int mode, int memoryLength);
	void __stdcall FSOUND_Sample_Free(FSOUND_SAMPLE* sample);
	int __stdcall FSOUND_PlaySoundEx(int channel, FSOUND_SAMPLE* sample, FSOUND_DSPUNIT* dsp, signed char paused);

	signed char __stdcall FSOUND_StopSound(int channel);
	signed char __stdcall FSOUND_SetPaused(int channel, signed char paused);
	signed char __stdcall FSOUND_SetVolume(int channel, int volume);

	signed char __stdcall FSOUND_Stream_SetBufferSize(int milliseconds);
	FSOUND_STREAM* __stdcall FSOUND_Stream_OpenFile(const char* file, unsigned int mode, int memoryLength);
	signed char __stdcall FSOUND_Stream_Close(FSOUND_STREAM* stream);
	int __stdcall FSOUND_Stream_PlayEx(int channel, FSOUND_STREAM* stream, FSOUND_DSPUNIT* dsp, signed char paused);
	int __stdcall FSOUND_Stream_GetLengthMs(FSOUND_STREAM* stream);
	int __stdcall FSOUND_Stream_GetTime(FSOUND_STREAM* stream);
}
