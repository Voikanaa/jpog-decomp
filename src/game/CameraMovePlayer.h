#pragma once

#include "game/ACameraMove.h"
#include "game/ARenderer.h"

namespace jpog
{

// Moves the game's camera along a transition, before each picture (ARenderer's PreRenderEvent). The original isn't
// exported either.
class CameraMovePlayer
{
public:
	// Switches to an AFreeCamera.
	void TakeCamera();
	void ReleaseCamera() { m_oPreRenderListener.Disconnect(); }

	void Start(ACameraMove::Transition* transition, float time); // doesn't own it
	void Stop() { m_bPlaying = false; }                          // it also stops at the end
	bool IsPlaying() const { return m_bPlaying; }
	float GetTime() const { return m_fTime; }

private:
	void Update(float deltaTime);
	static bool TSTDCALL OnPreRenderEventHandler(CameraMovePlayer* player, ARenderer* renderer,
	                                             ARenderer::PreRenderEvent* event);

	Toshi::TListener<CameraMovePlayer, ARenderer, ARenderer::PreRenderEvent> m_oPreRenderListener;
	ACameraMove::Transition* m_pTransition = nullptr;
	float m_fTime = 0.0f;
	bool m_bPlaying = false;
	ACameraMove::Camera m_oCamera;
};

} // namespace jpog
