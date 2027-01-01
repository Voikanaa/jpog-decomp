#pragma once

// What ARenderer and the preview of an island need of the running game, besides ParkState.h, StateLink.h and
// UnitLink.h. Each program that uses it (jpog.exe, the tests) defines these functions.

namespace jpog
{

// ARootTask::IsRenderWorld: there is a park, and it is shown.
bool IsParkDrawn();
// The player has closed the window.
void QuitGame();
void SetFarClip(float distance); // of the ARenderer

} // namespace jpog
