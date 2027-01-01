#pragma once

// A sound manager without FMOD that remembers what plays. jpog.exe has the real one (ASoundManager.cpp).

#include "game/ASoundManager.h"
#include "toshi/kernel/math/TVector3.h"

#include <map>
#include <string>
#include <vector>

namespace jpog::test
{

struct TestSound
{
	int sound = -1;
	float volume = 0.0f;
	float pitch = 0.0f;
	bool isPaused = true;
	Toshi::TVector3 position = Toshi::TVector3(0.0f, 0.0f, 0.0f);
};

inline int g_iInitialSounds = 0;             // how often the sounds were loaded that the menus need
inline std::map<int, TestSound> g_aChannels; // what plays, by its channel
inline std::vector<std::string> g_aSections; // of the units whose sounds were loaded
// Where the player hears the sounds from.
struct TestListener
{
	Toshi::TVector3 position = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	Toshi::TVector3 forward = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	Toshi::TVector3 up = Toshi::TVector3(0.0f, 0.0f, 0.0f);
};
inline TestListener g_oListener;
constexpr int LOOPING_SOUND = 2; // SFX_LOOP. SFX_ONCE is 1.

} // namespace jpog::test
