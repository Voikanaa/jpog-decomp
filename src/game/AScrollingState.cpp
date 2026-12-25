#include "game/AScrollingState.h"

#include "game/ACameraManager.h"
#include "game/AFollowCamera.h"
#include "game/AInputMap.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TInputInterface;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AScrollingState, AGameState)

namespace
{

constexpr float MAX_ROTATION = 0.075f; // for one frame, however long it was
constexpr int EDGE = 5;                // so near to the edge of the screen the pointer scrolls

float LimitRotation(float rotation)
{
	return rotation < MAX_ROTATION ? rotation : MAX_ROTATION;
}

// How far the mouse moved, in steps of 15.
float GetMouseSpeed(const TInputInterface::InputEvent& event, int axis, float limit)
{
	const float speed = static_cast<float>(event.GetMagnitudeInt(axis)) / 15.0f;
	const float atLeast = -limit < speed ? speed : -limit;
	return atLeast < limit ? atLeast : limit;
}

} // namespace

AScrollingState::AScrollingState() = default;
AScrollingState::~AScrollingState() = default;

void AScrollingState::SetAllowRotate(bool isAllowed)
{
	m_bAllowRotate = isAllowed;
}

void AScrollingState::SetAllowZoom(bool isAllowed)
{
	m_bAllowZoom = isAllowed;
}

void AScrollingState::SetAllowTranslate(bool isAllowed)
{
	m_bAllowTranslate = isAllowed;
}

void AScrollingState::LockToCenter(const TVector3& center, float radius)
{
	m_bLockedToCenter = true;
	m_vCenter = center;
	m_fRadius = radius;
}

void AScrollingState::DisableLockToCenter()
{
	m_bLockedToCenter = false;
}

void AScrollingState::ClampCameraFocal()
{
	ACamera* camera = ACameraManager::GetCameraManager()->GetActiveCamera();
	TVector3 offset;
	offset.Subtract(camera->GetFocalPoint(), m_vCenter);
	if (offset.MagnitudeSq() < m_fRadius * m_fRadius)
		return;
	offset.Normalise();
	offset.Multiply(m_fRadius);
	offset.Add(m_vCenter);
	camera->SetFocalPoint(offset, false);
}

void AScrollingState::OnActivate()
{
	AGameState::OnActivate();
}

void AScrollingState::OnDeactivate()
{
	AGameState::OnDeactivate();
}

bool AScrollingState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
	const float deltaTime = jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	const int doodad = event->GetDoodad();
	const auto clamp = [this]
	{
		if (m_bLockedToCenter)
			ClampCameraFocal();
	};

	switch (event->GetEventType())
	{
	case TInputInterface::EVENT_BUTTON_DOWN:
	case TInputInterface::EVENT_BUTTON_REPEAT:
	{
		// The key repeats on every update until it is released.
		const auto repeat = [&]
		{
			event->GetSource()->StartRepeat(doodad, 0.0f, 0.0f);
			return true;
		};
		if (m_bAllowTranslate)
		{
			using Push = void (ACamera::*)(float);
			constexpr struct
			{
				AGUICommands::eSimJPCommandEnum command;
				Push push;
			} DIRECTIONS[] = {{AGUICommands::COMMAND_UP, &ACamera::InputPushForwards},
			                  {AGUICommands::COMMAND_DOWN, &ACamera::InputPushBackwards},
			                  {AGUICommands::COMMAND_LEFT, &ACamera::InputPushLeft},
			                  {AGUICommands::COMMAND_RIGHT, &ACamera::InputPushRight}};
			for (const auto& direction : DIRECTIONS)
			{
				if (!IsInput(doodad, direction.command))
					continue;
				(camera.*direction.push)(deltaTime);
				repeat();
				clamp();
				return true;
			}
		}
		if (m_bAllowRotate)
		{
			if (IsInput(doodad, AGUICommands::COMMAND_ROTATE_LEFT))
			{
				camera.InputRotateLeft(LimitRotation(deltaTime));
				return repeat();
			}
			if (IsInput(doodad, AGUICommands::COMMAND_ROTATE_RIGHT))
			{
				camera.InputRotateRight(LimitRotation(deltaTime));
				return repeat();
			}
		}
		if (m_bAllowZoom)
		{
			if (IsInput(doodad, AGUICommands::COMMAND_ZOOM_IN))
			{
				camera.InputZoomIn(deltaTime + deltaTime);
				return repeat();
			}
			if (IsInput(doodad, AGUICommands::COMMAND_ZOOM_OUT))
			{
				camera.InputZoomOut(deltaTime + deltaTime);
				return repeat();
			}
		}
		break;
	}
	case TInputInterface::EVENT_AXIS_RELATIVE: // the mouse and its wheel
		if (IsInput(doodad, AGUICommands::COMMAND_CAMERA_TRANSLATE))
		{
			if (jpog::IsCommandDown(AGUICommands::COMMAND_MODIFIER_TRANSLATE))
			{
				if (!m_bAllowTranslate)
					break;
				const float right = GetMouseSpeed(*event, 0, 4.0f);
				const float back = GetMouseSpeed(*event, 1, 4.0f);
				camera.InputPushForwards(back * -deltaTime);
				camera.InputPushRight(deltaTime * right);
				clamp();
				return true;
			}
			if (jpog::IsCommandDown(AGUICommands::COMMAND_MODIFIER_ZOOM_ROTATE))
			{
				const float right = GetMouseSpeed(*event, 0, 3.6f);
				const float back = GetMouseSpeed(*event, 1, 4.0f);
				if (m_bAllowRotate)
				{
					const float rotation = LimitRotation(deltaTime * right);
					camera.InputRotateRight(-MAX_ROTATION < rotation ? rotation : -MAX_ROTATION);
				}
				if (m_bAllowZoom)
					camera.InputZoomOut(deltaTime * back);
				return true;
			}
		}
		else if (IsInput(doodad, AGUICommands::COMMAND_CAMERA_ZOOM_ROTATE) && m_bAllowZoom)
		{
			camera.InputZoomOut(event->GetMagnitudeFloat(1) * -deltaTime * 6.0f);
			return true;
		}
		break;
	case TInputInterface::EVENT_AXIS_ABSOLUTE: // a stick
		if (IsInput(doodad, AGUICommands::COMMAND_CAMERA_ZOOM_ROTATE))
		{
			if (m_bAllowRotate) // to the left it isn't limited, as in the original
				camera.InputRotateRight(LimitRotation(event->GetMagnitudeFloat(0) * deltaTime));
			if (m_bAllowZoom)
				camera.InputZoomOut(event->GetMagnitudeFloat(1) * deltaTime);
			if (m_bAllowRotate || m_bAllowZoom)
				return true;
		}
		else if (IsInput(doodad, AGUICommands::COMMAND_CAMERA_TRANSLATE) && m_bAllowTranslate)
		{
			const float right = event->GetMagnitudeFloat(0);
			const float back = event->GetMagnitudeFloat(1);
			camera.InputPushForwards(back * -deltaTime);
			camera.InputPushRight(deltaTime * right);
			clamp();
			return true;
		}
		break;
	default:
		break;
	}
	return AGameState::ProcessInput(event, map);
}

// The pointer at an edge moves the camera, and in a corner it also rotates.
bool AScrollingState::OnUpdate(float deltaTime)
{
	const Toshi::TGUIScreen& screen = *jpog::GetGUIScreen();
	// Only the first size of the screen counts, as in the original.
	static const int RIGHT = screen.GetWidth() - EDGE;
	static const int BOTTOM = screen.GetHeight() - EDGE;
	if (!AInputMap::GetInputMap()->IsFlagSet(AInputMap::FLAG_EDGE_SCROLL))
		return ARootState::OnUpdate(deltaTime);

	ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
	const auto push = [&](int right, int forwards)
	{
		if (right != 0)
			camera.InputPushRight(right > 0 ? deltaTime : -deltaTime);
		if (forwards != 0)
			camera.InputPushForwards((forwards > 0 ? deltaTime : -deltaTime) * 2.0f);
		if (m_bLockedToCenter)
			ClampCameraFocal();
	};
	const int x = screen.GetPointerPositionX();
	const int y = screen.GetPointerPositionY();
	const bool isLeft = x <= EDGE;
	const bool isRight = x >= RIGHT;
	const bool isTop = y <= EDGE;
	const bool isBottom = y >= BOTTOM;
	const bool isInCorner = (isLeft || isRight) && (isTop || isBottom);
	if (isInCorner && m_bAllowRotate && !camera.IsA(AFollowCamera::m_sClass)) // even if it may only rotate
	{
		if (isLeft)
			camera.InputRotateLeft(LimitRotation(deltaTime));
		else
			camera.InputRotateRight(LimitRotation(deltaTime));
		push(isLeft ? -1 : 1, isTop ? 1 : -1);
	}
	if (m_bAllowTranslate && !isInCorner)
	{
		if (isLeft || isRight)
			push(isLeft ? -1 : 1, 0);
		else if (isTop || isBottom)
			push(0, isTop ? 1 : -1);
	}
	return ARootState::OnUpdate(deltaTime);
}
