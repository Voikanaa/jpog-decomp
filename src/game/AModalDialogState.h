#pragma once

#include "common/abi.h"
#include "game/ARootState.h"

class AGameDialog;

// Shows a dialog over the game (SimJP.exe).
class AModalDialogState : public ARootState
{
public:
	explicit AModalDialogState(const Toshi::TClass* dialogClass);
	~AModalDialogState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool ParentAllowed(ARootState& parent) override; // all

	AGameDialog* GetDialog() const { return m_pDialog; } // our name

protected:
	AGameDialog* m_pDialog; // the GUI system keeps it

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
