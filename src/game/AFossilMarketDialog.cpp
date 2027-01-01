#include "game/AFossilMarketDialog.h"

#include "game/ADinopediaSpeciesDialogs.h"
#include "game/ADinopediaState.h"
#include "game/AGUIInputContext.h"
#include "game/ALocale.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "game/WidgetText.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AFossilMarketDialog, AFullScreenDialog)

namespace
{

constexpr int TEXT_HINT = 0x105B;
constexpr int TEXT_AMBER = 0x1000;
constexpr int TEXT_FOSSIL = 0x1002; // after the name of the species
constexpr int TEXT_SORRY = 0x1009;
constexpr int TEXT_WARNING = 0x100A;
constexpr int TEXT_BUY_QUESTION = 0x101A;
constexpr int TEXT_TOO_EXPENSIVE = 0x101B;
constexpr int TEXT_STORAGE_FULL = 0x101C;
constexpr int TEXT_QUALITY = 0x1089;
constexpr float QUESTION_TIME = 60.0f; // unused, as it isn't timed
constexpr int EVENT_OPENED = 0x92;
constexpr int SOUND_STORAGE_FULL = 0xE6;

// The buttons for the commands of the list.
constexpr int DOODAD_FIRST = 0x1000A;
constexpr int DOODAD_SECOND = 0x1000B;

constexpr int LIST_ROWS = 4;
constexpr int LIST_COLUMNS = 5;

constexpr auto VOICE_BOUGHT = static_cast<ASoundManager::VOICE>(0);
constexpr auto VOICE_TYPE_DNA = static_cast<ASoundManager::VOICETYPE>(6);

ADNAManager& GetManager()
{
	return *AParkManager::GetDNAManager();
}

ARootState& GetState()
{
	return jpog::GetRootStateController().GetCurrentGameState();
}

bool CanBuy(const ADNAItem& item)
{
	return AParkManager::GetPlayerInfo()->CanCost(item.GetBuyValue(), APlayerInfo::MONEY_DINOSAURS);
}

} // namespace

class AFossilMarketDialog::ItemListData : public jpog::DNAItemData
{
public:
	using DNAItemData::DNAItemData;
	PGUIItemData* Clone() const override { return new ItemListData(*this); }
};

AFossilMarketDialog::AFossilMarketDialog() : AFullScreenDialog("AFossilMarketDialog"), m_oPanel(*m_pGUIDialog)
{
	SetBackgroundPicture("Data/Matlibs/bkg_fossil.tml");
	m_pItemList = static_cast<PGUIListBox*>(m_pGUIDialog->FindNamedChild("ItemList"));
	m_oItemChangeListener.Connect(m_pItemList->GetItemChangeEmitter(), this, OnItemChange, 0);
	m_pItemList->SetHoverSelectMode(true);
	m_pInfoAction = AGUIInputContext::AddWidgetAction(m_pItemList, DOODAD_FIRST, AGUICommands::COMMAND_INFO);
	m_pBuyAction = AGUIInputContext::AddWidgetAction(m_pItemList, DOODAD_SECOND, AGUICommands::COMMAND_PURCHASE);
	m_pListEmpty = m_pGUIDialog->FindNamedChild("ItemListEmpty");
	m_pBlankIcon = jpog::FindTextureSection(TSystem::GetCStringPool()->Get("Fossil_Amber_1"));
	m_oPanel.pQualityLabel->SetParameter(0, TSystem::GetLocale()->Get(TEXT_QUALITY));
	if (m_pItemList->GetBlankItem() == nullptr)
		m_pItemList->SetBlankItem(MakeListItem(nullptr));
}

AFossilMarketDialog::~AFossilMarketDialog()
{
	m_oItemChangeListener.Disconnect();
	m_pItemList->DeleteItemList();
	m_pItemList->RemoveAllItems();
	jpog::DeleteWidgetAction(*m_pItemList, m_pBuyAction);
	jpog::DeleteWidgetAction(*m_pItemList, m_pInfoAction);
	delete m_pItemList->GetBlankItem();
	m_pItemList->SetBlankItem(nullptr);
	m_oPanel.pHeading->SetParameter(0, TLString());
	m_oPanel.Clear();
}

bool AFossilMarketDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_PURCHASE)
		return OnBuyItem(widget);
	if (command == AGUICommands::COMMAND_INFO)
	{
		GetState().TransferControl(
		    new ADinopediaState(&ADinopediaSpeciesDialog::m_sClass, m_oPanel.pName->GetParameter(0).GetTLString()));
		return true;
	}
	return AGameDialog::ProcessCommand(command, widget);
}

bool AFossilMarketDialog::OnActivate()
{
	const bool result = AFullScreenDialog::OnActivate();
	jpog::SetDialogHint(TEXT_HINT);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	m_pItemList->SizeToFit(LIST_ROWS, LIST_COLUMNS);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	m_oMarketListener.Connect(GetManager().GetMarketUpdateEmitter(), this, OnMarketUpdate, 0);
	m_oSequencingListener.Connect(GetManager().GetSequencingCompletedEmitter(), this, OnSequencingCompleted, 0);
	Toshi::TGUIScreen& screen = *m_pGUIDialog->GetScreen();
	m_oFocusListener.Connect(screen.GetFocusChangeEmitter(), this, OnFocusChange, 0);
	m_oItemSelectListener.Connect(m_pItemList->GetActionEmitter(), this, OnItemSelect, 0);
	m_pGUIDialog->SetDefaultFocus(m_pItemList);
	RegenerateInventory();
	UpdateInfo(FindDNAItem(screen.GetFocusedWidget()));
	AParkEventSystem::GetParkEventSystem()->AddEvent(EVENT_OPENED, false, 0, 0.0f);
	return result;
}

bool AFossilMarketDialog::OnDeactivate()
{
	m_oFocusListener.Disconnect();
	m_oMarketListener.Disconnect();
	m_oSequencingListener.Disconnect();
	m_oItemSelectListener.Disconnect();
	m_pItemList->RemoveAllItems();
	jpog::SetDialogHint(0);
	return AFullScreenDialog::OnDeactivate();
}

bool AFossilMarketDialog::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void AFossilMarketDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
}

void AFossilMarketDialog::RegenerateInventory()
{
	m_pItemList->RemoveAllItems();
	Toshi::TNodeList<ADNAItem>& items = GetManager().GetMarketItems();
	m_pItemList->SetState(TGUIWidget::STATE_VISIBLE, !items.IsEmpty());
	m_pListEmpty->SetState(TGUIWidget::STATE_VISIBLE, items.IsEmpty());
	ItemListData* selected = nullptr;
	for (ADNAItem* item = items.Begin(); item != items.End(); item = item->Next())
	{
		ItemListData* data = MakeListItem(item);
		// Quirk `list-first-selected`: the list selects the first item here, so that one stays selected (an original
		// bug).
		m_pItemList->AddItem(data);
		if (item->GetUID() == m_iSelectedUID)
			selected = data;
	}
	m_pItemList->RefreshItemList();
	if (selected != nullptr)
		m_pItemList->SelectItem(selected);
	else
		m_iSelectedUID = -1;
}

void AFossilMarketDialog::UpdateInfo(ADNAItem* item)
{
	const bool isFossil = item != nullptr && item->GetType() == ADinoConstants::ITEM_TYPE_FOSSIL;
	m_oPanel.pName->SetState(TGUIWidget::STATE_VISIBLE, item != nullptr);
	m_pBuyAction->SetEnabled(item != nullptr);
	if (item != nullptr)
	{
		m_oPanel.ShowOrigin(*item);
		ALocale::FormatMoney(item->GetBuyValue(), jpog::GetOwnText(*m_oPanel.pValue));
		if (isFossil)
			m_oPanel.ShowSpecies(*item);
		else
			m_oPanel.ShowNoSpecies(TSystem::GetLocale()->Get(TEXT_AMBER));
	}
	m_pInfoAction->SetEnabled(isFossil);
	AGUISystem::GetGUISystem()->GetInputContext()->UpdateStatusDisplay();
}

AFossilMarketDialog::ItemListData* AFossilMarketDialog::MakeListItem(ADNAItem* item)
{
	if (item == nullptr)
		return new ItemListData(nullptr, TLString(), m_pBlankIcon, TGUIWidget::STATE_VISIBLE);
	Toshi::TLocale* locale = TSystem::GetLocale();
	TLString name;
	if (item->GetType() == ADinoConstants::ITEM_TYPE_FOSSIL)
	{
		const ADinoInfo& dino = *GetManager().GetDinoList()->GetDinoInfo(item->GetDinoIndex());
		Toshi::TWString text;
		text.Format(Toshi::TWString("%s %s").GetString(0), dino.GetScreenName().GetLocalisedString().GetString(0),
		            locale->Get(TEXT_FOSSIL).GetLocalisedString().GetString(0));
		name = locale->GetTemporary(text);
	}
	else
		name = locale->Get(TEXT_AMBER);
	return new ItemListData(item, name, item->GetIcon(),
	                        TGUIWidget::STATE_VISIBLE | (CanBuy(*item) ? TGUIWidget::STATE_ENABLED : 0u));
}

ADNAItem* AFossilMarketDialog::FindDNAItem(TGUIWidget* widget)
{
	return widget == m_pItemList ? jpog::GetSelectedDNAItem(*m_pItemList) : nullptr;
}

bool AFossilMarketDialog::OnBuyItem(TGUIWidget* widget)
{
	ADNAItem* item = FindDNAItem(widget);
	if (!CanBuy(*item))
	{
		jpog::ShowPopup(TEXT_SORRY, TEXT_TOO_EXPENSIVE);
		return true;
	}
	if (GetManager().IsStorageFull())
	{
		jpog::ShowPopup(TEXT_SORRY, TEXT_STORAGE_FULL);
		ASoundManager::GetInstance()->PlaySound(SOUND_STORAGE_FULL);
		return true;
	}
	Toshi::TLocale* locale = TSystem::GetLocale();
	auto* question = new AMessagePopupState(
	    locale->Get(TEXT_WARNING), locale->Get(TEXT_BUY_QUESTION), false, AGUICommands::COMMAND_YES,
	    AGUICommands::COMMAND_NO, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, QUESTION_TIME);
	m_pBoughtItem = item;
	m_oBuyListener.Connect(&question->GetResponseEmitter(), this, OnBuyItemConfirm, 0);
	GetState().TransferControl(question);
	return true;
}

bool TSTDCALL AFossilMarketDialog::OnBuyItemConfirm(AFossilMarketDialog* dialog, AMessagePopupState* popup,
                                                    AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand == AGUICommands::COMMAND_YES)
	{
		dialog->m_iSelectedUID = jpog::GetNeighbourUID(*dialog->m_pBoughtItem, dialog->m_iSelectedUID);
		GetManager().Purchase(dialog->m_pBoughtItem);
		dialog->RegenerateInventory();
		ASoundManager::GetInstance()->PlayVoice(VOICE_BOUGHT, VOICE_TYPE_DNA);
	}
	popup->RemoveSelf();
	return true;
}

bool TSTDCALL AFossilMarketDialog::OnItemChange(AFossilMarketDialog* dialog, PGUIListBox* list,
                                                Toshi::PGUIItemChangeEvent*)
{
	ADNAItem* item = jpog::GetSelectedDNAItem(*list);
	dialog->m_iSelectedUID = item != nullptr ? item->GetUID() : -1;
	dialog->UpdateInfo(item);
	return true;
}

bool TSTDCALL AFossilMarketDialog::OnItemSelect(AFossilMarketDialog*, PGUIListBox* list, Toshi::TGUIActionEvent*)
{
	if (list->GetSelectedItem() != nullptr)
		AGUISystem::GetGUISystem()->GetInputContext()->PopupContextMenu(list);
	return true;
}

bool TSTDCALL AFossilMarketDialog::OnFocusChange(AFossilMarketDialog* dialog, Toshi::TGUIScreen*,
                                                 Toshi::TGUIFocusChangeEvent* event)
{
	dialog->UpdateInfo(dialog->FindDNAItem(event->m_pTo));
	// Only species have something to read.
	const bool isAmber = dialog->m_oPanel.pName->GetParameter(0).GetTLString() == TSystem::GetLocale()->Get(TEXT_AMBER);
	dialog->m_pInfoAction->SetEnabled(!isAmber);
	AGUISystem::GetGUISystem()->GetInputContext()->UpdateStatusDisplay();
	return true;
}

bool TSTDCALL AFossilMarketDialog::OnSequencingCompleted(AFossilMarketDialog* dialog, ADNAManager*,
                                                         ADNAManager::SequencingCompletedEvent*)
{
	dialog->RegenerateInventory();
	dialog->UpdateInfo(dialog->FindDNAItem(dialog->m_pGUIDialog->GetScreen()->GetFocusedWidget()));
	return true;
}

bool TSTDCALL AFossilMarketDialog::OnMarketUpdate(AFossilMarketDialog* dialog, ADNAManager*,
                                                  ADNAManager::MarketUpdateEvent*)
{
	dialog->RegenerateInventory();
	dialog->UpdateInfo(dialog->FindDNAItem(dialog->m_pGUIDialog->GetScreen()->GetFocusedWidget()));
	return true;
}
