#pragma once

#include "common/layout.h"

namespace Toshi
{

// In pixels. The original has it inline only; the names of the members are ours.
class TGUIRectangle
{
public:
	int iX = 0;
	int iY = 0;
	int iWidth = 0;
	int iHeight = 0;
};

JPOG_ASSERT_SIZE(TGUIRectangle, 16);

// Where something is in a larger space, across or down (our names).
enum TGUIAlignment : int
{
	ALIGN_CENTRE,
	ALIGN_START, // left or top
	ALIGN_END,
	ALIGN_STRETCH,
};

} // namespace Toshi
