#pragma once

// What ARenderer and the preview of an island need of the running game, besides ParkState.h, StateLink.h and
// UnitLink.h. Each program that uses it (jpog.exe, the tests) defines these functions.

namespace Toshi
{
class TLString;
class TTask;
} // namespace Toshi

namespace jpog
{

// ARootTask::IsRenderWorld: there is a park, and it is shown.
bool IsParkDrawn();
void QuitGame();
// ARenderer::OnUpdate: the next picture of everything, for a thirtieth of a second.
void DrawFrame();
void ShowLoadingMessage(const Toshi::TLString& message); // of the ARenderer, at once
// AApplication::GetUpdate1RootTask: the parent of what is updated first.
Toshi::TTask* GetFirstUpdateTask();
void SetFarClip(float distance); // of the ARenderer

} // namespace jpog
