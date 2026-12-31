#pragma once

#include "game/AFullScreenDialog.h"
#include "game/AMessagePopupState.h"
#include "game/PushButtonListener.h"

class AFossilHuntDigSite;
class AFossilHuntGround;
class AFossilHuntGroundMap;
class AFossilHuntRegionMap;
class AFossilHuntWorldMap;
class PGUISliderBar;

// The fossil hunts (SimJP.exe): a map of the world to unlock hunting grounds, and one of each ground to send teams to
// its dig sites.
class AFossilHuntDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AFossilHuntDialog();
	~AFossilHuntDialog() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	void SelectHuntingGround(AFossilHuntGround* ground); // on the map of the world; null for none
	void SelectDigSite(AFossilHuntDigSite* site);        // on the map of its ground
	void OnMapFocusChange(AFossilHuntRegionMap* map);

	static AFossilHuntGround* TSTDCALL GetCurrentGround(); // whose map is open, or null

protected:
	void UpdateFields() override;
	bool OnZoomWorldMap();  // enters the selected ground or asks to unlock it; always gives true
	bool OnZoomGroundMap(); // goes back; always gives true
	bool OnBuyTeam();       // false on Site B
	static void TSTDCALL GetCostForNextTeam(int& cost, bool& isMaximum);

private:
	void SetInfoForHuntingGround(AFossilHuntGround* ground);

	static bool TSTDCALL OnUnlockGroundResponse(AFossilHuntDialog* dialog, AMessagePopupState* popup,
	                                            AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnUnlockGroundDisallowedResponse(AFossilHuntDialog* dialog, AMessagePopupState* popup,
	                                                      AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnBuyTeamResponse(AFossilHuntDialog* dialog, AMessagePopupState* popup,
	                                       AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnButtonBuyTeamAction(AFossilHuntDialog* dialog, PGUIPushButton* button,
	                                           Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnButtonBackAction(AFossilHuntDialog* dialog, PGUIPushButton* button,
	                                        Toshi::TGUIActionEvent* event); // unused

	friend class AMission;

	static AFossilHuntGround* sm_pCurrentGround;

	AFossilHuntWorldMap* m_pWorldMap;
	AFossilHuntGroundMap* m_pGroundMap;
	PGUISliderBar* m_pTeamsBar; // the teams that have nothing to do
	Toshi::TGUIWidget* m_pTeamsPanel;
	Toshi::TGUIWidget* m_pUnlockedLabel;
	Toshi::TGUIWidget* m_pUnlocked;
	PGUISliderBar* m_pProgress;
	Toshi::TGUIWidget* m_pLocation;
	Toshi::TGUIWidget* m_pQuality;
	Toshi::TGUIWidget* m_pPeriod;
	Toshi::TGUIWidget* m_pTeams;
	Toshi::TGUIWidget* m_pBuyTeamButton;
	Toshi::TGUIWidgetAction* m_pZoomAction;
	int m_iAmbientSound = -1;
	jpog::PushButtonListener<AFossilHuntDialog> m_oBuyTeamListener;
	Toshi::TListener<AFossilHuntDialog, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oResponseListener;
};
