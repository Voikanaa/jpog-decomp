#pragma once

#include "common/abi.h"
#include "game/ARootState.h"

class PGUIDialog;

// Says that the controller was unplugged, and pauses the park, until the player presses "Start" on one (SimJP.exe).
class ALostControllerState : public ARootState
{
public:
	ALostControllerState();
	~ALostControllerState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessLostInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	void Render() override; // the state below

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	PGUIDialog* m_pDialog; // the GUI interface owns it
};
