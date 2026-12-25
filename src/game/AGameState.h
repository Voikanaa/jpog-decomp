#pragma once

#include "common/abi.h"
#include "game/ARootState.h"

class AGameController;

// A state in a park (SimJP.exe). The game around the park is loaded while there is one.
class AGameState : public ARootState
{
	friend class AGameController;

public:
	AGameState();
	~AGameState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	static AGameController* TSTDCALL GetGameController();

protected:
	bool ParentAllowed(ARootState& parent) override; // not the front end's states
	// The key that shows the names and icons of all units while it is down.
	virtual bool ProcessMoreInfo(Toshi::TInputInterface::EventType eventType);

	static int sm_iGCRefCount; // the number of these states
	static AGameController* sm_poGameController;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
