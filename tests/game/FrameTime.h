#pragma once

#include "toshi/kernel/TScheduler.h"

namespace jpog::test
{

// Lets the tests set the length of a frame, which the scheduler otherwise measures.
template <auto member> struct FrameTimeAccess
{
	friend void SetFrameTime(Toshi::TScheduler& scheduler, float time) { scheduler.*member = time; }
};
template struct FrameTimeAccess<&Toshi::TScheduler::m_fCurrentTimeDelta>;
void SetFrameTime(Toshi::TScheduler& scheduler, float time);

} // namespace jpog::test
