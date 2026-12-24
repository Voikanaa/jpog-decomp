#pragma once

#include "game/AGUICommands.h"
#include "game/ARootState.h"

namespace Toshi
{
class TLString;
} // namespace Toshi

// Shows a message with buttons (SimJP.exe). Not written yet: only what finished code uses.
class AMessagePopupState : public ARootState
{
public:
	AMessagePopupState(const Toshi::TLString& title, const Toshi::TLString& text, bool,
	                   AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
	                   AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4, bool,
	                   float seconds);
};
