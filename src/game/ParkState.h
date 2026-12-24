#pragma once

#include "toshi/kernel/strings/TCStringPool.h"

class ASaveData;

// What saving needs from the running game. The original asks its globals; the portable game code can't, so each program
// that uses it (jpog.exe, the tests) defines these functions.
namespace jpog
{

struct ParkSummary
{
	Toshi::TPCString missionName; // null without a mission
	int money = 0;
	int year = 0;
	int month = 0;
	float rating = 0.0f;
};

ParkSummary GetParkSummary();

// What ARootTask::Serialise and Deserialise do: everything in the game.
void SerialiseRootTask(ASaveData& data);
void DeserialiseRootTask(ASaveData& data);

} // namespace jpog
