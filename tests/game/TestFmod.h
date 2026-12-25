#pragma once

// The functions of FMOD that the portable game code uses, for one stream that takes the time it is told to.

#include <string>

namespace jpog::test
{

struct TestStream
{
	std::string file;
	unsigned int mode = 0;
	int length = 10000; // milliseconds
	int time = 0;
	int volume = -1;
	bool isPaused = false;
	int openStreams = 0;
	int updates = 0;
	bool canPlay = true;
	bool canOpen = true;
};
inline TestStream g_oStream;

} // namespace jpog::test
