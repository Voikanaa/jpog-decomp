#pragma once

#include "common/abi.h"
#include "game/AFrontEndState.h"

class PGUIDialog;

// A state of the front end with a dialog of `main.gui` (SimJP.exe).
class AFrontEndDialogState : public AFrontEndState
{
public:
	explicit AFrontEndDialogState(const char* dialog);
	~AFrontEndDialogState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

protected:
	// With it the dialog stays visible below the next state.
	bool GetQuitFlag();
	void SetQuitFlag(bool isSet);

	PGUIDialog* m_pDialog; // the GUI interface owns it

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool m_bQuit = false;
};
