#include "game/AResearchDialog.h"

#include "game/ALocale.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/AResearchItem.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/DNAItemPanel.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "game/WidgetText.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/gui/TGUIWindow.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AResearchDialog, AFullScreenDialog)

namespace
{

constexpr int TEXT_SORRY = 0x1009;
constexpr int TEXT_WARNING = 0x100A;
constexpr int TEXT_CHANGE_QUESTION = 0x101D; // another item is being researched
constexpr int TEXT_TOO_EXPENSIVE = 0x101E;
constexpr int TEXT_NO_RESEARCH = 0x1026;
constexpr float QUESTION_TIME = 60.0f; // unused, as it isn't timed
constexpr int EVENT_OPENED = 0x8F;
constexpr int LIST_ROWS = 3;
constexpr int LIST_COLUMNS = 2;

constexpr auto VOICE_STARTED = static_cast<ASoundManager::VOICE>(2);
constexpr auto VOICE_TYPE_RESEARCH = static_cast<ASoundManager::VOICETYPE>(6);

class ResearchData : public PGUIItemData
{
public:
	explicit ResearchData(AResearchItem* item)
	    : PGUIItemData(2, TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE), m_pItem(item)
	{
	}
	PGUIItemData* Clone() const override { return new ResearchData(*this); }

	AResearchItem* m_pItem; // null in the item that says how large the others are
};

AResearchManager& GetManager()
{
	return *AParkManager::GetResearchManager();
}

AResearchItem* GetSelectedItem(PGUIListBox& list)
{
	const auto* data = static_cast<ResearchData*>(list.GetSelectedItem());
	return data != nullptr ? data->m_pItem : nullptr;
}

bool CanPay(const AResearchItem& item)
{
	return item.IsPaidFor() || AParkManager::GetPlayerInfo()->CanCost(item.GetPriceCost(), APlayerInfo::MONEY_RESEARCH);
}

} // namespace

AResearchDialog::AResearchDialog() : AFullScreenDialog("AResearchDialog")
{
	SetBackgroundPicture("Data/Matlibs/bkg_labback.tml");
	for (int i = 1; i < AResearchManager::CATEGORY_COUNT; ++i)
	{
		const Toshi::TPCString& name = GetManager().GetCategoryName(static_cast<AResearchManager::Category>(i));
		auto* button = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild(name.GetCString().GetString(0)));
		m_apCategories[i] = button;
		m_aoGroupListeners[i].Connect(button->GetActionEmitter(), this, OnGroupSelect, 0);
	}
	m_pBlankIcon = jpog::FindTextureSection(TSystem::GetCStringPool()->Get("ResearchIcon_Fountain"));
	m_pCurrentIcon = m_pGUIDialog->FindNamedChild("CurrentIcon");
	m_pCurrentLabel = m_pGUIDialog->FindNamedChild("CurrentLabel");
	m_pCurrentProgress = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild("CurrentProgress"));
	m_pItemList = static_cast<PGUIListBox*>(m_pGUIDialog->FindNamedChild("ItemList"));
	m_pInfoTime = m_pGUIDialog->FindNamedChild("InfoTime");
	m_pInfoPrice = m_pGUIDialog->FindNamedChild("InfoPrice");
	m_pInfoName = m_pGUIDialog->FindNamedChild("InfoName");
	m_pInfoDescription = m_pGUIDialog->FindNamedChild("InfoDescription");
	if (m_pItemList->GetBlankItem() == nullptr)
		m_pItemList->SetBlankItem(MakeListItem(nullptr));
	m_pItemList->SetHoverSelectMode(true);
	m_oItemChangeListener.Connect(m_pItemList->GetItemChangeEmitter(), this, OnRowChange, 0);
	m_oItemSelectListener.Connect(m_pItemList->GetActionEmitter(), this, OnItemSelect, 0);
	jpog::GiveText(*m_pInfoTime);
	jpog::GiveText(*m_pInfoPrice);
	m_pCurrentProgress->SetRange(0.0f, 1.0f);
}

AResearchDialog::~AResearchDialog()
{
	m_pInfoTime->SetParameter(0, TLString());
	m_pInfoPrice->SetParameter(0, TLString());
	delete m_pItemList->GetBlankItem();
	m_pItemList->SetBlankItem(nullptr);
	m_pItemList->DeleteItemList();
	m_pItemList->RemoveAllItems();
}

bool AResearchDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	return AGameDialog::ProcessCommand(command, widget);
}

bool AResearchDialog::OnActivate()
{
	const bool result = AFullScreenDialog::OnActivate();
	Toshi::TGUIScreen& screen = *m_pGUIDialog->GetScreen();
	m_oFocusListener.Connect(screen.GetFocusChangeEmitter(), this, OnFocusChange, 0);
	m_oCompletedListener.Connect(&GetManager().m_oCompletionEmitter, this, OnResearchCompleted, 0);
	m_oAvailableListener.Connect(&GetManager().m_oAvailableEmitter, this, OnNewResearchAvailable, 0);
	m_eCategory = FindResearchCategory(screen.GetFocusedWidget());
	UpdateInfo(m_eCategory);
	UpdateAvailableList(m_eCategory);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	m_pItemList->SizeToFit(LIST_ROWS, LIST_COLUMNS);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	AParkEventSystem::GetParkEventSystem()->AddEvent(EVENT_OPENED, false, 0, 0.0f);
	return result;
}

bool AResearchDialog::OnDeactivate()
{
	m_oFocusListener.Disconnect();
	m_oCompletedListener.Disconnect();
	m_oAvailableListener.Disconnect();
	m_pItemList->RemoveAllItems();
	return AFullScreenDialog::OnDeactivate();
}

bool AResearchDialog::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void AResearchDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
	const AResearchItem* item = GetManager().GetCurrentResearch();
	m_pCurrentLabel->SetParameter(0, item != nullptr ? item->GetScreenName()
	                                                 : TSystem::GetLocale()->Get(TEXT_NO_RESEARCH));
	m_pCurrentIcon->SetState(TGUIWidget::STATE_VISIBLE, item != nullptr);
	if (item != nullptr)
		m_pCurrentIcon->SetParameter(0, item->GetIcon() != nullptr ? item->GetIcon() : m_pBlankIcon);
	m_pCurrentProgress->SetCurrentValue(GetManager().GetCurrentProgress());
}

void AResearchDialog::GotoCategory(AResearchManager::Category category)
{
	m_apCategories[category]->RequestFocus();
}

void AResearchDialog::UpdateAvailableList(AResearchManager::Category category)
{
	for (int i = 1; i < AResearchManager::CATEGORY_COUNT; ++i)
		m_apCategories[i]->SetState(TGUIWidget::STATE_SELECTED, i == category);
	m_pItemList->RemoveAllItems();
	if (category != AResearchManager::CATEGORY_UNDEFINED)
	{
		Toshi::TNodeList<AResearchItem>& items = GetManager().GetAvailableItems();
		for (AResearchItem* item = items.Begin(); item != items.End(); item = item->Next())
		{
			if (item != GetManager().GetCurrentResearch() && item->GetCategory() == category)
				m_pItemList->AddItem(MakeListItem(item));
		}
	}
	m_pItemList->RefreshItemList();
	m_pItemList->SetState(TGUIWidget::STATE_ENABLED, !m_pItemList->GetItemData()->IsEmpty());
	m_eCategory = category;
}

void AResearchDialog::UpdateInfo(AResearchManager::Category category)
{
	m_pInfoName->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pInfoDescription->SetParameter(0, GetManager().GetCategoryHelp(category));
	m_pInfoDescription->SetState(TGUIWidget::STATE_VISIBLE, true);
}

void AResearchDialog::UpdateInfo(AResearchItem* item)
{
	m_pInfoName->SetState(TGUIWidget::STATE_VISIBLE, item != nullptr);
	if (item == nullptr)
		return;
	const float time =
	    static_cast<float>(item->GetTimeCost()) * (1.0f - item->GetProgress()) / GetManager().GetResearchRate();
	ALocale::FormatTime(time, jpog::GetOwnText(*m_pInfoTime));
	ALocale::FormatMoney(item->IsPaidFor() ? 0 : item->GetPriceCost(), jpog::GetOwnText(*m_pInfoPrice));
	m_pInfoName->SetParameter(0, item->GetScreenName());
	m_pInfoDescription->SetParameter(0, item->GetDescription());
}

void AResearchDialog::StartResearch(AResearchItem* item)
{
	if (!CanPay(*item))
	{
		jpog::ShowPopup(TEXT_WARNING, TEXT_TOO_EXPENSIVE);
		return;
	}
	GetManager().StartResearch(item);
	UpdateAvailableList(m_eCategory);
	ASoundManager::GetInstance()->PlayVoice(VOICE_STARTED, VOICE_TYPE_RESEARCH);
}

PGUIItemData* AResearchDialog::MakeListItem(AResearchItem* item)
{
	auto* data = new ResearchData(item);
	data->GetParameterValues()[0].SetTLString(item != nullptr ? item->GetScreenName() : TLString());
	data->GetParameterValues()[1].SetTObject(item != nullptr && item->GetIcon() != nullptr ? item->GetIcon()
	                                                                                       : m_pBlankIcon);
	return data;
}

AResearchManager::Category AResearchDialog::FindResearchCategory(TGUIWidget* widget)
{
	for (int i = 1; i < AResearchManager::CATEGORY_COUNT; ++i)
	{
		if (m_apCategories[i] == widget)
			return static_cast<AResearchManager::Category>(i);
	}
	return AResearchManager::CATEGORY_UNDEFINED;
}

bool TSTDCALL AResearchDialog::OnFocusChange(AResearchDialog* dialog, Toshi::TGUIScreen*,
                                             Toshi::TGUIFocusChangeEvent* event)
{
	PGUIListBox* list = dialog->m_pItemList;
	if (event->m_pTo == list)
	{
		if (dialog->FindResearchCategory(event->m_pFrom) != AResearchManager::CATEGORY_UNDEFINED)
			dialog->m_pGUIDialog->SetFocusNeighbour(list, TGUIWidget::NEIGHBOUR_LEFT, event->m_pFrom);
		if (list->GetSelectedItem() != nullptr)
			dialog->UpdateInfo(GetSelectedItem(*list));
		return true;
	}
	if (event->m_pTo == nullptr || !event->m_pTo->IsDescendantOf(dialog->m_pGUIDialog))
		return true;
	if (event->m_pFrom == list)
		jpog::GetRootStateController().GetCurrentHUDState().SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_1,
		                                                                      AGUICommands::COMMAND_CLOSE);
	const AResearchManager::Category category = dialog->FindResearchCategory(event->m_pTo);
	dialog->UpdateAvailableList(category);
	dialog->UpdateInfo(category);
	list->SelectItem(nullptr);
	return true;
}

bool TSTDCALL AResearchDialog::OnGroupSelect(AResearchDialog* dialog, PGUIButton*, Toshi::TGUIActionEvent*)
{
	if (dialog->m_pItemList->GetItemData()->Count() > 0)
	{
		dialog->m_pItemList->RequestFocus();
		jpog::GetRootStateController().GetCurrentHUDState().SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_1,
		                                                                      AGUICommands::COMMAND_BACK);
	}
	return true;
}

bool TSTDCALL AResearchDialog::OnItemSelect(AResearchDialog* dialog, PGUIListBox*, Toshi::TGUIActionEvent*)
{
	AResearchItem* item = GetSelectedItem(*dialog->m_pItemList);
	if (!CanPay(*item))
	{
		jpog::ShowPopup(TEXT_SORRY, TEXT_TOO_EXPENSIVE);
		return true;
	}
	if (GetManager().GetCurrentResearch() == nullptr)
	{
		dialog->StartResearch(item);
		return true;
	}
	Toshi::TLocale* locale = TSystem::GetLocale();
	auto* question = new AMessagePopupState(
	    locale->Get(TEXT_WARNING), locale->Get(TEXT_CHANGE_QUESTION), true, AGUICommands::COMMAND_YES,
	    AGUICommands::COMMAND_NO, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, QUESTION_TIME);
	dialog->m_pNextItem = item;
	dialog->m_oResponseListener.Connect(&question->GetResponseEmitter(), dialog, OnChangeResearchResponse, 0);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(question);
	return true;
}

bool TSTDCALL AResearchDialog::OnRowChange(AResearchDialog* dialog, PGUIListBox* list, Toshi::PGUIItemChangeEvent*)
{
	dialog->UpdateInfo(GetSelectedItem(*list));
	return true;
}

bool TSTDCALL AResearchDialog::OnTeamSizeChange(AResearchDialog*, PGUISliderBar*, Toshi::TGUIValueChangeEvent* event)
{
	GetManager().SetTeamSize(event->GetInteger());
	return true;
}

bool TSTDCALL AResearchDialog::OnNewResearchAvailable(AResearchDialog* dialog, AResearchManager*,
                                                      AResearchManager::NewResearchAvailableEvent*)
{
	dialog->UpdateAvailableList(dialog->m_eCategory);
	return true;
}

bool TSTDCALL AResearchDialog::OnResearchCompleted(AResearchDialog*, AResearchManager*,
                                                   AResearchManager::ResearchCompletionEvent*)
{
	return true;
}

bool TSTDCALL AResearchDialog::OnChangeResearchResponse(AResearchDialog* dialog, AMessagePopupState*,
                                                        AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand == AGUICommands::COMMAND_YES)
		dialog->StartResearch(dialog->m_pNextItem);
	return false;
}
