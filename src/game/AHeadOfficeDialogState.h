#pragma once

#include "game/AHeadOfficeGameEventDialog.h"
#include "game/AModalDialogState.h"
#include "toshi/kernel/containers/TArray.h"

// Shows a dialog of the head office, and leads from one to another (SimJP.exe).
class AHeadOfficeDialogState : public AModalDialogState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AHeadOfficeDialogState(const char* dialogClass);
	// With the AHeadOfficeGameEventDialog.
	AHeadOfficeDialogState(const char* dialogClass, AHeadOfficeGameEventDialog::EventType type);
	~AHeadOfficeDialogState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	void SetDialog(const Toshi::TClass* dialogClass);
	void SetupContextButtons(AHeadOfficeGameEventDialog::EventType type);

protected:
	void ChangeDialog(int step); // to the next one, or the one before with -1

private:
	void LeavePark(); // asks first
	static bool TSTDCALL OnLeaveActionResponse(AHeadOfficeDialogState* state, AMessagePopupState* popup,
	                                           AMessagePopupState::ResponseEvent* event);

	Toshi::TArray<const Toshi::TClass*> m_oDialogs = Toshi::TArray<const Toshi::TClass*>(3, 0);
	AHeadOfficeGameEventDialog::EventType m_eEventType;
	Toshi::TListener<AHeadOfficeDialogState, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oResponseListener;
};
