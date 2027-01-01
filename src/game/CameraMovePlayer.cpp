#include "game/CameraMovePlayer.h"

#include "game/ACameraManager.h"
#include "game/AFreeCamera.h"
#include "game/GameKernel.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"

void jpog::CameraMovePlayer::TakeCamera()
{
	m_oPreRenderListener.Disconnect();
	m_oPreRenderListener.Connect(&GetPreRenderEmitter(), this, OnPreRenderEventHandler, 0);
	ACameraManager& cameras = *ACameraManager::GetCameraManager();
	cameras.GetActiveCamera()->StopAllInterpolations();
	if (!cameras.GetActiveCamera()->IsExactly(AFreeCamera::m_sClass))
		cameras.SetCameraType(&AFreeCamera::m_sClass);
	cameras.GetActiveCamera()->SetDistance(0.0f, false);
	cameras.GetActiveCamera()->SetAutoFieldOfView(false);
}

void jpog::CameraMovePlayer::Start(ACameraMove::Transition* transition, float time)
{
	m_pTransition = transition;
	m_fTime = time;
	m_bPlaying = true;
}

void jpog::CameraMovePlayer::Update(float deltaTime)
{
	if (!m_bPlaying)
		return;
	const float length = m_pTransition->GetLength();
	m_fTime += deltaTime;
	if (m_fTime < length)
		m_pTransition->GetFrameData(m_fTime, m_oCamera);
	else
	{
		m_pTransition->GetFrameData(length, m_oCamera);
		m_bPlaying = false;
	}
	ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
	if (!camera.IsExactly(AFreeCamera::m_sClass))
		return;
	camera.SetFocalPoint(m_oCamera.GetPosition(), false);
	Toshi::TQuaternion orientation;
	m_oCamera.GetFacing(orientation);
	camera.SetFacing(orientation);
	camera.SetFieldOfView(m_oCamera.GetFieldOfView());
}

bool jpog::CameraMovePlayer::OnPreRenderEventHandler(CameraMovePlayer* player, ARenderer*, ARenderer::PreRenderEvent*)
{
	player->Update(GetGameKernel()->GetScheduler()->GetCurrentTimeDelta());
	return true;
}
