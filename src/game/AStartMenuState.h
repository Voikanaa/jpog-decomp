#pragma once

#include "game/AMenuState.h"
#include "game/AMessagePopupState.h"

// The menu over the park: options, saving and leaving (SimJP.exe).
class AStartMenuState : public AMenuState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AStartMenuState();
	~AStartMenuState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	static void TSTDCALL GenerateDebugMenu(); // does nothing

protected:
	void DoMenuCommand(AGUIMenuItem* item) override;
	void DoMenuChange(AGUIMenuItem* item) override;
	MenuPosition GetMenuPosition() override;
	// Adds three menus with the species, for debugging. Nothing calls it.
	static void TSTDCALL GenerateDinoDebugList(AGUIMenuItem* menu);

	static Toshi::TGUIWidget* ms_pBackgroundMask; // not used

private:
	static bool TSTDCALL OnLeaveParkResponse(AStartMenuState* state, AMessagePopupState* popup,
	                                         AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnLoadGameResponse(AStartMenuState* state, AMessagePopupState* popup,
	                                        AMessagePopupState::ResponseEvent* event);

	AGUIMenuItem* m_pLoadItem;
	AGUIMenuItem* m_pSaveItem;
	AGUIMenuItem* m_pLeaveItem;
	AGUIMenuItem* m_pOptionsItem;
	Toshi::TListener<AStartMenuState, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oLeaveListener;
	Toshi::TListener<AStartMenuState, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oLoadListener;
};
