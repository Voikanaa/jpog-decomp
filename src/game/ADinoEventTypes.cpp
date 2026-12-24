#include "game/ADinoEventTypes.h"

using Toshi::TWString;

const TWString ADinoEventTypes::ms_acsDinoEventNames[EDINO_EVENT_COUNT] = {TWString("Invalid"), TWString("Invalid"),
                                                                           TWString("Injured"), TWString("Killed"),
                                                                           TWString("Sick"),    TWString("Stressed")};

const int ADinoEventTypes::ms_aeDinoEvent[EDINO_EVENT_COUNT][2] = {{-1, -1}, {44, 44}, {62, 61},
                                                                   {68, 67}, {63, 63}, {47, 48}};

ADinoEventTypes::ADinoEventTypes() = default;
ADinoEventTypes& ADinoEventTypes::operator=(const ADinoEventTypes& other) = default;
ADinoEventTypes::~ADinoEventTypes() = default;

int ADinoEventTypes::GetEventID(const TWString& name, int which)
{
	for (int i = 0; i < EDINO_EVENT_COUNT; ++i)
	{
		if (ms_acsDinoEventNames[i] == name)
			return ms_aeDinoEvent[i][which];
	}
	return -1;
}

int ADinoEventTypes::GetEventID(EDINO_EVENT_TYPES type, int which)
{
	return ms_aeDinoEvent[type][which];
}

const TWString& ADinoEventTypes::GetName(EDINO_EVENT_TYPES type, int)
{
	return ms_acsDinoEventNames[type];
}
