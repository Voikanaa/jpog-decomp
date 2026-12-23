#pragma once

#include "toshi/kernel/strings/TCString.h"

// What a game state shows around its own dialog (SimJP.exe). So far only the picture behind the
// GUI. Not yet: the hints, the status message, the HUD's parts and the context buttons (#53).
class AGUIGameHUD
{
public:
	// The `.tml` of the picture, which AGUISystem shows while the state is the current one.
	void SetBackgroundMatLib(const char* file) { m_oBackground = file; }
	void ClearBackgroundPicture() { m_oBackground = ""; }
	const Toshi::TCString& GetBackgroundMatLib() const { return m_oBackground; }

private:
	Toshi::TCString m_oBackground; // original +0x2C
};
