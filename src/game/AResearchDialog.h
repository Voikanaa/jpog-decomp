#pragma once

#include "game/AFullScreenDialog.h"
#include "game/AMessagePopupState.h"
#include "game/AResearchManager.h"
#include "toshi/gui/TGUIScreen.h"

class AResearchItem;
class PGUIButton;
class PGUIItemData;
class PGUIListBox;
class PGUISliderBar;

namespace Toshi
{
class PGUIItemChangeEvent;
class TGUITextureSection;
class TGUIValueChangeEvent;
} // namespace Toshi

// What the player can research (SimJP.exe): a button for each category, and the list of its items.
class AResearchDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AResearchDialog();
	~AResearchDialog() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	void GotoCategory(AResearchManager::Category category);

	static bool TSTDCALL OnFocusChange(AResearchDialog* dialog, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);
	static bool TSTDCALL OnGroupSelect(AResearchDialog* dialog, PGUIButton* button, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnItemSelect(AResearchDialog* dialog, PGUIListBox* list, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnRowChange(AResearchDialog* dialog, PGUIListBox* list, Toshi::PGUIItemChangeEvent* event);
	static bool TSTDCALL OnTeamSizeChange(AResearchDialog* dialog, PGUISliderBar* slider,
	                                      Toshi::TGUIValueChangeEvent* event); // unused
	static bool TSTDCALL OnNewResearchAvailable(AResearchDialog* dialog, AResearchManager* manager,
	                                            AResearchManager::NewResearchAvailableEvent* event);
	static bool TSTDCALL OnResearchCompleted(AResearchDialog* dialog, AResearchManager* manager,
	                                         AResearchManager::ResearchCompletionEvent* event); // does nothing

protected:
	void UpdateFields() override;
	void UpdateAvailableList(AResearchManager::Category category);
	void UpdateInfo(AResearchManager::Category category);
	void UpdateInfo(AResearchItem* item); // null for none
	void StartResearch(AResearchItem* item);
	PGUIItemData* MakeListItem(AResearchItem* item);
	AResearchManager::Category FindResearchCategory(Toshi::TGUIWidget* widget); // whose button it is
	static bool TSTDCALL OnChangeResearchResponse(AResearchDialog* dialog, AMessagePopupState* popup,
	                                              AMessagePopupState::ResponseEvent* event);

private:
	using GroupListener = Toshi::TListener<AResearchDialog, PGUIButton, Toshi::TGUIActionEvent>;

	Toshi::TGUIWidget* m_apCategories[AResearchManager::CATEGORY_COUNT] = {}; // none for the first
	Toshi::TGUIWidget* m_pCurrentIcon;
	Toshi::TGUIWidget* m_pCurrentLabel;
	PGUISliderBar* m_pCurrentProgress;
	PGUIListBox* m_pItemList;
	Toshi::TGUIWidget* m_pInfoTime;
	Toshi::TGUIWidget* m_pInfoPrice;
	Toshi::TGUIWidget* m_pInfoName;
	Toshi::TGUIWidget* m_pInfoDescription;
	Toshi::TGUITextureSection* m_pBlankIcon;
	AResearchManager::Category m_eCategory = AResearchManager::CATEGORY_UNDEFINED;
	AResearchItem* m_pNextItem = nullptr; // while the player is asked
	Toshi::TListener<AResearchDialog, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
	Toshi::TListener<AResearchDialog, PGUIListBox, Toshi::PGUIItemChangeEvent> m_oItemChangeListener;
	Toshi::TListener<AResearchDialog, PGUIListBox, Toshi::TGUIActionEvent> m_oItemSelectListener;
	GroupListener m_aoGroupListeners[AResearchManager::CATEGORY_COUNT];
	Toshi::TListener<AResearchDialog, AResearchManager, AResearchManager::ResearchCompletionEvent> m_oCompletedListener;
	Toshi::TListener<AResearchDialog, AResearchManager, AResearchManager::NewResearchAvailableEvent>
	    m_oAvailableListener;
	Toshi::TListener<AResearchDialog, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oResponseListener;
};
