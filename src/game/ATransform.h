#pragma once

#include "common/layout.h"
#include "toshi/kernel/math/TMatrix44.h"

// Where something is in the world and how it is turned (SimJP.exe, which defines it inline).
class ATransform : public Toshi::TMatrix44
{
};

JPOG_ASSERT_SIZE(ATransform, 0x40);
