#pragma once

// FMOD for the tests of ASoundManager: remembers what it is told about samples, streams and channels.

#include "game/FmodApi.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

struct FSOUND_SAMPLE
{
	std::string file;
	unsigned int mode = 0;
	int volume = 0;
	int priority = 0;
	int maxPlaying = 0;
	float minDistance = 0.0f;
	float maxDistance = 0.0f;
	bool isFree = false;
};

struct FSOUND_STREAM
{
	std::string file;
	unsigned int mode = 0;
	FSOUND_STREAMCALLBACK onEnd = nullptr;
	FSOUND_SAMPLE sample;
	bool isClosed = false;
};

namespace jpog::test
{

struct FakeChannel
{
	FSOUND_SAMPLE* sample = nullptr; // or the stream
	FSOUND_STREAM* stream = nullptr;
	bool isPaused = false;
	int volume = 255;
	int frequency = 0;
	int pan = 128;
	std::vector<float> position;
	std::vector<float> velocity;
};

struct FakeFmod
{
	static constexpr int MAX_CHANNELS = 40;
	static constexpr int GENERATION = 0x5000; // what the numbers of channels also have
	static constexpr int SAMPLE_FREQUENCY = 22050;

	std::vector<std::unique_ptr<FSOUND_SAMPLE>> samples;
	std::vector<std::unique_ptr<FSOUND_STREAM>> streams;
	std::map<int, FakeChannel> channels; // those that play, by their number
	std::vector<float> listener;         // position, velocity, forward, up
	int hardwareChannels = -1;
	bool isRunning = false;
	bool canPlay = true;
	unsigned int speakerMode = 0;
	float panSeparation = -1.0f;

	FakeChannel& Channel(int number) { return channels.at(number); }
	// Where a file plays, or -1.
	int Find(const std::string& file) const;
	int CountOpenStreams() const;
};
inline FakeFmod g_oFmod;

} // namespace jpog::test
