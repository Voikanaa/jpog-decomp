#pragma once

#include "game/AGUICommands.h"
#include "game/ARootState.h"
#include "toshi/kernel/TEvent.h"

namespace Toshi
{
class TLString;
} // namespace Toshi

// Shows a message with buttons (SimJP.exe). Not written yet: only what finished code uses.
class AMessagePopupState : public ARootState
{
public:
	struct ResponseEvent
	{
		AGUICommands::eSimJPCommandEnum m_eCommand; // of the button that was pressed
	};

	AMessagePopupState(const Toshi::TLString& title, const Toshi::TLString& text, bool,
	                   AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
	                   AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4, bool,
	                   float seconds);

	Toshi::TEmitter<AMessagePopupState, ResponseEvent>& GetResponseEmitter() { return m_oResponseEmitter; }

private:
	Toshi::TEmitter<AMessagePopupState, ResponseEvent> m_oResponseEmitter{this};
};
