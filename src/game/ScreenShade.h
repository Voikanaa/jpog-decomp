#pragma once

#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIScreen.h"

namespace jpog
{

// Darkens the whole screen: 1 is black.
inline void ShadeScreen(const Toshi::TGUIScreen& screen, float darkness)
{
	const Toshi::TGUIColour colour(0, 0, 0, static_cast<unsigned char>(static_cast<int>(darkness * 255.0f)));
	screen.GetDisplayContext()->DrawFilledRectangle(0, 0, screen.GetWidth(), screen.GetHeight(), colour);
}

} // namespace jpog
