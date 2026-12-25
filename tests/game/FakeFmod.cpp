#include "game/FakeFmod.h"

#include <algorithm>
#include <initializer_list>
#include <iterator>

using jpog::test::FakeChannel;
using jpog::test::FakeFmod;
using jpog::test::g_oFmod;

namespace
{

FakeChannel* FindChannel(int number)
{
	const auto found = g_oFmod.channels.find(number);
	return found == g_oFmod.channels.end() ? nullptr : &found->second;
}

int Start(FSOUND_SAMPLE* sample, FSOUND_STREAM* stream, bool isPaused)
{
	if (!g_oFmod.canPlay)
		return -1;
	int number = FakeFmod::GENERATION + 1;
	while (FindChannel(number) != nullptr)
		++number;
	FakeChannel& channel = g_oFmod.channels[number];
	channel.sample = sample;
	channel.stream = stream;
	channel.isPaused = isPaused;
	channel.frequency = FakeFmod::SAMPLE_FREQUENCY;
	return number;
}

} // namespace

int FakeFmod::Find(const std::string& file) const
{
	const auto endsWith = [&file](const std::string& path)
	{ return path.size() >= file.size() && path.compare(path.size() - file.size(), file.size(), file) == 0; };
	for (const auto& [number, channel] : channels)
		if (endsWith(channel.stream != nullptr ? channel.stream->file : channel.sample->file))
			return number;
	return -1;
}

int FakeFmod::CountOpenStreams() const
{
	return static_cast<int>(std::count_if(streams.begin(), streams.end(),
	                                      [](const std::unique_ptr<FSOUND_STREAM>& stream)
	                                      { return !stream->isClosed; }));
}

signed char TSTDCALL FSOUND_Init(int, int, unsigned int)
{
	g_oFmod.isRunning = true;
	return 1;
}

void TSTDCALL FSOUND_Close()
{
	g_oFmod.isRunning = false;
	g_oFmod.channels.clear();
}

void TSTDCALL FSOUND_Update()
{
}

signed char TSTDCALL FSOUND_SetHWND(void*)
{
	return 1;
}

signed char TSTDCALL FSOUND_SetBufferSize(int)
{
	return 1;
}

signed char TSTDCALL FSOUND_SetMaxHardwareChannels(int count)
{
	g_oFmod.hardwareChannels = count;
	return 1;
}

void TSTDCALL FSOUND_SetSFXMasterVolume(int)
{
}

int TSTDCALL FSOUND_GetMaxChannels()
{
	return g_oFmod.isRunning ? FakeFmod::MAX_CHANNELS : 0;
}

void TSTDCALL FSOUND_SetSpeakerMode(unsigned int mode)
{
	g_oFmod.speakerMode = mode;
}

void TSTDCALL FSOUND_SetPanSeperation(float separation)
{
	g_oFmod.panSeparation = separation;
}

void TSTDCALL FSOUND_3D_Listener_SetAttributes(const float* position, const float* velocity, float forwardX,
                                               float forwardY, float forwardZ, float upX, float upY, float upZ)
{
	g_oFmod.listener.assign(position, position + 3);
	g_oFmod.listener.insert(g_oFmod.listener.end(), velocity, velocity + 3);
	for (const float value : {forwardX, forwardY, forwardZ, upX, upY, upZ})
		g_oFmod.listener.push_back(value);
}

FSOUND_SAMPLE* TSTDCALL FSOUND_Sample_Load(int, const char* file, unsigned int mode, int)
{
	auto& sample = g_oFmod.samples.emplace_back(std::make_unique<FSOUND_SAMPLE>());
	sample->file = file;
	sample->mode = mode;
	return sample.get();
}

void TSTDCALL FSOUND_Sample_Free(FSOUND_SAMPLE* sample)
{
	sample->isFree = true;
}

signed char TSTDCALL FSOUND_Sample_SetMode(FSOUND_SAMPLE* sample, unsigned int mode)
{
	sample->mode = mode;
	return 1;
}

signed char TSTDCALL FSOUND_Sample_SetDefaults(FSOUND_SAMPLE* sample, int, int volume, int, int priority)
{
	sample->volume = volume;
	sample->priority = priority;
	return 1;
}

signed char TSTDCALL FSOUND_Sample_GetDefaults(FSOUND_SAMPLE*, int* frequency, int*, int*, int*)
{
	*frequency = FakeFmod::SAMPLE_FREQUENCY;
	return 1;
}

signed char TSTDCALL FSOUND_Sample_SetMinMaxDistance(FSOUND_SAMPLE* sample, float minimum, float maximum)
{
	sample->minDistance = minimum;
	sample->maxDistance = maximum;
	return 1;
}

signed char TSTDCALL FSOUND_Sample_SetMaxPlaybacks(FSOUND_SAMPLE* sample, int maximum)
{
	sample->maxPlaying = maximum;
	return 1;
}

int TSTDCALL FSOUND_PlaySoundEx(int, FSOUND_SAMPLE* sample, FSOUND_DSPUNIT*, signed char paused)
{
	return Start(sample, nullptr, paused != 0);
}

signed char TSTDCALL FSOUND_StopSound(int channel)
{
	if (channel == FSOUND_ALL)
		g_oFmod.channels.clear();
	return g_oFmod.channels.erase(channel) != 0 ? 1 : 0;
}

signed char TSTDCALL FSOUND_SetPaused(int channel, signed char paused)
{
	FakeChannel* found = FindChannel(channel);
	if (found != nullptr)
		found->isPaused = paused != 0;
	return found != nullptr ? 1 : 0;
}

signed char TSTDCALL FSOUND_GetPaused(int channel)
{
	const FakeChannel* found = FindChannel(channel);
	return found != nullptr && found->isPaused ? 1 : 0;
}

signed char TSTDCALL FSOUND_SetVolume(int channel, int volume)
{
	FakeChannel* found = FindChannel(channel);
	if (found != nullptr)
		found->volume = volume;
	return found != nullptr ? 1 : 0;
}

int TSTDCALL FSOUND_GetVolume(int channel)
{
	const FakeChannel* found = FindChannel(channel);
	return found != nullptr ? found->volume : 0;
}

signed char TSTDCALL FSOUND_SetFrequency(int channel, int frequency)
{
	FakeChannel* found = FindChannel(channel);
	if (found != nullptr)
		found->frequency = frequency;
	return found != nullptr ? 1 : 0;
}

int TSTDCALL FSOUND_GetFrequency(int channel)
{
	const FakeChannel* found = FindChannel(channel);
	return found != nullptr ? found->frequency : 0;
}

signed char TSTDCALL FSOUND_SetPan(int channel, int pan)
{
	FakeChannel* found = FindChannel(channel);
	if (found != nullptr)
		found->pan = pan;
	return found != nullptr ? 1 : 0;
}

int TSTDCALL FSOUND_GetPan(int channel)
{
	const FakeChannel* found = FindChannel(channel);
	return found != nullptr ? found->pan : 0;
}

signed char TSTDCALL FSOUND_3D_SetAttributes(int channel, const float* position, const float* velocity)
{
	FakeChannel* found = FindChannel(channel);
	if (found == nullptr)
		return 0;
	if (position != nullptr)
		found->position.assign(position, position + 3);
	if (velocity != nullptr)
		found->velocity.assign(velocity, velocity + 3);
	return 1;
}

FSOUND_SAMPLE* TSTDCALL FSOUND_GetCurrentSample(int channel)
{
	const FakeChannel* found = FindChannel(channel);
	return found != nullptr ? found->sample : nullptr;
}

signed char TSTDCALL FSOUND_Stream_SetBufferSize(int)
{
	return 1;
}

FSOUND_STREAM* TSTDCALL FSOUND_Stream_OpenFile(const char* file, unsigned int mode, int)
{
	auto& stream = g_oFmod.streams.emplace_back(std::make_unique<FSOUND_STREAM>());
	stream->file = file;
	stream->mode = mode;
	return stream.get();
}

signed char TSTDCALL FSOUND_Stream_Close(FSOUND_STREAM* stream)
{
	stream->isClosed = true;
	for (auto it = g_oFmod.channels.begin(); it != g_oFmod.channels.end();)
		it = it->second.stream == stream ? g_oFmod.channels.erase(it) : std::next(it);
	return 1;
}

int TSTDCALL FSOUND_Stream_PlayEx(int, FSOUND_STREAM* stream, FSOUND_DSPUNIT*, signed char paused)
{
	return Start(nullptr, stream, paused != 0);
}

signed char TSTDCALL FSOUND_Stream_SetEndCallback(FSOUND_STREAM* stream, FSOUND_STREAMCALLBACK callback, void*)
{
	stream->onEnd = callback;
	return 1;
}

int TSTDCALL FSOUND_Stream_GetOpenState(FSOUND_STREAM*)
{
	return 0;
}

FSOUND_SAMPLE* TSTDCALL FSOUND_Stream_GetSample(FSOUND_STREAM* stream)
{
	return &stream->sample;
}

int TSTDCALL FSOUND_Stream_GetLengthMs(FSOUND_STREAM*)
{
	return 10000;
}

int TSTDCALL FSOUND_Stream_GetTime(FSOUND_STREAM*)
{
	return 0;
}
