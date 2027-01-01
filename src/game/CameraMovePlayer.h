#pragma once

#include "game/ACameraMove.h"

namespace jpog
{

// Moves the game's camera along a transition. The original isn't exported either.
//
// Deviation: it listens to ARenderer's PreRenderEvent. The renderer isn't written yet, so here its owner calls Update.
class CameraMovePlayer
{
public:
	// Switches to an AFreeCamera.
	void TakeCamera();
	void ReleaseCamera() { m_bHasCamera = false; }

	void Start(ACameraMove::Transition* transition, float time); // doesn't own it
	void Stop() { m_bPlaying = false; }                          // it also stops at the end
	bool IsPlaying() const { return m_bPlaying; }
	float GetTime() const { return m_fTime; }

	void Update(float deltaTime);

private:
	ACameraMove::Transition* m_pTransition = nullptr;
	float m_fTime = 0.0f;
	bool m_bPlaying = false;
	bool m_bHasCamera = false;
	ACameraMove::Camera m_oCamera;
};

} // namespace jpog
