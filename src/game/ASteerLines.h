#pragma once

#include "game/ASteerManager.h"

namespace jpog
{

constexpr int MAX_STEER_LINES = 100;

// How far a circle has to move to get away from the lines that ASteerManager::ComputeLineDatabase finds: those along x
// push it along z and the other way round. Returns how many do.
int PushFromLines(const ASteerLine* lines, int numLines, int numHorizontal, const Toshi::TVector2& centre, float radius,
                  Toshi::TVector2& push);

// Moves a circle from `from` to `to`: it stops at the first line in its way and then slides along it, `maxSteps` - 1
// times at most. `from` is where it ends.
void MoveAlongLines(Toshi::TVector2& from, Toshi::TVector2& to, const ASteerLine* lines, int numLines,
                    int numHorizontal, float radius, int maxSteps);

} // namespace jpog
