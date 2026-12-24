#pragma once

// The functions of the original Bink video library (binkw32.dll) that the game uses.
struct BINK
{
	unsigned int uiWidth;
	unsigned int uiHeight;
	unsigned int uiFrameCount;
	// More follows; we never read it.
};

// Pixel formats for BinkCopyToBufferRect.
constexpr unsigned int BINKSURFACE32 = 3;
constexpr unsigned int BINKSURFACE5551 = 8;

// Flag for BinkOpen: play the track set with BinkSetSoundTrack.
constexpr unsigned int BINKSNDTRACK = 0x4000;

extern "C"
{
	BINK* __stdcall BinkOpen(const char* file, unsigned int flags);
	void __stdcall BinkClose(BINK* bink);
	void __stdcall BinkService(BINK* bink);
	int __stdcall BinkWait(BINK* bink); // whether it is too early for the next frame
	int __stdcall BinkDoFrame(BINK* bink);
	void __stdcall BinkNextFrame(BINK* bink);
	int __stdcall BinkCopyToBufferRect(BINK* bink, void* buffer, int pitch, unsigned int bufferHeight, unsigned int x,
	                                   unsigned int y, unsigned int sourceX, unsigned int sourceY, unsigned int width,
	                                   unsigned int height, unsigned int flags);
	void* __stdcall BinkOpenDirectSound(unsigned int directSound);
	int __stdcall BinkSetSoundSystem(void*(__stdcall* open)(unsigned int), unsigned int parameter);
	void __stdcall BinkSetSoundTrack(unsigned int count, unsigned int* tracks);
	int __stdcall BinkSetSoundOnOff(BINK* bink, int on);
}
