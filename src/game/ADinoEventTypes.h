#pragma once

#include "common/abi.h"
#include "toshi/kernel/strings/TWString.h"

// The messages about dinosaurs (SimJP.exe). Each event has two numbers.
class ADinoEventTypes
{
public:
	enum EDINO_EVENT_TYPES : int // our names, after ms_acsDinoEventNames
	{
		EDINO_EVENT_INVALID,
		EDINO_EVENT_INVALID_2,
		EDINO_EVENT_INJURED,
		EDINO_EVENT_KILLED,
		EDINO_EVENT_SICK,
		EDINO_EVENT_STRESSED,
		EDINO_EVENT_COUNT
	};

	ADinoEventTypes();
	ADinoEventTypes(const ADinoEventTypes& other) = default;
	ADinoEventTypes& operator=(const ADinoEventTypes& other);
	~ADinoEventTypes();

	static int TSTDCALL GetEventID(const Toshi::TWString& name, int which); // -1 if there is no such event
	static int TSTDCALL GetEventID(EDINO_EVENT_TYPES type, int which);
	static const Toshi::TWString& TSTDCALL GetName(EDINO_EVENT_TYPES type, int which); // `which` isn't used

protected:
	static const Toshi::TWString ms_acsDinoEventNames[EDINO_EVENT_COUNT];
	static const int ms_aeDinoEvent[EDINO_EVENT_COUNT][2];
};
