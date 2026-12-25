#pragma once

#include "game/ASteerManager.h"

namespace jpog
{

constexpr int MAX_STEER_LINES = 100;

// How far a circle has to move to get away from the lines that ASteerManager::ComputeLineDatabase finds: those along x
// push it along z and the other way round. Returns how many do.
int PushFromLines(const ASteerLine* lines, int numLines, int numHorizontal, const Toshi::TVector2& centre, float radius,
                  Toshi::TVector2& push);

} // namespace jpog
