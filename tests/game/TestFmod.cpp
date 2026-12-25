#include "game/TestFmod.h"

#include "game/FmodApi.h"

using jpog::test::g_oStream;

struct FSOUND_STREAM
{
};

namespace
{

constexpr int CHANNEL = 5;
FSOUND_STREAM s_oStream;

} // namespace

void TSTDCALL FSOUND_Update()
{
	++g_oStream.updates;
}

signed char TSTDCALL FSOUND_SetPaused(int channel, signed char paused)
{
	if (channel == CHANNEL)
		g_oStream.isPaused = paused != 0;
	return 1;
}

signed char TSTDCALL FSOUND_SetVolume(int channel, int volume)
{
	if (channel == CHANNEL)
		g_oStream.volume = volume;
	return 1;
}

FSOUND_STREAM* TSTDCALL FSOUND_Stream_OpenFile(const char* file, unsigned int mode, int)
{
	if (!g_oStream.canOpen)
		return nullptr;
	g_oStream.file = file;
	g_oStream.mode = mode;
	g_oStream.time = 0;
	++g_oStream.openStreams;
	return &s_oStream;
}

signed char TSTDCALL FSOUND_Stream_Close(FSOUND_STREAM*)
{
	--g_oStream.openStreams;
	return 1;
}

int TSTDCALL FSOUND_Stream_PlayEx(int, FSOUND_STREAM*, FSOUND_DSPUNIT*, signed char paused)
{
	if (!g_oStream.canPlay)
		return -1;
	g_oStream.isPaused = paused != 0;
	return CHANNEL;
}

int TSTDCALL FSOUND_Stream_GetLengthMs(FSOUND_STREAM* stream)
{
	return stream ? g_oStream.length : 0;
}

int TSTDCALL FSOUND_Stream_GetTime(FSOUND_STREAM* stream)
{
	return stream ? g_oStream.time : 0;
}
