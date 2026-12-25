#pragma once

#include "common/abi.h"

// The functions of the original FMOD 3 sound library (fmod.dll) that the game uses.
struct FSOUND_SAMPLE;
struct FSOUND_STREAM;
struct FSOUND_DSPUNIT;

constexpr int FSOUND_FREE = -1; // any channel, or any sample slot
constexpr int FSOUND_ALL = -3;  // every channel

constexpr unsigned int FSOUND_LOOP_OFF = 0x1;
constexpr unsigned int FSOUND_LOOP_NORMAL = 0x2;
constexpr unsigned int FSOUND_16BITS = 0x10;
constexpr unsigned int FSOUND_MONO = 0x20;
constexpr unsigned int FSOUND_SIGNED = 0x100;
constexpr unsigned int FSOUND_HW3D = 0x1000;
constexpr unsigned int FSOUND_2D = 0x2000;
constexpr unsigned int FSOUND_HW2D = 0x80000;

constexpr int FSOUND_STREAM_FAILED = -3; // FSOUND_Stream_GetOpenState
constexpr int FSOUND_SPEAKERMODE_MONO = 2;
constexpr int FSOUND_SPEAKERMODE_STEREO = 4;

using FSOUND_STREAMCALLBACK = signed char(TSTDCALL*)(FSOUND_STREAM* stream, void* data, int length, void* user);

extern "C"
{
	signed char TSTDCALL FSOUND_Init(int mixRate, int softwareChannels, unsigned int flags);
	void TSTDCALL FSOUND_Close();
	void TSTDCALL FSOUND_Update();
	signed char TSTDCALL FSOUND_SetHWND(void* window);
	signed char TSTDCALL FSOUND_SetBufferSize(int milliseconds);
	signed char TSTDCALL FSOUND_SetMaxHardwareChannels(int count);
	void TSTDCALL FSOUND_SetSFXMasterVolume(int volume);
	int TSTDCALL FSOUND_GetMaxChannels();
	void TSTDCALL FSOUND_SetSpeakerMode(unsigned int mode);
	void TSTDCALL FSOUND_SetPanSeperation(float separation); // FMOD's spelling
	void TSTDCALL FSOUND_3D_Listener_SetAttributes(const float* position, const float* velocity, float forwardX,
	                                               float forwardY, float forwardZ, float upX, float upY, float upZ);

	FSOUND_SAMPLE* TSTDCALL FSOUND_Sample_Load(int index, const char* file, unsigned int mode, int memoryLength);
	void TSTDCALL FSOUND_Sample_Free(FSOUND_SAMPLE* sample);
	signed char TSTDCALL FSOUND_Sample_SetMode(FSOUND_SAMPLE* sample, unsigned int mode);
	signed char TSTDCALL FSOUND_Sample_SetDefaults(FSOUND_SAMPLE* sample, int frequency, int volume, int pan,
	                                               int priority); // -1 changes nothing
	signed char TSTDCALL FSOUND_Sample_GetDefaults(FSOUND_SAMPLE* sample, int* frequency, int* volume, int* pan,
	                                               int* priority);
	signed char TSTDCALL FSOUND_Sample_SetMinMaxDistance(FSOUND_SAMPLE* sample, float minimum, float maximum);
	signed char TSTDCALL FSOUND_Sample_SetMaxPlaybacks(FSOUND_SAMPLE* sample, int maximum);
	int TSTDCALL FSOUND_PlaySoundEx(int channel, FSOUND_SAMPLE* sample, FSOUND_DSPUNIT* dsp, signed char paused);

	signed char TSTDCALL FSOUND_StopSound(int channel);
	signed char TSTDCALL FSOUND_SetPaused(int channel, signed char paused);
	signed char TSTDCALL FSOUND_GetPaused(int channel);
	signed char TSTDCALL FSOUND_SetVolume(int channel, int volume);
	int TSTDCALL FSOUND_GetVolume(int channel);
	signed char TSTDCALL FSOUND_SetFrequency(int channel, int frequency);
	int TSTDCALL FSOUND_GetFrequency(int channel);
	signed char TSTDCALL FSOUND_SetPan(int channel, int pan);
	int TSTDCALL FSOUND_GetPan(int channel);
	signed char TSTDCALL FSOUND_3D_SetAttributes(int channel, const float* position, const float* velocity);
	FSOUND_SAMPLE* TSTDCALL FSOUND_GetCurrentSample(int channel);

	signed char TSTDCALL FSOUND_Stream_SetBufferSize(int milliseconds);
	FSOUND_STREAM* TSTDCALL FSOUND_Stream_OpenFile(const char* file, unsigned int mode, int memoryLength);
	signed char TSTDCALL FSOUND_Stream_Close(FSOUND_STREAM* stream);
	int TSTDCALL FSOUND_Stream_PlayEx(int channel, FSOUND_STREAM* stream, FSOUND_DSPUNIT* dsp, signed char paused);
	signed char TSTDCALL FSOUND_Stream_SetEndCallback(FSOUND_STREAM* stream, FSOUND_STREAMCALLBACK callback,
	                                                  void* user);
	int TSTDCALL FSOUND_Stream_GetOpenState(FSOUND_STREAM* stream);
	FSOUND_SAMPLE* TSTDCALL FSOUND_Stream_GetSample(FSOUND_STREAM* stream);
	int TSTDCALL FSOUND_Stream_GetLengthMs(FSOUND_STREAM* stream);
	int TSTDCALL FSOUND_Stream_GetTime(FSOUND_STREAM* stream);
}
