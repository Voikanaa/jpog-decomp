#include "game/ADemoState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ALostControllerState.h"
#include "game/ParkState.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADemoState, AGameState)

const ADemoState::ADemoNode ADemoState::s_aDemoSteps[][DEMO_COUNT] = {
    // moving, rotating, zooming
    {{FLAG_WAIT, 0.5f}, {FLAG_WAIT, 0.5f}, {FLAG_WAIT, 0.5f}},
    {{FLAG_LEFT, 0.5f}, {FLAG_LEFT, 0.75f}, {FLAG_FORWARDS, 1.0f}},
    {{FLAG_WAIT, 0.5f}, {FLAG_WAIT, 0.5f}, {FLAG_WAIT, 0.5f}},
    {{FLAG_RIGHT, 1.0f}, {FLAG_RIGHT, 1.5f}, {FLAG_BACKWARDS, 2.0f}},
    {{FLAG_WAIT, 0.5f}, {FLAG_WAIT, 0.5f}, {FLAG_WAIT, 0.5f}},
    {{FLAG_LEFT, 0.5f}, {FLAG_LEFT, 0.75f}, {FLAG_FORWARDS, 1.0f}},
    {{FLAG_WAIT, 0.5f}, {FLAG_WAIT, 0.5f}, {FLAG_WAIT, 0.5f}},
    {{FLAG_FORWARDS, 0.5f}, {FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}},
    {{FLAG_WAIT, 0.5f}, {FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}},
    {{FLAG_BACKWARDS, 1.0f}, {FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}},
    {{FLAG_WAIT, 0.5f}, {FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}},
    {{FLAG_FORWARDS, 0.5f}, {FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}},
    {{FLAG_WAIT, 0.5f}, {FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}},
    {{FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}},
    {{FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}, {FLAG_FINISHED, 1.0f}},
};

ADemoState::ADemoState() = default;

ADemoState::ADemoState(DEMOMODE mode)
    : m_eMode(mode), m_uiFlags(s_aDemoSteps[0][mode].m_uiFlags), m_fTimeLeft(s_aDemoSteps[0][mode].m_fTime)
{
}

ADemoState::~ADemoState() = default;

void ADemoState::ProcessControllerLoss(Toshi::TInputDevice*)
{
	TransferControl(new ALostControllerState());
}

bool ADemoState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	return !jpog::IsMissionPaused() || AGameState::ProcessInput(event, map);
}

bool ADemoState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	return !jpog::IsMissionPaused() || AGameState::ProcessCommand(command, widget);
}

bool ADemoState::OnUpdate(float deltaTime)
{
	if (jpog::IsMissionPaused())
		return ARootState::OnUpdate(deltaTime);
	m_fTimeLeft -= deltaTime;
	if (IsFinished())
		return ARootState::OnUpdate(deltaTime);
	if (m_fTimeLeft <= 0.0f)
	{
		m_uiFlags &= ~s_aDemoSteps[m_iStep][m_eMode].m_uiFlags;
		const ADemoNode& step = s_aDemoSteps[++m_iStep][m_eMode];
		m_uiFlags |= step.m_uiFlags;
		m_fTimeLeft = step.m_fTime;
		return ARootState::OnUpdate(deltaTime);
	}

	ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
	const auto isStep = [&](unsigned int flag) { return (m_uiFlags & flag) != 0; };
	switch (m_eMode)
	{
	case DEMO_MOVE:
		if (isStep(FLAG_LEFT))
			camera.InputPushLeft(deltaTime);
		else if (isStep(FLAG_RIGHT))
			camera.InputPushRight(deltaTime);
		else if (isStep(FLAG_FORWARDS))
			camera.InputPushForwards(deltaTime);
		else if (isStep(FLAG_BACKWARDS))
			camera.InputPushBackwards(deltaTime);
		break;
	case DEMO_ROTATE:
		if (isStep(FLAG_LEFT))
			camera.InputRotateLeft(deltaTime);
		else if (isStep(FLAG_RIGHT))
			camera.InputRotateRight(deltaTime);
		break;
	case DEMO_ZOOM:
		if (isStep(FLAG_FORWARDS))
			camera.InputZoomIn(deltaTime);
		else if (isStep(FLAG_BACKWARDS))
			camera.InputZoomOut(deltaTime);
		break;
	default:
		break;
	}
	return ARootState::OnUpdate(deltaTime);
}

bool ADemoState::IsFinished()
{
	return (m_uiFlags & FLAG_FINISHED) != 0;
}
