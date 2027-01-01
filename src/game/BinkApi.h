#pragma once

#include "common/abi.h"

// The functions of the original Bink video library (binkw32.dll) that the game uses.
struct BINK
{
	unsigned int uiWidth;
	unsigned int uiHeight;
	unsigned int uiFrameCount;
	// More follows; we never read it.
};

// Pixel formats for BinkCopyToBuffer.
constexpr unsigned int BINKSURFACE32 = 3;
constexpr unsigned int BINKSURFACE32A = 5;
constexpr unsigned int BINKSURFACE5551 = 8;
constexpr unsigned int BINKCOPYALL = 0x80000000;    // not only what has changed
constexpr unsigned int BINKCOPYNOSCALING = 0x80000; // our name for the meaning

// Flag for BinkOpen: play the track set with BinkSetSoundTrack.
constexpr unsigned int BINKSNDTRACK = 0x4000;

extern "C"
{
	BINK* TSTDCALL BinkOpen(const char* file, unsigned int flags);
	void TSTDCALL BinkClose(BINK* bink);
	void TSTDCALL BinkService(BINK* bink);
	int TSTDCALL BinkWait(BINK* bink); // whether it is too early for the next frame
	int TSTDCALL BinkDoFrame(BINK* bink);
	void TSTDCALL BinkNextFrame(BINK* bink);
	int TSTDCALL BinkCopyToBuffer(BINK* bink, void* buffer, int pitch, unsigned int bufferHeight, unsigned int x,
	                              unsigned int y, unsigned int flags);
	int TSTDCALL BinkCopyToBufferRect(BINK* bink, void* buffer, int pitch, unsigned int bufferHeight, unsigned int x,
	                                  unsigned int y, unsigned int sourceX, unsigned int sourceY, unsigned int width,
	                                  unsigned int height, unsigned int flags);
	void* TSTDCALL BinkOpenDirectSound(unsigned int directSound);
	int TSTDCALL BinkSetSoundSystem(void*(TSTDCALL* open)(unsigned int), unsigned int parameter);
	void TSTDCALL BinkSetSoundTrack(unsigned int count, unsigned int* tracks);
	int TSTDCALL BinkSetSoundOnOff(BINK* bink, int on);
	void TSTDCALL RADSetMemory(void*(TSTDCALL* allocate)(unsigned long size), void(TSTDCALL* free)(void* memory));
}

namespace jpog
{

// The sound device for movies: DirectSound in jpog.exe. Null if there is none.
void* OpenMovieSound();
void CloseMovieSound(void* device);

} // namespace jpog
