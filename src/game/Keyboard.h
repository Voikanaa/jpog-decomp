#pragma once

#include "toshi/kernel/TLocale.h"

// What AInputMap needs of the keyboard. jpog.exe defines these functions with DirectInput's (AInputHandler.cpp), the
// tests with their own.
namespace jpog
{

// What is written on a key of the player's keyboard; empty if that isn't known.
Toshi::TLString GetLocalisedKeyName(int doodad);
// The keys that move the cursor; there are two sets, 0 and 1. A 0 is no key.
void SetCursorKeys(int set, int up, int down, int left, int right);

} // namespace jpog
