#pragma once

// A sound manager without FMOD that remembers what plays. jpog.exe has the real one (ASoundManager.cpp).

#include "game/ASoundManager.h"

#include <map>

namespace jpog::test
{

struct TestSound
{
	int sound = -1;
	float volume = 0.0f;
	float pitch = 0.0f;
	bool isPaused = true;
};

inline std::map<int, TestSound> g_aChannels; // what plays, by its channel
constexpr int LOOPING_SOUND = 2;             // SFX_LOOP. SFX_ONCE is 1.

} // namespace jpog::test
