#include "game/AParkEventHudElement.h"

#include "game/AGUISystem.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "game/WidgetText.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MAIL = 0x40;
constexpr unsigned int COMPONENT_MAIL_LIST = 0x20; // with the faces

// The values of an item: the face while it is selected and while it isn't, and what is behind it.
constexpr int VALUE_BACKING = 2;
constexpr int VALUE_COUNT = 3;

constexpr unsigned int ITEM_STATE = TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE;

class FolderItem : public PGUIItemData
{
public:
	explicit FolderItem(AParkEventSystem::Folder& folder) : PGUIItemData(VALUE_COUNT, ITEM_STATE), m_pFolder(&folder) {}

	AParkEventSystem::Folder* m_pFolder;
};

} // namespace

JPOG_DEFINE_CLASS(AParkEventHudElement, AWidgetHudElement)

AParkEventHudElement::AParkEventHudElement() = default;

AParkEventHudElement::~AParkEventHudElement()
{
	delete m_pList->GetBlankItem();
	m_pList->SetBlankItem(nullptr);
	m_pList->DeleteItemList();
	m_pList->RemoveAllItems();
}

bool AParkEventHudElement::Init()
{
	static const char* const FACES[] = {"MailGrant",   "MailSattler", "MailWu",      "MailArnold",  "MailLudlow",
	                                    "MailMuldoon", "MailPowers",  "MailHammond", "MailHammond", "MailHammond"};
	static const char* const BACKINGS[] = {"MailIconBackingLow", "MailIconBackingLow", "MailIconBackingHigh"};
	static const char* const FLAGS[] = {"MailIconFlagLow", "MailIconFlagLow", "MailIconFlagHigh"};

	AWidgetHudElement::Init();
	const TManagedPtr<TGUIInterface> gui = AGUISystem::GetGUISystem()->GetGUIInterface();
	const auto findPicture = [&gui](const char* name)
	{ return gui->FindTextureSection(TSystem::GetCStringPool()->Get(name)); };

	LoadWidget(TCString("EventQueueHUD"));
	GetWidget()->SetState(TGUIWidget::STATE_ENABLED, TGUIWidget::STATE_ENABLED);
	m_pList = static_cast<PGUIListBox*>(GetWidget()->FindNamedChild("ListBox"));
	m_pList->SetHoverSelectMode(false);
	std::transform(std::begin(FACES), std::end(FACES), m_apFaces, findPicture);
	std::transform(std::begin(BACKINGS), std::end(BACKINGS), m_apBackings, findPicture);
	std::transform(std::begin(FLAGS), std::end(FLAGS), m_apFlags, findPicture);

	auto* blank = new PGUIItemData(VALUE_COUNT, ITEM_STATE);
	PPropertyValue* values = blank->GetParameterValues();
	values[0].SetTObject(m_apFaces[AParkEventInfo::SENDER_SATTLER]);
	values[1].SetTObject(m_apFaces[AParkEventInfo::SENDER_SATTLER]);
	values[VALUE_BACKING].SetTObject(m_apBackings[AParkEventInfo::PRIORITY_LOW]);
	m_pList->SetBlankItem(blank);

	m_pMessageCount = GetWidget()->FindNamedChild("MessageCount");
	m_pMessageCount->SetParameter(0, TSystem::GetLocale()->GetVolatile(TWString("0")));
	m_pMailIcon = GetWidget()->FindNamedChild("MailIcon");
	m_oMailListener.Connect(static_cast<PGUIButton*>(m_pMailIcon)->GetActionEmitter(), this, OnMailButton, 0);
	AddAllFolders();
	SetOpen(false);
	return true;
}

void AParkEventHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & (COMPONENT_MAIL | COMPONENT_MAIL_LIST)) != 0);
	m_pList->SetState(TGUIWidget::STATE_VISIBLE, (components & COMPONENT_MAIL_LIST) != 0);
}

void AParkEventHudElement::SetOpen(bool isOpen)
{
	const TGUIWidget* back = AGUISystem::GetGUISystem()->GetHUDDialog(AGUISystem::HUD_BACK);
	TGUIWidget& widget = *GetWidget();
	int x = 0;
	int y = 0;
	widget.GetPosition(x, y);
	const int right = GetScreenWidth() - AGUISystem::SCREEN_MARGIN_RIGHT;
	if (isOpen)
	{
		int backX = 0;
		int backY = 0;
		back->GetPosition(backX, backY);
		widget.SetPosition(backX + back->GetWidth(), y);
		widget.SetFixedWidth(right - (backX + back->GetWidth()));
		widget.Layout(-1, -1);
		widget.Pack();
	}
	else
	{
		m_pList->SelectItem(nullptr);
		widget.SetSizeModeHoriz(TGUIWidget::SIZE_PREFERRED);
		widget.Layout(-1, -1);
		widget.Pack();
		widget.SetPosition(right - widget.GetWidth(), y);
	}
	m_bOpen = isOpen;
}

PGUIItemData* AParkEventHudElement::CreateItem(AParkEventSystem::Folder& folder) const
{
	auto* item = new FolderItem(folder);
	PPropertyValue* values = item->GetParameterValues();
	values[0].SetTObject(m_apFaces[folder.m_iSender]);
	values[1].SetTObject(m_apFaces[folder.m_iSender]);
	values[VALUE_BACKING].SetTObject(m_apBackings[folder.m_iPriority]);
	return item;
}

AParkEventSystem::Folder* AParkEventHudElement::GetFolder(PGUIItemData* item)
{
	return item != nullptr ? static_cast<FolderItem*>(item)->m_pFolder : nullptr;
}

void AParkEventHudElement::AddAllFolders()
{
	m_pList->RemoveAllItems();
	TNodeList<AParkEventSystem::Folder>& folders = AParkEventSystem::GetParkEventSystem()->GetFolders();
	for (AParkEventSystem::Folder* folder = folders.Begin(); folder != folders.End(); folder = folder->Next())
		m_pList->AddItem(CreateItem(*folder));
	m_pList->RefreshItemList();
}

void AParkEventHudElement::UpdateMessages()
{
	int highest = AParkEventInfo::PRIORITY_LOW;
	TNodeList<PGUIItemData>& items = *m_pList->GetItemData();
	for (PGUIItemData* item = items.Begin(); item != items.End(); item = item->Next())
	{
		const int priority = GetFolder(item)->m_iPriority;
		item->GetParameterValues()[VALUE_BACKING].SetTObject(m_apBackings[priority]);
		highest = std::max(highest, priority);
	}
	m_pList->SelectItem(m_pList->GetSelectedItem());

	AParkEventSystem& system = *AParkEventSystem::GetParkEventSystem();
	const int unread = system.CountUnreadMessages();
	const int total = system.CountTotalMessages();
	if (unread > 0)
	{
		m_pMailIcon->SetParameter(0, PPropertyValue(m_apFlags[highest]));
		jpog::FormatText(*m_pMessageCount, TWString("%d"), unread);
		m_pMessageCount->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
		m_pMessageCount->Pack();
	}
	else
	{
		m_pMessageCount->SetState(TGUIWidget::STATE_VISIBLE, 0u);
	}
	SetVisible(total > 0);
}

bool TSTDCALL AParkEventHudElement::OnFolderAdded(AParkEventHudElement* element, AParkEventSystem*,
                                                  AParkEventSystem::Folder* folder)
{
	element->m_pList->AddItem(element->CreateItem(*folder));
	element->m_pList->RefreshItemList();
	element->SetOpen(element->m_bOpen);
	element->UpdateMessages();
	return true;
}

bool TSTDCALL AParkEventHudElement::OnFolderRemoved(AParkEventHudElement* element, AParkEventSystem*,
                                                    AParkEventSystem::Folder* folder)
{
	PGUIListBox& list = *element->m_pList;
	if (folder == nullptr) // all of them
	{
		list.RemoveAllItems();
		return true;
	}
	TNodeList<PGUIItemData>& items = *list.GetItemData();
	for (PGUIItemData* item = items.Begin(); item != items.End(); item = item->Next())
	{
		if (GetFolder(item) == folder)
		{
			list.RemoveItem(item);
			break;
		}
	}
	return true;
}

bool TSTDCALL AParkEventHudElement::OnEventChange(AParkEventHudElement* element, AParkEventSystem*, AParkEvent*)
{
	element->UpdateMessages();
	return true;
}

bool TSTDCALL AParkEventHudElement::OnMailButton(AParkEventHudElement*, PGUIButton* button, TGUIActionEvent*)
{
	ARootStateController::GetRootStateController()->GetCurrentGameState().ProcessCommand(AGUICommands::COMMAND_MAIL,
	                                                                                     button);
	return true;
}
