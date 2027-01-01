#include "game/ADNAInventoryDialog.h"

#include "game/ADinopediaSpeciesDialogs.h"
#include "game/ADinopediaState.h"
#include "game/AGUIInputContext.h"
#include "game/AInputMap.h"
#include "game/ALocale.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "game/WidgetText.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADNAInventoryDialog, AFullScreenDialog)

namespace
{

constexpr int TEXT_HINT = 0x105A;
constexpr int TEXT_WARNING = 0x100A;
constexpr int TEXT_SORRY = 0x1009;
constexpr int TEXT_QUEUE_FULL = 0x1007;
constexpr int TEXT_STORAGE_FULL = 0x1008;
constexpr int TEXT_SELL_QUESTION = 0x1003;
constexpr int TEXT_PRICE = 0x108A;
constexpr float QUESTION_TIME = 60.0f; // unused, as it isn't timed
constexpr int EVENT_OPENED = 0x90;

// The buttons for the commands of widgets.
constexpr int DOODAD_FIRST = 0x1000A;
constexpr int DOODAD_SECOND = 0x1000B;
constexpr int DOODAD_THIRD = 0x1000C;

constexpr int LIST_ROWS = 3;
constexpr int LIST_COLUMNS = 5;

constexpr auto VOICE_DONE = static_cast<ASoundManager::VOICE>(2);
constexpr auto VOICE_TYPE_DNA = static_cast<ASoundManager::VOICETYPE>(6);

ADNAManager& GetManager()
{
	return *AParkManager::GetDNAManager();
}

ARootState& GetState()
{
	return jpog::GetRootStateController().GetCurrentGameState();
}

void SetVisible(TGUIWidget& widget, bool isVisible)
{
	widget.SetState(TGUIWidget::STATE_VISIBLE, isVisible);
}

TLString GetItemName(const ADNAItem& item)
{
	if (item.GetType() == ADinoConstants::ITEM_TYPE_FOSSIL)
		return GetManager().GetDinoList()->GetDinoInfo(item.GetDinoIndex())->GetScreenName();
	return ADinoConstants::GetItemTypeName(item.GetType());
}

void SetAction(Toshi::TGUIWidgetAction& action, AGUICommands::eSimJPCommandEnum command, bool isEnabled)
{
	action.SetLabel(isEnabled ? AGUICommands::GetCommandString(command) : TLString());
	action.SetEnabled(isEnabled);
}

} // namespace

class ADNAInventoryDialog::ItemListData : public jpog::DNAItemData
{
public:
	using DNAItemData::DNAItemData;
	PGUIItemData* Clone() const override { return new ItemListData(*this); }
};

ADNAInventoryDialog::ADNAInventoryDialog() : AFullScreenDialog("ADNAInventoryDialog"), m_oPanel(*m_pGUIDialog)
{
	SetBackgroundPicture("Data/Matlibs/bkg_labback.tml");
	m_pItemList = static_cast<PGUIListBox*>(m_pGUIDialog->FindNamedChild("ItemList"));
	m_oItemChangeListener.Connect(m_pItemList->GetItemChangeEmitter(), this, OnItemChange, 0);
	m_pItemList->SetHoverSelectMode(true);
	m_pInfoAction = AGUIInputContext::AddWidgetAction(m_pItemList, DOODAD_FIRST, AGUICommands::COMMAND_INFO);
	m_pSellAction = AGUIInputContext::AddWidgetAction(m_pItemList, DOODAD_THIRD, AGUICommands::COMMAND_SELL);
	m_pSequenceAction = AGUIInputContext::AddWidgetAction(m_pItemList, DOODAD_SECOND, AGUICommands::COMMAND_SEQUENCE);
	m_pListEmpty = m_pGUIDialog->FindNamedChild("ItemListEmpty");
	m_pCurrentIcon = m_pGUIDialog->FindNamedChild("CurrentIcon");
	m_pCurrentName = m_pGUIDialog->FindNamedChild("CurrentName");
	m_pCurrentProgress = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild("CurrentProgress"));
	for (int i = 0; i < QUEUE_SIZE; ++i)
	{
		m_apQueueIcons[i] = jpog::FindNumberedChild(*m_pGUIDialog, "QueueIcon%d", QUEUE_SIZE - i);
		AGUIInputContext::AddWidgetAction(m_apQueueIcons[i], DOODAD_FIRST, AGUICommands::COMMAND_REMOVE);
		AGUIInputContext::AddWidgetAction(m_apQueueIcons[i], DOODAD_SECOND,
		                                  i == 0 ? AGUICommands::COMMAND_NONE : AGUICommands::COMMAND_MOVE_UP);
	}
	m_pCurrentIcon->AddAction(DOODAD_SECOND, TLString(), AGUICommands::COMMAND_NONE);
	if (m_pItemList->GetBlankItem() == nullptr)
		m_pItemList->SetBlankItem(MakeListItem(nullptr));
}

ADNAInventoryDialog::~ADNAInventoryDialog()
{
	m_oItemChangeListener.Disconnect();
	m_pItemList->DeleteItemList();
	m_pItemList->RemoveAllItems();
	for (TGUIWidget* icon : m_apQueueIcons)
	{
		while (Toshi::TGUIWidgetAction* action = icon->GetActionList().Head())
			jpog::DeleteWidgetAction(*icon, action);
	}
	delete m_pItemList->GetBlankItem();
	m_pItemList->SetBlankItem(nullptr);
	jpog::DeleteWidgetAction(*m_pItemList, m_pSellAction);
	jpog::DeleteWidgetAction(*m_pItemList, m_pSequenceAction);
	jpog::DeleteWidgetAction(*m_pItemList, m_pInfoAction);
	m_pCurrentName->SetParameter(0, TLString());
	m_oPanel.Clear();
}

bool ADNAInventoryDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_INFO:
		GetState().TransferControl(
		    new ADinopediaState(&ADinopediaSpeciesDialog::m_sClass, m_oPanel.pName->GetParameter(0).GetTLString()));
		return true;
	case AGUICommands::COMMAND_SELL:
		return OnSellItem(widget);
	case AGUICommands::COMMAND_MOVE_UP:
		return OnMoveUpItem(widget);
	case AGUICommands::COMMAND_SEQUENCE:
		return OnSequenceItem(widget);
	case AGUICommands::COMMAND_REMOVE:
		return OnRemoveItem(widget);
	default:
		return AGameDialog::ProcessCommand(command, widget);
	}
}

bool ADNAInventoryDialog::OnActivate()
{
	const bool result = AFullScreenDialog::OnActivate();
	jpog::SetDialogHint(TEXT_HINT);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	m_pItemList->SizeToFit(LIST_ROWS, LIST_COLUMNS);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	m_oAcquisitionListener.Connect(GetManager().GetAcquisitionEmitter(), this, OnNewAcqusitions, 0);
	m_oSequencingListener.Connect(GetManager().GetSequencingCompletedEmitter(), this, OnSequencingCompleted, 0);
	m_oFocusListener.Connect(m_pGUIDialog->GetScreen()->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	m_oRolloverListener.Connect(m_pGUIDialog->GetScreen()->GetRolloverEmitter(), this, OnRollover, 0);
	m_oItemSelectListener.Connect(m_pItemList->GetActionEmitter(), this, OnItemSelect, 0);
	for (int i = 0; i < QUEUE_SIZE; ++i)
		m_aoInputListeners[i].Connect(m_apQueueIcons[i]->GetInputEmitter(), this, OnQueueItemInput, 0);
	m_aoInputListeners[QUEUE_SIZE].Connect(m_pCurrentIcon->GetInputEmitter(), this, OnQueueItemInput, 0);
	UpdateAll();
	AParkEventSystem::GetParkEventSystem()->AddEvent(EVENT_OPENED, false, 0, 0.0f);
	return result;
}

bool ADNAInventoryDialog::OnDeactivate()
{
	m_oFocusListener.Disconnect();
	m_oAcquisitionListener.Disconnect();
	m_oSequencingListener.Disconnect();
	m_oRolloverListener.Disconnect();
	m_oItemSelectListener.Disconnect();
	for (InputListener& listener : m_aoInputListeners)
		listener.Disconnect();
	m_pItemList->RemoveAllItems();
	jpog::SetDialogHint(0);
	return AFullScreenDialog::OnDeactivate();
}

bool ADNAInventoryDialog::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void ADNAInventoryDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
	m_pCurrentProgress->SetCurrentValue(GetManager().GetSequencingProgress());
}

void ADNAInventoryDialog::UpdateAll()
{
	const bool isEmpty = GetManager().GetItemsStored().IsEmpty();
	if (!isEmpty)
	{
		SetVisible(*m_pItemList, true);
		SetVisible(*m_pListEmpty, false);
	}
	RegenerateQueue();
	RegenerateInventory();
	UpdateCurrentItem();
	if (isEmpty)
	{
		SetVisible(*m_pItemList, false);
		SetVisible(*m_pListEmpty, true);
		if (GetManager().GetSequenceItem() != nullptr)
			SetVisible(*m_pCurrentIcon, true);
		m_pGUIDialog->SetDefaultFocus(m_pCurrentIcon);
	}
	else
	{
		SetVisible(*m_pItemList, true);
		m_pGUIDialog->SetDefaultFocus(m_pItemList);
	}
	UpdateInfo(FindDNAItem(m_pGUIDialog->GetScreen()->GetFocusedWidget()));
}

void ADNAInventoryDialog::RegenerateQueue()
{
	int count = 0;
	Toshi::TNodeList<ADNAItem>& items = GetManager().GetItemsQueued();
	// The original has no limit here: the queue is never longer.
	for (ADNAItem* item = items.Begin(); item != items.End() && count < QUEUE_SIZE; item = item->Next())
	{
		SetVisible(*m_apQueueIcons[count], true);
		m_apQueueIcons[count]->SetParameter(0, item->GetIcon());
		++count;
	}
	for (; count < QUEUE_SIZE; ++count)
		SetVisible(*m_apQueueIcons[count], false);
}

void ADNAInventoryDialog::RegenerateInventory()
{
	m_pItemList->RemoveAllItems();
	ItemListData* selected = nullptr;
	Toshi::TNodeList<ADNAItem>& items = GetManager().GetItemsStored();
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

void ADNAInventoryDialog::UpdateCurrentItem()
{
	const ADNAItem* item = GetManager().GetSequenceItem();
	if (item != nullptr)
	{
		m_pCurrentName->SetParameter(0, GetItemName(*item));
		m_pCurrentIcon->SetParameter(0, item->GetIcon());
	}
	SetVisible(*m_pCurrentName, item != nullptr);
	UpdateInfo(FindDNAItem(m_pGUIDialog->GetScreen()->GetFocusedWidget()));
}

void ADNAInventoryDialog::UpdateInfo(ADNAItem* item)
{
	SetVisible(*m_oPanel.pName, item != nullptr);
	if (item == nullptr)
		return;
	ALocale::FormatMoney(GetManager().GetSellValue(item), jpog::GetOwnText(*m_oPanel.pValue));
	const bool isFossil = item->GetType() == ADinoConstants::ITEM_TYPE_FOSSIL;
	if (item->IsFossilOrAmber())
		m_oPanel.ShowOrigin(*item);
	else
	{
		m_oPanel.pLocation->SetParameter(0, TLString());
		m_oPanel.pQuality->SetParameter(0, GetManager().GetSellPriceDescription(item));
		m_oPanel.pQualityLabel->SetParameter(0, Toshi::TSystem::GetLocale()->Get(TEXT_PRICE));
		m_oPanel.pEra->SetParameter(0, TLString());
	}
	if (isFossil)
		m_oPanel.ShowSpecies(*item);
	else
		m_oPanel.ShowNoSpecies(ADinoConstants::GetItemTypeName(item->GetType()));
	SetAction(*m_pSequenceAction, AGUICommands::COMMAND_SEQUENCE, item->IsFossilOrAmber());
	SetAction(*m_pInfoAction, AGUICommands::COMMAND_INFO, isFossil);
	AGUISystem::GetGUISystem()->GetInputContext()->UpdateStatusDisplay();
}

ADNAInventoryDialog::ItemListData* ADNAInventoryDialog::MakeListItem(ADNAItem* item)
{
	return new ItemListData(item, item != nullptr ? GetItemName(*item) : TLString(),
	                        item != nullptr ? item->GetIcon() : GetManager().GetAmberIcon(0),
	                        TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE);
}

ADNAItem* ADNAInventoryDialog::FindDNAItem(TGUIWidget* widget)
{
	if (widget == m_pItemList)
		return jpog::GetSelectedDNAItem(*m_pItemList);
	if (widget == m_pCurrentIcon)
		return GetManager().GetSequenceItem();
	int i = 0;
	Toshi::TNodeList<ADNAItem>& items = GetManager().GetItemsQueued();
	for (ADNAItem* item = items.Begin(); item != items.End() && i < QUEUE_SIZE; item = item->Next())
	{
		if (widget == m_apQueueIcons[i++])
			return item;
	}
	return nullptr;
}

bool ADNAInventoryDialog::OnRemoveItem(TGUIWidget* widget)
{
	ADNAItem* item = FindDNAItem(widget);
	if (GetManager().IsStorageFull())
		jpog::ShowPopup(TEXT_WARNING, TEXT_STORAGE_FULL);
	else
	{
		GetManager().AddStoredItem(item);
		UpdateAll();
		ASoundManager::GetInstance()->PlayVoice(VOICE_DONE, VOICE_TYPE_DNA);
	}
	return true;
}

bool ADNAInventoryDialog::OnSellItem(TGUIWidget* widget)
{
	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	m_pSoldItem = FindDNAItem(widget);
	auto* question = new AMessagePopupState(
	    locale->Get(TEXT_WARNING), locale->Get(TEXT_SELL_QUESTION), false, AGUICommands::COMMAND_YES,
	    AGUICommands::COMMAND_NO, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, QUESTION_TIME);
	m_oSellListener.Connect(&question->GetResponseEmitter(), this, OnSellItemConfirm, 0);
	GetState().TransferControl(question);
	return true;
}

bool ADNAInventoryDialog::OnSequenceItem(TGUIWidget* widget)
{
	ADNAItem* item = FindDNAItem(widget);
	if (!item->IsFossilOrAmber())
		return true;
	if (GetManager().IsQueueFull())
	{
		jpog::ShowPopup(TEXT_SORRY, TEXT_QUEUE_FULL);
		return true;
	}
	m_iSelectedUID = jpog::GetNeighbourUID(*item, m_iSelectedUID);
	GetManager().Sequence(item);
	UpdateAll();
	ASoundManager::GetInstance()->PlayVoice(VOICE_DONE, VOICE_TYPE_DNA);
	return true;
}

bool ADNAInventoryDialog::OnMoveUpItem(TGUIWidget* widget)
{
	GetManager().MoveUp(FindDNAItem(widget));
	RegenerateQueue();
	UpdateCurrentItem();
	if (TGUIWidget* next = widget->GetWindow()->GetFocusNeighbour(widget, TGUIWidget::NEIGHBOUR_RIGHT))
		next->RequestFocus();
	UpdateInfo(FindDNAItem(m_pGUIDialog->GetScreen()->GetFocusedWidget()));
	return true;
}

bool TSTDCALL ADNAInventoryDialog::OnRollover(ADNAInventoryDialog* dialog, Toshi::TGUIScreen*,
                                              Toshi::TGUIRolloverEvent* event)
{
	ADNAItem* item = dialog->FindDNAItem(event->m_pTo);
	dialog->m_bHasItemFocus = item != nullptr;
	dialog->UpdateInfo(item);
	return true;
}

bool TSTDCALL ADNAInventoryDialog::OnQueueItemInput(ADNAInventoryDialog*, TGUIWidget* widget,
                                                    Toshi::TGUIWidgetInputEvent* event)
{
	if (event->m_pInput->GetEventType() == Toshi::TInputInterface::EVENT_BUTTON_DOWN &&
	    AInputMap::GetInputMap()->IsInput(event->m_pInput->GetDoodad(), AGUICommands::COMMAND_SELECT))
	{
		AGUISystem::GetGUISystem()->GetInputContext()->PopupContextMenu(widget);
		event->m_bHandled = true;
	}
	return true;
}

bool TSTDCALL ADNAInventoryDialog::OnItemChange(ADNAInventoryDialog* dialog, PGUIListBox* list,
                                                Toshi::PGUIItemChangeEvent*)
{
	ADNAItem* item = jpog::GetSelectedDNAItem(*list);
	dialog->m_iSelectedUID = item != nullptr ? item->GetUID() : -1;
	if (item != nullptr)
		dialog->UpdateInfo(item);
	return true;
}

bool TSTDCALL ADNAInventoryDialog::OnItemSelect(ADNAInventoryDialog*, PGUIListBox* list, Toshi::TGUIActionEvent*)
{
	if (list->GetSelectedItem() != nullptr)
		AGUISystem::GetGUISystem()->GetInputContext()->PopupContextMenu(list);
	return true;
}

bool TSTDCALL ADNAInventoryDialog::OnFocusChange(ADNAInventoryDialog* dialog, Toshi::TGUIScreen*,
                                                 Toshi::TGUIFocusChangeEvent* event)
{
	ADNAItem* item = dialog->FindDNAItem(event->m_pTo);
	dialog->m_bHasItemFocus = item != nullptr;
	dialog->UpdateInfo(item);
	return true;
}

bool TSTDCALL ADNAInventoryDialog::OnSellItemConfirm(ADNAInventoryDialog* dialog, AMessagePopupState* popup,
                                                     AMessagePopupState::ResponseEvent* event)
{
	const bool isSold = event->m_eCommand == AGUICommands::COMMAND_YES; // the event goes with the pop-up
	popup->RemoveSelf();
	if (isSold)
	{
		dialog->m_iSelectedUID = jpog::GetNeighbourUID(*dialog->m_pSoldItem, dialog->m_iSelectedUID);
		GetManager().Sell(dialog->m_pSoldItem);
	}
	dialog->UpdateAll();
	return true;
}

bool TSTDCALL ADNAInventoryDialog::OnSequenceItemConfirm(ADNAInventoryDialog*, AMessagePopupState*,
                                                         AMessagePopupState::ResponseEvent*)
{
	return true;
}

bool TSTDCALL ADNAInventoryDialog::OnSequencingCompleted(ADNAInventoryDialog* dialog, ADNAManager*,
                                                         ADNAManager::SequencingCompletedEvent*)
{
	dialog->UpdateAll();
	return true;
}

bool TSTDCALL ADNAInventoryDialog::OnNewAcqusitions(ADNAInventoryDialog* dialog, ADNAManager*,
                                                    ADNAManager::AcquisitionEvent*)
{
	dialog->UpdateAll();
	if (!dialog->m_bHasItemFocus)
		dialog->m_pGUIDialog->RequestFocus();
	return true;
}
