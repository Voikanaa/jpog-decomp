#pragma once

#include "game/AFeatureInfo.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"

#include <functional>

namespace jpog::test
{

// The park that ASaveData writes about, and what it saves or loads as the root task.
inline ParkSummary g_oPark;
inline AVisitorTypeInfo::VisitorExperienceType g_eNextVisitor = AVisitorTypeInfo::EXPERIENCE_NEUTRAL;
inline std::function<void(ASaveData&)> g_fnRootTask;

inline Toshi::TRandom g_oRandom;

// The park's terrain; flat without it.
inline std::function<float(float x, float z)> g_fnGroundHeight;
inline float g_fVisibility = 1.0f; // from any place to another; they are obstructed below 1

inline AFeatureInfo g_oFeatures;

// Loading a saved game.
inline bool g_bIsLoading = false;
inline float g_fLoadingProgress = 0.0f;

} // namespace jpog::test
