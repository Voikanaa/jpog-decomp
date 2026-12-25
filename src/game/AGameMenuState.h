#pragma once

#include "game/AMenuState.h"
#include "game/AMessagePopupState.h"
#include "toshi/kernel/strings/TCStringPool.h"

class ABuildPreviewPopup;

// A menu of the toolbar (SimJP.exe), such as the one with what the player can build. Beside it the
// ABuildPreviewPopup shows the selected building.
class AGameMenuState : public AMenuState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AGameMenuState(); // the park manager's
	explicit AGameMenuState(const Toshi::TPCString& menu);
	~AGameMenuState() override;

	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnActivate() override;
	void OnDeactivate() override;

protected:
	bool DoMenuPreCommand(AGUIMenuItem* item) override;
	void DoMenuCommand(AGUIMenuItem* item) override;
	void DoMenuChange(AGUIMenuItem* item) override;
	MenuPosition GetMenuPosition() override;

	static bool TSTDCALL OnEmergencyModeResponse(AGameMenuState* state, AMessagePopupState* popup,
	                                             AMessagePopupState::ResponseEvent* event);
	bool ToggleEmergencyMode(); // after asking; true

private:
	void UpdateStatus(AGUIMenuItem* item); // the cost, the count and why the player can't build it
	bool IsPreviewTypeItem(AGUIMenuItem* item);

	ABuildPreviewPopup* m_pPreview; // AGUISystem owns it
	bool m_bCanBuild = false;       // the selected building
	Toshi::TListener<AGameMenuState, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oEmergencyListener;
	float m_fStatusTime = 0.0f; // since UpdateStatus
};
