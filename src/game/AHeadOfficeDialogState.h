#pragma once

#include "game/ARootState.h"

// Shows a dialog of the head office (SimJP.exe). Not written yet: only what finished code uses.
class AHeadOfficeDialogState : public ARootState
{
public:
	explicit AHeadOfficeDialogState(const char* dialogClass);
};
