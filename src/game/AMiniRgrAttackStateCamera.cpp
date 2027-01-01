// The camera behind, above and in the helicopter, and the ring on the ground below it; see AMiniRgrAttackState.cpp.

#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AFollowCamera.h"
#include "game/ALocator.h"
#include "game/AMiniGameFollowCamera.h"
#include "game/AMiniRgrAttackState.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/GameKernel.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"

#include <cmath>

using namespace ACameraMove;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TQuaternion;
using Toshi::TVector3;

const ANamedAnimation AMiniRgrAttackState::ms_oBehindToAboveAnim("spcl_zoom2");
const ANamedAnimation AMiniRgrAttackState::ms_oAboveToDropLureAnim("*UNKNOWN*");
const ANamedAnimation AMiniRgrAttackState::ms_oAboveToRescueVisitorAnim("spcl_zoom3");
const ANamedAnimation AMiniRgrAttackState::ms_oBehindToShooterAnim("spcl_zoom");
const TCString AMiniRgrAttackState::ms_oRescueAnimLocator("Point20");
const TCString AMiniRgrAttackState::ms_oLockOnAnimLocator("point09");
const TCString AMiniRgrAttackState::ms_coUtilModeTargetFilename("Data/Models/ring");
const float AMiniRgrAttackState::ms_cfUtilModeTargetPulseTime = TMath::PI / 0.5f; // the angle per second
const float AMiniRgrAttackState::ms_cfUtilModeTargetAmplitude = 0.25f;
const float AMiniRgrAttackState::ms_cfUtilModeTargetMinSize = 1.0f;
const float AMiniRgrAttackState::ms_cfPosAboveVertAngle = -(TMath::HALF_PI * 0.55f);
const float AMiniRgrAttackState::ms_cfPosAboveHorizAngle = 0.0f;
const float AMiniRgrAttackState::ms_cfPosAboveDist = 15.0f;
const float AMiniRgrAttackState::ms_cfPosBehindVertAngle = -(TMath::PI * 0.15f);
const float AMiniRgrAttackState::ms_cfPosBehindHorizAngle = 0.0f;
const float AMiniRgrAttackState::ms_cfPosBehindDist = 0.0f;
const float AMiniRgrAttackState::ms_cfCameraMoveBlendTime = 0.2f;

namespace
{

constexpr float FORWARDS_ABOVE = 8.0f;

// Turns a model, which looks along another axis, to a direction on the ground.
TQuaternion GetModelRotation(const TVector3& direction)
{
	static const float half = static_cast<float>(std::sqrt(2.0)) / 2.0f;
	static const TQuaternion upright(0.0f, half, -half, 0.0f);
	TQuaternion rotation;
	rotation.SetFromEulerRollPitchYaw(
	    0.0f, static_cast<float>(std::atan2(static_cast<double>(direction.x), static_cast<double>(direction.z))), 0.0f);
	rotation *= upright;
	return rotation;
}

} // namespace

void AMiniRgrAttackState::CreateTransitions()
{
	constexpr float TIME_SCALE = 0.5f;
	constexpr float STRAIGHT_TIME = 0.3f;
	AAnimatableObject* object = GetCopter()->GetAnimatableObject();
	ALocator* locator = object->GetLocatorSet()->GetLocator(ms_oLockOnAnimLocator);
	const auto start = [this] { return new ReferenceTransition(&m_oMoveStart); };
	const auto end = [this] { return new ReferenceTransition(&m_oMoveEnd); };
	const auto lockOn = [&] { return new AttachmentTransition(object, ms_oBehindToShooterAnim, locator); };
	const auto set = [this](CameraPosition from, CameraPosition to, Transition* transition)
	{ m_apTransitions[from][to].reset(transition); };
	const auto blend = [&](float time) { return new BlendTransition(start(), end(), 0.0f, time); };

	set(CAMERA_POS_BEHIND, CAMERA_POS_SHOOTER,
	    new BlendTransition(start(), new TimeScaleTransition(lockOn(), TIME_SCALE), 0.0f, ms_cfCameraMoveBlendTime));
	set(CAMERA_POS_SHOOTER, CAMERA_POS_BEHIND,
	    new BlendInOutTransition(start(), new TimeScaleTransition(new ReverseTransition(lockOn()), TIME_SCALE), end(),
	                             ms_cfCameraMoveBlendTime));
	set(CAMERA_POS_BEHIND, CAMERA_POS_ABOVE, blend(STRAIGHT_TIME));
	set(CAMERA_POS_ABOVE, CAMERA_POS_BEHIND, blend(STRAIGHT_TIME));
	set(CAMERA_POS_ABOVE, CAMERA_POS_RESCUE, blend(0.0f));
	set(CAMERA_POS_RESCUE, CAMERA_POS_ABOVE, blend(0.0f));
	set(CAMERA_POS_RESCUE, CAMERA_POS_BEHIND, blend(0.0f));
}

// Moving the camera

bool AMiniRgrAttackState::IsCameraMoveRunning() const
{
	return m_oCameraPlayer.IsPlaying() || m_eCameraPosition == CAMERA_POS_MOVING;
}

void AMiniRgrAttackState::SetStateWithCameraMove(State state, CameraPosition position)
{
	StartCameraMove(position);
	SetState(STATE_NONE);
	m_bStatePending = true;
	m_ePendingState = state;
}

// The park waits for the camera. Without a transition it is there in the next frame.
void AMiniRgrAttackState::StartCameraMove(CameraPosition position)
{
	m_bStatePending = false;
	if (m_eCameraPosition == CAMERA_POS_MOVING)
		return;
	AParkManager::GetParkManager()->Pause(true);
	const CameraPosition from = m_eCameraPosition;
	if (from != position)
	{
		if (Transition* transition = m_apTransitions[from][position].get())
		{
			m_oMoveStart.GetCamera().SetFrom(*ACameraManager::GetCameraManager()->GetActiveCamera());
			SetCameraPos(position);
			UpdateCamera(m_oMoveEnd.GetCamera(), position);
			SetCameraType(CAMERA_NONE);
			m_oCameraPlayer.TakeCamera();
			m_oCameraPlayer.Start(transition, 0.0f);
		}
		m_eNextCameraPosition = position;
	}
	m_eCameraPosition = CAMERA_POS_MOVING;
}

void AMiniRgrAttackState::StopCameraMove()
{
	if (m_eCameraPosition != CAMERA_POS_MOVING)
		return;
	m_oCameraPlayer.Stop();
	AParkManager::GetParkManager()->Pause(false);
	m_oCameraPlayer.ReleaseCamera();
	const ACamera& last = *ACameraManager::GetCameraManager()->GetActiveCamera();
	const TVector3 position = last.GetPosition();
	TVector3 facing;
	last.GetFacing(facing);

	SetCameraType(CAMERA_NONE);
	SetCameraPos(m_eNextCameraPosition);
	ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
	if (camera.IsExactly(AMiniGameFollowCamera::m_sClass))
	{
		// Goes on from where the move ended.
		auto& follow = static_cast<AMiniGameFollowCamera&>(camera);
		const float distance = follow.GetDesiredDist();
		follow.SetDistance(distance, false);
		follow.SetPitch(m_fFollowCameraPitch, false);
		follow.StopMoving();
		follow.SetAutoFieldOfView(false);
		follow.SetFocalPoint(position + facing * follow.GetDesiredDist(), false);
		follow.SetFacing(facing);
		follow.ClearInterpolateFlag();
	}
	if (!m_bStatePending)
		return;
	SetState(m_ePendingState);
	m_bStatePending = false;
}

void AMiniRgrAttackState::SetCameraPos(CameraPosition position)
{
	switch (position)
	{
	case CAMERA_POS_ABOVE:
		m_fFollowCameraYaw = ms_cfPosAboveHorizAngle;
		m_fFollowCameraPitch = ms_cfPosAboveVertAngle;
		m_fFollowCameraExtraDistance = ms_cfPosAboveDist;
		SetCameraType(CAMERA_FOLLOW);
		break;
	case CAMERA_POS_BEHIND:
		m_fFollowCameraYaw = ms_cfPosBehindHorizAngle;
		m_fFollowCameraPitch = ms_cfPosBehindVertAngle;
		m_fFollowCameraExtraDistance = ms_cfPosBehindDist;
		SetCameraType(CAMERA_FOLLOW);
		break;
	case CAMERA_POS_SHOOTER:
		SetCameraType(CAMERA_SCOPE);
		break;
	case CAMERA_POS_RESCUE:
	{
		SetCameraType(CAMERA_FREE);
		Camera view;
		UpdateCamera(view, CAMERA_POS_RESCUE);
		ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
		TQuaternion orientation;
		view.GetFacing(orientation);
		camera.SetDistance(0.0f, false);
		camera.SetFocalPoint(view.GetPosition(), false);
		camera.SetFacing(orientation);
		break;
	}
	default:
		break;
	}
	m_eCameraPosition = position;
}

void AMiniRgrAttackState::UpdateCamera(Camera& camera, CameraPosition position)
{
	TVector3 place;
	TQuaternion orientation;
	switch (position)
	{
	case CAMERA_POS_ABOVE:
		AFollowCamera::CalcCameraParameters(GetOwner(), ms_cfPosAboveHorizAngle, ms_cfPosAboveVertAngle, place,
		                                    orientation, FORWARDS_ABOVE, ms_cfPosAboveDist);
		break;
	case CAMERA_POS_BEHIND:
		AFollowCamera::CalcCameraParameters(GetOwner(), ms_cfPosBehindHorizAngle, ms_cfPosBehindVertAngle, place,
		                                    orientation, 0.0f, ms_cfPosBehindDist);
		break;
	case CAMERA_POS_RESCUE:
	{
		ASteer& steer = GetCopter()->GetSteer();
		TQuaternion turned;
		m_oRescueCamera.GetFacing(turned);
		orientation = GetModelRotation(steer.GetFacingDir());
		TQuaternion::RotateVector(place, orientation, m_oRescueCamera.GetPosition());
		orientation *= turned;
		place = steer.GetPosition() + place;
		break;
	}
	default:
		return;
	}
	camera.SetPosition(place);
	camera.SetFacing(orientation);
}

bool AMiniRgrAttackState::OnCameraUpdate(DynamicCameraTransition* transition, DynamicCameraUpdateEvent*)
{
	UpdateCamera(transition->GetCamera(), m_eNextCameraPosition);
	return true;
}

bool AMiniRgrAttackState::OnCameraUpdateHandler(AMiniRgrAttackState* state, DynamicCameraTransition* transition,
                                                DynamicCameraUpdateEvent* event)
{
	return state->OnCameraUpdate(transition, event);
}

// The ring

void AMiniRgrAttackState::SetUtilModeTargetEnable(bool isEnabled)
{
	m_pRing->SetVisible(isEnabled);
	m_pRing->SetRender(isEnabled, true);
	m_oPreRenderListener.Disconnect();
	if (isEnabled)
		m_oPreRenderListener.Connect(&jpog::GetPreRenderEmitter(), this, OnPreRenderEventHandler, 0);
}

float AMiniRgrAttackState::CalcTerrainIntersectDist(const TVector3& from, const TVector3& direction, float maxDistance,
                                                    float height)
{
	float distance = 0.0f;
	float step = 10.0f;
	while (distance < maxDistance && step >= 1.0f)
	{
		const TVector3 point = from + direction * distance;
		TVector3 ground = point;
		if (!AParkManager::GetTerrain()->SafeGetHeight(ground))
			return -1.0f;
		if (height - ground.y > -point.y)
		{
			distance -= step;
			step /= 2.0f;
		}
		distance += step;
	}
	return distance >= 0.0f && distance < maxDistance ? distance : -1.0f;
}

// The ring is in front of the helicopter, and the player aims through it at the ground. It pulses while there is
// somebody to rescue. The original also puts it back into the scene while there is nobody.
bool AMiniRgrAttackState::OnPreRenderEvent(ARenderer*, ARenderer::PreRenderEvent*)
{
	constexpr float RING_DISTANCE = 5.0f;
	constexpr float MAX_DISTANCE = 50.0f;
	ASteer& steer = GetCopter()->GetSteer();
	const TVector3 facing = steer.GetFacingDir();
	m_oRingPosition = steer.GetPosition() + facing * RING_DISTANCE;
	m_pRing->SetTranslateDirect(m_oRingPosition);
	m_pRing->SetQuatDirect(GetModelRotation(facing));
	float scale = 1.0f;
	if (m_pUtilTarget)
	{
		const double angle = static_cast<double>(ms_cfUtilModeTargetPulseTime * m_fRingTime);
		scale = static_cast<float>(std::cos(angle)) * ms_cfUtilModeTargetAmplitude + ms_cfUtilModeTargetMinSize;
		m_fRingTime += jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	}
	else
	{
		m_fRingTime = 0.0f;
	}
	m_pRing->SetScaleDirect(scale);

	TVector3 sight = m_oRingPosition - ACameraManager::GetCameraManager()->GetActiveCamera()->GetPosition();
	sight.Normalise();
	m_oTargetPosition = m_oRingPosition + sight * CalcTerrainIntersectDist(m_oRingPosition, sight, MAX_DISTANCE, 0.0f);
	AParkManager::GetTerrain()->ClampPositionToTerrain(m_oTargetPosition);
	return true;
}

bool AMiniRgrAttackState::OnPreRenderEventHandler(AMiniRgrAttackState* state, ARenderer* renderer,
                                                  ARenderer::PreRenderEvent* event)
{
	return state->OnPreRenderEvent(renderer, event);
}
