#pragma once

#include "common/abi.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TScheduler.h"

class AGUIGameHUD;
class AInputMap;
class ARootState;
class AToolbarHudElement;

// Runs the game's states (SimJP.exe), a task under ARootTask: updates the current one and passes the input to it.
// A singleton.
class ARootStateController : public Toshi::TTask
{
public:
	ARootStateController();
	ARootStateController(const ARootStateController&) = delete;
	ARootStateController& operator=(const ARootStateController&) = delete;
	~ARootStateController() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;
	static ARootStateController* TSTDCALL GetRootStateController();

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;
	// Offers the event to the current state, and then the commands that `map` has for the key.
	virtual bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);

	void SetupToolBarHUD();
	AToolbarHudElement* GetToolbarHudElement();
	void Render();
	// With the next update; the first one wins.
	void PlayTransitionSound(int sound);

	ARootState* GetBaseAppState(); // below every other state
	ARootState& GetCurrentGameState();
	AGUIGameHUD& GetCurrentHUDState();
	// The last state of a class or a subclass, and that of exactly a class; null if there is none.
	ARootState* GetState(const Toshi::TClass& stateClass);
	ARootState* FindExistingState(const Toshi::TClass& stateClass);
	// Puts `state` on top of the current one.
	void TransferControl(ARootState* state);
	void ReturnToState(const Toshi::TClass& stateClass); // see ARootState
	void FlushUnitProxies();                             // of all states

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	ARootState* m_pBaseState = nullptr;
	int m_iTransitionSound; // or NO_SOUND
	AToolbarHudElement* m_pToolbar = nullptr;
};
