#include "game/AScriptMoveState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ALostControllerState.h"
#include "game/AParkManager.h"
#include "game/AScriptMoveManager.h"
#include "game/CameraMovePlayer.h"
#include "game/StateLink.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <utility>

using namespace Toshi;
using Commands = AGUICommands;

JPOG_DEFINE_CLASS(AScriptMoveState, AScrollingState)

const float AScriptMoveState::ms_cfCameraSpeed = 35.0f;

namespace
{

constexpr const char* WORLD_CAMERA = "AWorldCamera";

ACamera& GetCamera()
{
	return *ACameraManager::GetCameraManager()->GetActiveCamera();
}

// The controller's pad and sticks, which would move the camera.
bool IsControllerDirection(int doodad)
{
	using Controller = TInputDeviceController;
	return (doodad >= Controller::DPAD_UP && doodad <= Controller::DPAD_LEFT) || doodad == 0x10007 ||
	       doodad == 0x10008 || (doodad >= Controller::STICK_BUTTON_FIRST && doodad < Controller::STICK_LEFT) ||
	       doodad == Controller::STICK_DPAD;
}

} // namespace

AScriptMoveState::AScriptMoveState() : m_pPlayer(std::make_unique<jpog::CameraMovePlayer>())
{
	SetState(SCRIPT_IDLE);
}

AScriptMoveState::AScriptMoveState(ACameraMove::Transition* transition, bool isFromHere, ARootState* nextState,
                                   float darkenTime, float blackTime, float brightenTime)
    : m_pTransition(transition), m_pPlayer(std::make_unique<jpog::CameraMovePlayer>()), m_bIsMission(true),
      m_bIsFromHere(isFromHere),
      m_pNextDissolveState(new ADissolveState(nextState, darkenTime, blackTime, brightenTime))
{
	SetState(SCRIPT_IDLE);
}

AScriptMoveState::~AScriptMoveState()
{
	if (!m_bIsMission)
		delete m_pTransition;
	delete m_pNextDissolveState;
	delete m_pEnd;
	delete m_pLastKey;
}

void AScriptMoveState::ProcessControllerLoss(TInputDevice*)
{
	TransferControl(new ALostControllerState());
}

bool AScriptMoveState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	if (m_eState == SCRIPT_STARTING || m_eState == SCRIPT_PLAYING)
	{
		const TInputInterface::EventType type = event->GetEventType();
		if (type != TInputInterface::EVENT_BUTTON_DOWN && type != TInputInterface::EVENT_BUTTON_REPEAT)
			return true;
		if (IsControllerDirection(event->GetDoodad()))
			return true;
	}
	return AScrollingState::ProcessInput(event, map);
}

bool AScriptMoveState::ProcessCommand(Commands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	bool isDone = false;
	switch (m_eState)
	{
	case SCRIPT_IDLE:
		isDone = ProcessCommand_Idle(command);
		break;
	case SCRIPT_RECORDING:
		isDone = ProcessCommand_Recording(command);
		break;
	case SCRIPT_RECORDED:
		isDone = ProcessCommand_FinishedRecording(command);
		break;
	case SCRIPT_STARTING:
	case SCRIPT_PLAYING:
		if (command == Commands::COMMAND_CANCEL || command == Commands::COMMAND_BACK ||
		    command == Commands::COMMAND_CLOSE)
		{
			Stop();
			isDone = true;
		}
		break;
	case SCRIPT_STOPPED:
	case SCRIPT_LEAVING:
		break;
	}
	return isDone || AGameState::ProcessCommand(command, widget);
}

bool AScriptMoveState::OnUpdate(float deltaTime)
{
	switch (m_eState)
	{
	case SCRIPT_STARTING:
		m_pPlayer->TakeCamera();
		m_pPlayer->Start(m_pTransition, m_fTime);
		SetState(SCRIPT_PLAYING);
		GetHUDState().SetHUD(AGUIGameHUD::HUD_NONE);
		break;
	case SCRIPT_PLAYING:
		if (!m_pPlayer->IsPlaying())
			Stop();
		break;
	case SCRIPT_LEAVING:
		RemoveSelf();
		return true;
	default:
		break;
	}
	const bool result = AScrollingState::OnUpdate(deltaTime);
	m_pPlayer->Update(deltaTime); // see CameraMovePlayer
	return result;
}

void AScriptMoveState::OnInsertion()
{
	if (m_pNextDissolveState != nullptr)
		m_oDissolveListener.Connect(&m_pNextDissolveState->GetDissolveEventEmitter(), this, OnDissolveEvent, 0);
	AGameState::OnInsertion();
	m_oFeatureLock.Lock();
}

void AScriptMoveState::OnRemoval()
{
	m_oFeatureLock.Unlock();
	AGameState::OnRemoval();
}

void AScriptMoveState::OnActivate()
{
	if (!m_bIsMission)
		AParkManager::GetParkManager()->Pause(true);
	if (m_pTransition != nullptr)
	{
		if (m_eState == SCRIPT_STOPPED)
			SetState(SCRIPT_RECORDED);
		else if (m_eState == SCRIPT_IDLE || m_eState == SCRIPT_PLAYING)
			Play();
	}
	AParkManager::GetParkManager()->SetTimeCritical(true);
	AScrollingState::OnActivate();
	jpog::SetPointerVisible(false);
}

void AScriptMoveState::OnDeactivate()
{
	if (!m_bIsMission)
		AParkManager::GetParkManager()->Pause(false);
	if (m_eState == SCRIPT_PLAYING)
	{
		m_fTime = m_pPlayer->GetTime();
		m_pPlayer->ReleaseCamera();
		AScriptMoveEvent event{AScriptMoveEvent::MOVE_INTERRUPTED};
		m_oMoveEmitter.Throw(&event);
	}
	AParkManager::GetParkManager()->SetTimeCritical(false);
	AScrollingState::OnDeactivate();
}

bool AScriptMoveState::ParentAllowed(ARootState&)
{
	return true;
}

TEmitter<AScriptMoveState, AScriptMoveState::AScriptMoveEvent>& AScriptMoveState::GetScriptMoveEventEmitter()
{
	return m_oMoveEmitter;
}

ADissolveState* AScriptMoveState::GetNextDissolveState()
{
	return m_pNextDissolveState;
}

bool AScriptMoveState::IsPlaying() const
{
	return m_eState == SCRIPT_PLAYING;
}

bool AScriptMoveState::IsRecording() const
{
	return m_eState == SCRIPT_RECORDING;
}

void AScriptMoveState::StartRecording(const RecordMode& mode)
{
	SetState(SCRIPT_RECORDING);
	delete std::exchange(m_pTransition, nullptr);
	delete std::exchange(m_pLastKey, nullptr);
	m_iNumKeys = 0;
	m_fRecordedTime = 0.0f;
	m_eRecordMode = mode;
	if (mode == RECORD_LINES)
		m_pTransition = new ACameraMove::SequenceTransition();
	else if (mode == RECORD_CURVE)
		m_pTransition = new ACameraMove::HermiteTransition();
}

void AScriptMoveState::StopRecording()
{
	SetState(m_iNumKeys > 1 ? SCRIPT_RECORDED : SCRIPT_IDLE);
}

void AScriptMoveState::Play()
{
	AScriptMoveEvent event{AScriptMoveEvent::MOVE_STARTED};
	m_oMoveEmitter.Throw(&event);
	if (m_bIsFromHere)
	{
		m_bIsFromHere = false;
		if (m_pTransition->IsExactly(ACameraMove::HermiteTransition::m_sClass))
		{
			m_eRecordMode = RECORD_CURVE;
			DefineKey(true);
		}
	}
	SetState(SCRIPT_STARTING);
	OnUpdate(0.0f);
}

void AScriptMoveState::Stop()
{
	m_pPlayer->Stop();
	m_pPlayer->ReleaseCamera();
	SetState(SCRIPT_STOPPED);
	m_fTime = 0.0f;
	ACamera& camera = GetCamera();
	camera.SetFocalPoint(camera.GetPosition(), false);
	camera.SetDistance(0.0f, false);
	camera.StopAllInterpolations();
	m_pEnd = new ACameraMove::Camera();
	m_pTransition->GetEndFrame(*m_pEnd);
	AScriptMoveEvent event{AScriptMoveEvent::MOVE_ENDED};
	m_oMoveEmitter.Throw(&event);
	if (!m_bIsMission)
	{
		m_pNextDissolveState = new ADissolveState(nullptr, 1.0f, 0.75f, 1.0f);
		m_oDissolveListener.Connect(&m_pNextDissolveState->GetDissolveEventEmitter(), this, OnDissolveEvent, 0);
	}
	TransferControl(std::exchange(m_pNextDissolveState, nullptr)); // which stays above this state
}

bool AScriptMoveState::OnDissolveEvent(AScriptMoveState* state, ADissolveState* dissolve,
                                       ADissolveState::ADissolveEvent* event)
{
	switch (event->m_eType)
	{
	case ADissolveState::ADissolveEvent::DISSOLVE_BLACK:
		return state->OnDissolved(dissolve, event);
	case ADissolveState::ADissolveEvent::DISSOLVE_END:
		return state->OnDissolveFinished(dissolve, event);
	default:
		return true;
	}
}

// The usual camera looks at the end of the way.
bool AScriptMoveState::OnDissolved(ADissolveState*, ADissolveState::ADissolveEvent*)
{
	ACameraManager::GetCameraManager()->SetCameraType(WORLD_CAMERA);
	ACamera& camera = GetCamera();
	camera.SetFocalPoint(m_pEnd->GetPosition(), false);
	TQuaternion orientation;
	m_pEnd->GetFacing(orientation);
	camera.SetFacing(orientation);
	camera.SetDistance((camera.ConstMinDistance() + camera.ConstMaxDistance()) * 0.5f, false);
	delete std::exchange(m_pEnd, nullptr);
	return true;
}

bool AScriptMoveState::OnDissolveFinished(ADissolveState*, ADissolveState::ADissolveEvent*)
{
	if (m_bIsMission)
		SetState(SCRIPT_LEAVING);
	return true;
}

bool AScriptMoveState::ProcessCommand_Idle(Commands::eSimJPCommandEnum command)
{
	switch (command)
	{
	case Commands::COMMAND_BACK:
		SetState(SCRIPT_LEAVING);
		return true;
	case Commands::COMMAND_SEQUENCE:
		StartRecording(RECORD_LINES);
		return true;
	case Commands::COMMAND_START:
		StartRecording(RECORD_CURVE);
		return true;
	default:
		return false;
	}
}

bool AScriptMoveState::ProcessCommand_Recording(Commands::eSimJPCommandEnum command)
{
	switch (command)
	{
	case Commands::COMMAND_FINISH:
		StopRecording();
		return true;
	case Commands::COMMAND_PLACE:
		DefineKey(false);
		return true;
	default:
		return false;
	}
}

bool AScriptMoveState::ProcessCommand_FinishedRecording(Commands::eSimJPCommandEnum command)
{
	switch (command)
	{
	case Commands::COMMAND_CANCEL:
		SetState(SCRIPT_IDLE);
		return true;
	case Commands::COMMAND_VIEW_MOVIE:
		Play();
		return true;
	case Commands::COMMAND_OK:
		SaveCurrentTransition();
		SetState(SCRIPT_IDLE);
		return true;
	default:
		return false;
	}
}

void AScriptMoveState::SetState(const ScriptState& state)
{
	m_eState = state;
	AGUIGameHUD& hud = GetHUDState();
	switch (m_eState)
	{
	case SCRIPT_IDLE:
		hud.SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_SEQUENCE, Commands::COMMAND_NONE,
		                       Commands::COMMAND_START);
		SetHUDMessage(TWString(""));
		ACameraManager::GetCameraManager()->SetCameraType(WORLD_CAMERA);
		break;
	case SCRIPT_RECORDING:
		hud.SetContextCommands(Commands::COMMAND_FINISH, Commands::COMMAND_NONE, Commands::COMMAND_PLACE,
		                       Commands::COMMAND_NONE);
		SetHUDMessage(TWString("Record mode. 0 keys."));
		break;
	case SCRIPT_RECORDED:
	{
		hud.SetContextCommands(Commands::COMMAND_CANCEL, Commands::COMMAND_VIEW_MOVIE, Commands::COMMAND_OK,
		                       Commands::COMMAND_NONE);
		TCString message;
		SetHUDMessage(TWString(message.Format("Done recording. %d keys.", m_iNumKeys)));
		break;
	}
	case SCRIPT_STARTING:
	case SCRIPT_PLAYING:
	case SCRIPT_STOPPED:
	case SCRIPT_LEAVING:
		hud.SetContextCommands(Commands::COMMAND_CANCEL, Commands::COMMAND_NONE, Commands::COMMAND_NONE,
		                       Commands::COMMAND_NONE);
		SetHUDMessage(TWString(""));
		break;
	}
}

void AScriptMoveState::DefineKey(bool isFirst)
{
	auto* key = new ACameraMove::Camera();
	key->SetFrom(GetCamera());
	const auto getTime = [key](const TVector3& from)
	{ return (key->GetPosition() - from).Magnitude() / ms_cfCameraSpeed; };
	if (m_eRecordMode == RECORD_CURVE)
	{
		auto& curve = *static_cast<ACameraMove::HermiteTransition*>(m_pTransition);
		if (isFirst)
			curve.AddKeyToFront(*key, getTime(curve.GetFirstKey()->m_oPosition));
		else if (m_pLastKey != nullptr)
		{
			m_fRecordedTime += getTime(m_pLastKey->GetPosition());
			curve.AddKey(*key, m_fRecordedTime);
		}
		else
			curve.AddKey(*key, 0.0f);
	}
	else if (m_eRecordMode == RECORD_LINES && m_pLastKey != nullptr)
	{
		static_cast<ACameraMove::SequenceTransition*>(m_pTransition)
		    ->Add(new ACameraMove::DirectTransition(*m_pLastKey, *key, getTime(m_pLastKey->GetPosition())));
	}
	delete m_pLastKey;
	m_pLastKey = key;
	++m_iNumKeys;
	TCString message;
	SetHUDMessage(TWString(message.Format("Record mode. %d keys", m_iNumKeys)));
}

void AScriptMoveState::SetHUDMessage(const TWString& message)
{
	GetHUDState().SetStatusMessage(TSystem::GetLocale()->GetTemporary(message));
}

// The park has it from now on.
void AScriptMoveState::SaveCurrentTransition()
{
	AParkManager::GetScriptMoveManager()->AddTransition(std::exchange(m_pTransition, nullptr));
}
