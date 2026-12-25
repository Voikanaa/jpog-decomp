#pragma once

#include "common/abi.h"

// The head office's messages that fill the screen (SimJP.exe). Not written yet: only what finished code uses.
class AHeadOfficeGameEventDialog
{
public:
	enum EventType : int // our names
	{
		EVENT_FIVE_STARS = 2,
		EVENT_MONEY_GAME_OVER = 3
	};

	static void TSTDCALL FadeInEvent(EventType type);

	static Toshi::TClass m_sClass;
};
