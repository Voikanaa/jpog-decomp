#pragma once

#include "game/ACameraMove.h"
#include "game/ADissolveState.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "game/FeatureLock.h"
#include "toshi/kernel/TEvent.h"

#include <memory>

namespace Toshi
{
class TWString;
} // namespace Toshi

namespace jpog
{
class CameraMovePlayer;
} // namespace jpog

// The camera flies along a way (SimJP.exe), then the screen becomes black for a moment and another state follows.
// Without a transition the developers recorded one here, which is then the next one of the mission.
class AScriptMoveState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	class AScriptMoveEvent
	{
	public:
		enum Type : int // our names
		{
			MOVE_STARTED = 0, // or goes on
			MOVE_INTERRUPTED = 1,
			MOVE_ENDED = 2
		};
		Type m_eType;
	};
	enum RecordMode : int // our names
	{
		RECORD_LINES = 0,
		RECORD_CURVE = 1
	};

	AScriptMoveState(); // to record
	// Doesn't own the transition. With `isFromHere`, a curve (HermiteTransition) starts where the camera is now: quirk
	// `script-curve-start`: that changes it for the next time, too. The rest is for the ADissolveState.
	AScriptMoveState(ACameraMove::Transition* transition, bool isFromHere, ARootState* nextState, float darkenTime,
	                 float blackTime, float brightenTime);
	~AScriptMoveState() override;

	void ProcessControllerLoss(Toshi::TInputDevice* controller) override;
	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool ParentAllowed(ARootState& parent) override; // all

	Toshi::TEmitter<AScriptMoveState, AScriptMoveEvent>& GetScriptMoveEventEmitter();
	ADissolveState* GetNextDissolveState(); // null once it has started
	bool IsPlaying() const;
	bool IsRecording() const;

	void StartRecording(const RecordMode& mode);
	void StopRecording();
	void Play();
	void Stop();

	static bool TSTDCALL OnDissolveEvent(AScriptMoveState* state, ADissolveState* dissolve,
	                                     ADissolveState::ADissolveEvent* event);
	bool OnDissolved(ADissolveState* dissolve, ADissolveState::ADissolveEvent* event);
	bool OnDissolveFinished(ADissolveState* dissolve, ADissolveState::ADissolveEvent* event);

private:
	enum ScriptState : int // our names
	{
		SCRIPT_IDLE = 0,
		SCRIPT_RECORDING = 1,
		SCRIPT_RECORDED = 2,
		SCRIPT_STARTING = 3,
		SCRIPT_PLAYING = 4,
		SCRIPT_STOPPED = 5,
		SCRIPT_LEAVING = 6
	};

	bool ProcessCommand_Idle(AGUICommands::eSimJPCommandEnum command);
	bool ProcessCommand_Recording(AGUICommands::eSimJPCommandEnum command);
	bool ProcessCommand_FinishedRecording(AGUICommands::eSimJPCommandEnum command);
	void SetState(const ScriptState& state);
	void DefineKey(bool isFirst); // where the camera is
	void SetHUDMessage(const Toshi::TWString& message);
	void SaveCurrentTransition();

	static const float ms_cfCameraSpeed; // between the keys that are recorded

	// Our names.
	Toshi::TEmitter<AScriptMoveState, AScriptMoveEvent> m_oMoveEmitter{this};
	ACameraMove::Camera* m_pEnd = nullptr; // where the camera stops
	ScriptState m_eState;
	ACameraMove::Transition* m_pTransition = nullptr; // ours while recording
	ACameraMove::Camera* m_pLastKey = nullptr;
	std::unique_ptr<jpog::CameraMovePlayer> m_pPlayer;
	bool m_bIsMission = false; // rather than recording
	RecordMode m_eRecordMode = RECORD_LINES;
	int m_iNumKeys = 0;
	float m_fRecordedTime = 0.0f;
	bool m_bIsFromHere = false;
	float m_fTime = 0.0f; // to go on from after an interruption
	ADissolveState* m_pNextDissolveState = nullptr;
	Toshi::TListener<AScriptMoveState, ADissolveState, ADissolveState::ADissolveEvent> m_oDissolveListener;
	jpog::FeatureLock m_oFeatureLock;
};

JPOG_ASSERT_SIZE(AScriptMoveState, 0xB8);
