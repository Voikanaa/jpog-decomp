#pragma once

#include "game/ADNAManager.h"
#include "game/AFullScreenDialog.h"
#include "game/AMessagePopupState.h"
#include "game/DNAItemPanel.h"
#include "toshi/gui/TGUIScreen.h"

// The fossils that the park has: the player sells them or gets their DNA (SimJP.exe).
class ADNAInventoryDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADNAInventoryDialog();
	~ADNAInventoryDialog() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

protected:
	class ItemListData;

	void UpdateFields() override;
	void UpdateAll();
	void RegenerateQueue();
	void RegenerateInventory();
	void UpdateCurrentItem();
	void UpdateInfo(ADNAItem* item); // null for none
	ItemListData* MakeListItem(ADNAItem* item);
	ADNAItem* FindDNAItem(Toshi::TGUIWidget* widget); // that the widget shows, or null

	// These always give true.
	bool OnRemoveItem(Toshi::TGUIWidget* widget); // from the queue
	bool OnSellItem(Toshi::TGUIWidget* widget);
	bool OnSequenceItem(Toshi::TGUIWidget* widget);
	bool OnMoveUpItem(Toshi::TGUIWidget* widget); // in the queue
	static bool TSTDCALL OnRollover(ADNAInventoryDialog* dialog, Toshi::TGUIScreen* screen,
	                                Toshi::TGUIRolloverEvent* event);
	static bool TSTDCALL OnQueueItemInput(ADNAInventoryDialog* dialog, Toshi::TGUIWidget* widget,
	                                      Toshi::TGUIWidgetInputEvent* event);
	static bool TSTDCALL OnItemChange(ADNAInventoryDialog* dialog, PGUIListBox* list,
	                                  Toshi::PGUIItemChangeEvent* event);
	static bool TSTDCALL OnItemSelect(ADNAInventoryDialog* dialog, PGUIListBox* list, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnFocusChange(ADNAInventoryDialog* dialog, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);
	static bool TSTDCALL OnSellItemConfirm(ADNAInventoryDialog* dialog, AMessagePopupState* popup,
	                                       AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnSequenceItemConfirm(ADNAInventoryDialog* dialog, AMessagePopupState* popup,
	                                           AMessagePopupState::ResponseEvent* event); // unused
	static bool TSTDCALL OnSequencingCompleted(ADNAInventoryDialog* dialog, ADNAManager* manager,
	                                           ADNAManager::SequencingCompletedEvent* event);
	static bool TSTDCALL OnNewAcqusitions(ADNAInventoryDialog* dialog, ADNAManager* manager,
	                                      ADNAManager::AcquisitionEvent* event);

private:
	static constexpr int QUEUE_SIZE = 4;
	using InputListener = Toshi::TListener<ADNAInventoryDialog, Toshi::TGUIWidget, Toshi::TGUIWidgetInputEvent>;

	PGUIListBox* m_pItemList;
	Toshi::TGUIWidget* m_pListEmpty;
	PGUISliderBar* m_pCurrentProgress; // of what is being sequenced
	Toshi::TGUIWidget* m_pCurrentName;
	Toshi::TGUIWidget* m_pCurrentIcon;
	Toshi::TGUIWidget* m_apQueueIcons[QUEUE_SIZE]; // the next one first
	jpog::DNAItemPanel m_oPanel;
	int m_iSelectedUID = -1;
	ADNAItem* m_pSoldItem = nullptr; // while the player is asked
	Toshi::TGUIWidgetAction* m_pSellAction;
	Toshi::TGUIWidgetAction* m_pSequenceAction;
	Toshi::TGUIWidgetAction* m_pInfoAction;
	bool m_bHasItemFocus = false;
	Toshi::TListener<ADNAInventoryDialog, Toshi::TGUIScreen, Toshi::TGUIRolloverEvent> m_oRolloverListener;
	Toshi::TListener<ADNAInventoryDialog, PGUIListBox, Toshi::TGUIActionEvent> m_oItemSelectListener;
	InputListener m_aoInputListeners[QUEUE_SIZE + 1]; // the last one for the current item
	Toshi::TListener<ADNAInventoryDialog, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
	Toshi::TListener<ADNAInventoryDialog, PGUIListBox, Toshi::PGUIItemChangeEvent> m_oItemChangeListener;
	Toshi::TListener<ADNAInventoryDialog, ADNAManager, ADNAManager::AcquisitionEvent> m_oAcquisitionListener;
	Toshi::TListener<ADNAInventoryDialog, ADNAManager, ADNAManager::SequencingCompletedEvent> m_oSequencingListener;
	Toshi::TListener<ADNAInventoryDialog, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oSellListener;
};
