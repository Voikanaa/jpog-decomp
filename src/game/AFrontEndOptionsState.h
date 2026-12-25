#pragma once

#include "game/AModalDialogState.h"

// The options in the main menu (SimJP.exe): one of their dialogs in front of a picture. In a park it is a plain
// AModalDialogState.
class AFrontEndOptionsState : public AModalDialogState
{
public:
	explicit AFrontEndOptionsState(const Toshi::TClass* dialogClass);
	~AFrontEndOptionsState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	const Toshi::TClass* m_pDialogClass;
};

namespace jpog
{
// Shows another dialog of the options in the same kind of state as the current one.
void OpenOptionsDialog(const Toshi::TClass& dialogClass);
// Tells the player that a change needs a restart.
void ShowRestartMessage();
} // namespace jpog
