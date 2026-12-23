#pragma once

#include "game/ARootState.h"

class PGUIDialog;

// A state outside a park: the splash screens and the menus (SimJP.exe). The front end's material
// libraries are loaded while there is one.
class AFrontEndState : public ARootState
{
public:
	Toshi::TClass& GetClass() const override;
	void OnInsertion() override;
	void OnRemoval() override;

	static Toshi::TClass m_sClass;

private:
	static int sm_iFERefCount;
};

// A front end state that shows a dialog of `main.gui` (SimJP.exe).
class AFrontEndDialogState : public AFrontEndState
{
public:
	explicit AFrontEndDialogState(const char* dialog);

	Toshi::TClass& GetClass() const override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	static Toshi::TClass m_sClass;

protected:
	PGUIDialog* m_pDialog; // original +0x48, the GUI interface owns it
};
