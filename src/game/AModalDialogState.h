#pragma once

#include "game/ARootState.h"

namespace Toshi
{
class TClass;
} // namespace Toshi

// Shows a dialog over the game (SimJP.exe). Not written yet: only what finished code uses.
class AModalDialogState : public ARootState
{
public:
	explicit AModalDialogState(const Toshi::TClass* dialogClass);
};
