#pragma once

#include "common/abi.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TScheduler.h"

class ARootState;

// Runs the game's states (SimJP.exe), a task under ARootTask: updates the current one. Not yet:
// the commands of the keys (#82), the transition sound and the toolbar.
class ARootStateController : public Toshi::TTask
{
public:
	Toshi::TClass& GetClass() const override;

	// Puts `state` on top of the current one.
	void TransferControl(ARootState* state);
	void ReturnToState(const Toshi::TClass& stateClass); // see ARootState
	ARootState& GetCurrentGameState();
	ARootState* FindExistingState(const Toshi::TClass& stateClass); // null if there is none
	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event);

	static Toshi::TClass m_sClass;

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	ARootState* m_pBaseState = nullptr; // original +0x24, below every other state
};
