#pragma once

#include "game/ASelectState.h"
#include "toshi/kernel/strings/TWString.h"

class AUnitDialog;

// Shows the dialog of the selected unit (SimJP.exe), or that there is none.
class AUnitInfoState : public ASelectState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AUnitInfoState(Toshi::TManagedPtr<AUnitProxy> unit); // the unit's own dialog
	AUnitInfoState(Toshi::TManagedPtr<AUnitProxy> unit, const Toshi::TClass* dialogClass);
	~AUnitInfoState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	AUnitDialog* GetActiveDialog(); // or null

protected:
	bool ProcessMoreInfo(Toshi::TInputInterface::EventType type) override; // does nothing
	void UpdateSelection() override;

private:
	AUnitDialog* m_pDialog;      // can be null; the GUI system owns it
	Toshi::TWString m_oUnitName; // for the message that there is no dialog
};

JPOG_ASSERT_SIZE(AUnitInfoState, 0x90);
