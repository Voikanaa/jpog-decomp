#pragma once

#include "common/layout.h"
#include "toshi/kernel/math/TMatrix44.h"

// Where something is in the world and how it is turned (SimJP.exe, which defines it inline).
class ATransform : public Toshi::TMatrix44
{
public:
	ATransform() = default;
	explicit ATransform(const Toshi::TMatrix44& matrix) : TMatrix44(matrix) {}
	// `local` inside `parent`.
	ATransform(const ATransform& parent, const ATransform& local) : TMatrix44(parent) { Multiply(local); }
};

JPOG_ASSERT_SIZE(ATransform, 0x40);
