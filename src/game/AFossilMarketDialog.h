#pragma once

#include "game/ADNAManager.h"
#include "game/AFullScreenDialog.h"
#include "game/AMessagePopupState.h"
#include "game/DNAItemPanel.h"
#include "toshi/gui/TGUIScreen.h"

// Where the park buys fossils (SimJP.exe).
class AFossilMarketDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AFossilMarketDialog();
	~AFossilMarketDialog() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

protected:
	class ItemListData;

	void UpdateFields() override;
	void RegenerateInventory();
	void UpdateInfo(ADNAItem* item); // null for none
	ItemListData* MakeListItem(ADNAItem* item);
	ADNAItem* FindDNAItem(Toshi::TGUIWidget* widget); // that the widget shows, or null

	bool OnBuyItem(Toshi::TGUIWidget* widget); // always gives true
	static bool TSTDCALL OnBuyItemConfirm(AFossilMarketDialog* dialog, AMessagePopupState* popup,
	                                      AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnItemChange(AFossilMarketDialog* dialog, PGUIListBox* list,
	                                  Toshi::PGUIItemChangeEvent* event);
	static bool TSTDCALL OnItemSelect(AFossilMarketDialog* dialog, PGUIListBox* list, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnFocusChange(AFossilMarketDialog* dialog, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);
	static bool TSTDCALL OnSequencingCompleted(AFossilMarketDialog* dialog, ADNAManager* manager,
	                                           ADNAManager::SequencingCompletedEvent* event);
	static bool TSTDCALL OnMarketUpdate(AFossilMarketDialog* dialog, ADNAManager* manager,
	                                    ADNAManager::MarketUpdateEvent* event);

private:
	PGUIListBox* m_pItemList;
	Toshi::TGUIWidget* m_pListEmpty;
	jpog::DNAItemPanel m_oPanel;
	Toshi::TGUITextureSection* m_pBlankIcon;
	int m_iSelectedUID = -1;
	ADNAItem* m_pBoughtItem = nullptr; // while the player is asked
	Toshi::TGUIWidgetAction* m_pBuyAction;
	Toshi::TGUIWidgetAction* m_pInfoAction;
	Toshi::TListener<AFossilMarketDialog, PGUIListBox, Toshi::TGUIActionEvent> m_oItemSelectListener;
	Toshi::TListener<AFossilMarketDialog, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
	Toshi::TListener<AFossilMarketDialog, PGUIListBox, Toshi::PGUIItemChangeEvent> m_oItemChangeListener;
	Toshi::TListener<AFossilMarketDialog, ADNAManager, ADNAManager::MarketUpdateEvent> m_oMarketListener;
	Toshi::TListener<AFossilMarketDialog, ADNAManager, ADNAManager::SequencingCompletedEvent> m_oSequencingListener;
	Toshi::TListener<AFossilMarketDialog, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oBuyListener;
};
