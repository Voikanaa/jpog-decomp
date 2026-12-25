#include "game/AMailReadingState.h"

#include "game/AGUISystem.h"
#include "game/ALocale.h"
#include "game/AParkEventHudElement.h"
#include "game/ASoundManager.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using namespace Toshi;
using Commands = AGUICommands;

namespace
{

constexpr unsigned int HUD_MAIL_LIST = 0x20;
constexpr unsigned int HUD_MESSAGE = 0x4000;
constexpr unsigned int HUD_TOOLBAR = 2;
constexpr unsigned int HUD_MAP = 0x8000;

constexpr int MAX_WIDTH = 400;
constexpr int MAX_HEIGHT = 350;
constexpr int GAP = 8; // between the window and the senders

constexpr int TEXT_MESSAGE_COUNT = 0x1401; // "%1 of %2"

// By AParkEventInfo::Sender and Priority.
constexpr int SENDER_NAMES[] = {8263, 8264, 8266, 8267, 8268, 8269, 8270, 8271};
constexpr int SENDER_TITLES[] = {8253, 8254, 8256, 8257, 8258, 8259, 8260, 8261};
constexpr int PRIORITY_NAMES[] = {8273, 8274, 8275};

enum : int // of ASoundManager::PlayVoice, whose advisors have another order
{
	VOICE_NORMAL = 0,
	VOICE_URGENT = 2
};

TLString GetText(int id)
{
	return TSystem::GetLocale()->Get(id);
}

void ClearText(TGUIWidget& widget)
{
	widget.SetParameter(0, TLString());
}

} // namespace

JPOG_DEFINE_CLASS(AMailReadingState, AGameState)

TGUIWidget* AMailReadingState::m_pParkEventMessageWindow = nullptr;
TGUIWidget* AMailReadingState::m_pParkEventMessageSourceTitle = nullptr;
TGUIWidget* AMailReadingState::m_pParkEventMessageSourceName = nullptr;
TGUIWidget* AMailReadingState::m_pParkEventMessageUrgency = nullptr;
TGUIWidget* AMailReadingState::m_pParkEventMessageMailCount = nullptr;
TGUIWidget* AMailReadingState::m_pParkEventMessageMessage = nullptr;
PGUIButton* AMailReadingState::m_pParkEventMessageGoto = nullptr;
PGUIButton* AMailReadingState::m_pParkEventMessageDelete = nullptr;
PGUISliderBar* AMailReadingState::m_pParkEventMessageScrollBar = nullptr;

AMailReadingState::AMailReadingState()
{
	AGUISystem& system = *AGUISystem::GetGUISystem();
	if (m_pParkEventMessageWindow == nullptr)
	{
		m_pParkEventMessageWindow = system.GetSkuDialog("EventMessagePopup");
		TGUIWidget& window = *m_pParkEventMessageWindow;
		system.GetScreen()->AddWidget(&window, 0);
		window.SetState(TGUIWidget::STATE_VISIBLE, false);
		window.SetState(TGUIWidget::STATE_ENABLED, TGUIWidget::STATE_ENABLED);
		m_pParkEventMessageSourceTitle = window.FindNamedChild("SourceTitle");
		m_pParkEventMessageSourceName = window.FindNamedChild("SourceName");
		m_pParkEventMessageUrgency = window.FindNamedChild("Urgency");
		m_pParkEventMessageMailCount = window.FindNamedChild("MailCount");
		m_pParkEventMessageMessage = window.FindNamedChild("Message");
		m_pParkEventMessageGoto = static_cast<PGUIButton*>(window.FindNamedChild("Goto"));
		m_pParkEventMessageDelete = static_cast<PGUIButton*>(window.FindNamedChild("Delete"));
		m_pParkEventMessageScrollBar = static_cast<PGUISliderBar*>(window.FindNamedChild("PositionBar"));
		m_pParkEventMessageScrollBar->SetStepValue(1.0f);
	}
	m_pHudElement = static_cast<AParkEventHudElement*>(system.FindHudElement(&AParkEventHudElement::m_sClass));
}

AMailReadingState::~AMailReadingState()
{
	ClearText(*m_pParkEventMessageUrgency);
	ClearText(*m_pParkEventMessageSourceTitle);
	ClearText(*m_pParkEventMessageSourceName);
	ClearText(*m_pParkEventMessageMailCount);
	ClearText(*m_pParkEventMessageMessage);
	m_pParkEventMessageWindow->InvalidateComponentCache(true);
}

bool AMailReadingState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	switch (command)
	{
	case Commands::COMMAND_MAIL:
		RemoveSelf();
		return true;
	case Commands::COMMAND_START:
	case Commands::COMMAND_MAIL_GOTO:
	case Commands::COMMAND_VIEW_MOVIE:
	{
		AParkEvent* event = m_pEvent;
		AParkEvent::ActionType action = AParkEvent::ACTION_NONE;
		if (m_pFolder != nullptr && event != nullptr && event->CanDoAction(action))
		{
			PlayTransitionSound(3);
			RemoveSelf(); // deletes this state
			event->DoAction();
		}
		return true;
	}
	case Commands::COMMAND_PREV_SELECTION:
	case Commands::COMMAND_UP:
		if (m_pFolder != nullptr && m_pEvent != nullptr && m_pEvent != m_pFolder->m_oEvents.Begin())
		{
			PlayTransitionSound(0);
			m_pEvent = m_pEvent->Prev();
			m_pPreviousEvent = m_pEvent->Prev();
			UpdateMessage();
		}
		return true;
	case Commands::COMMAND_NEXT_SELECTION:
	case Commands::COMMAND_DOWN:
		if (m_pFolder != nullptr && m_pEvent != nullptr && m_pEvent->Next() != m_pFolder->m_oEvents.End())
		{
			PlayTransitionSound(0);
			m_pEvent = m_pEvent->Next();
			m_pPreviousEvent = m_pEvent->Prev();
			UpdateMessage();
		}
		return true;
	case Commands::COMMAND_MAIL_DELETE:
		if (m_pHudElement->GetList().GetSelectedItem() != nullptr)
		{
			PlayTransitionSound(0);
			AParkEventSystem::GetParkEventSystem()->RemoveEvent(m_pEvent);
		}
		return true;
	default:
		return AGameState::ProcessCommand(command, widget);
	}
}

bool AMailReadingState::OnUpdate(float deltaTime)
{
	return ARootState::OnUpdate(deltaTime);
}

void AMailReadingState::OnInsertion()
{
	AGameState::OnInsertion();
	GetHUDState().SetHUD(static_cast<AGUIGameHUD::HUDComponents>((AGUIGameHUD::HUD_PARK | HUD_MAIL_LIST | HUD_MESSAGE) &
	                                                             ~(HUD_TOOLBAR | HUD_MAP)));
}

void AMailReadingState::OnRemoval()
{
	AGameState::OnRemoval();
}

void AMailReadingState::OnActivate()
{
	AGameState::OnActivate();
	PlayTransitionSound(6);
	AParkEventSystem& events = *AParkEventSystem::GetParkEventSystem();
	PGUIListBox& list = m_pHudElement->GetList();
	m_oFolderChangeListener.Connect(list.GetItemChangeEmitter(), this, OnFolderChange, 0);
	m_oEventArrivalListener.Connect(&events.GetEventAddedEmitter(), this, OnParkEventArrival, 0);
	m_oEventRemovalListener.Connect(&events.GetEventRemovedEmitter(), this, OnParkEventRemoval, 0);
	m_oScrollListener.Connect(m_pParkEventMessageScrollBar->GetValueEmitter(), this, OnScrollBar, 0);
	m_oGotoListener.Connect(m_pParkEventMessageGoto->GetActionEmitter(), this, OnGotoButton, 0);
	m_oDeleteListener.Connect(m_pParkEventMessageDelete->GetActionEmitter(), this, OnDeleteButton, 0);

	m_pHudElement->EnableInput(true);
	m_pHudElement->SetOpen(true);
	list.RequestFocus();
	list.SelectItem(list.GetItemData()->Begin());

	TGUIWidget& window = *m_pParkEventMessageWindow;
	int x = 0;
	int y = 0;
	m_pHudElement->GetPosition(x, y);
	window.SetFixedWidth(std::min(m_pHudElement->GetWidth(), MAX_WIDTH));
	window.SetFixedHeight(std::min(y - GAP - AGUISystem::SCREEN_MARGIN_TOP, MAX_HEIGHT));
	window.SetPosition(x, y - window.GetHeight() - GAP);
	window.Layout(-1, -1);
	window.Pack();

	// The oldest message, although a change of the folder shows the newest.
	m_pFolder = AParkEventHudElement::GetFolder(list.GetSelectedItem());
	m_pEvent = m_pFolder->m_oEvents.Last();
	m_pPreviousEvent = m_pEvent->Prev();
	UpdateMessage();
}

void AMailReadingState::OnDeactivate()
{
	PlayTransitionSound(6);
	AGUISystem::GetGUISystem()->GetScreen()->RequestFocus();
	m_pHudElement->SetOpen(false);
	m_pParkEventMessageWindow->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_oFolderChangeListener.Disconnect();
	m_oEventArrivalListener.Disconnect();
	m_oEventRemovalListener.Disconnect();
	m_oScrollListener.Disconnect();
	m_oGotoListener.Disconnect();
	m_oDeleteListener.Disconnect();
	AGameState::OnDeactivate();
}

void AMailReadingState::UpdateMessage()
{
	m_pHudElement->UpdateMessages(); // still counts this message as a new one
	if (m_pFolder == nullptr || m_pEvent == nullptr)
		return;
	m_pEvent->SetRead(true);
	int index = 0;
	int count = 0;
	AParkEventSystem::GetParkEventSystem()->FindEventIndex(m_pEvent, index, count);

	const AParkEventInfo& info = m_pEvent->GetInfo();
	const TLString urgency = GetText(PRIORITY_NAMES[info.m_iPriority]);
	m_pParkEventMessageUrgency->SetState(TGUIWidget::STATE_VISIBLE, !urgency.GetLocalisedString().IsEmpty());
	m_pParkEventMessageUrgency->SetParameter(0, urgency);
	m_pParkEventMessageSourceTitle->SetParameter(0, GetText(SENDER_TITLES[info.m_iSender]));
	m_pParkEventMessageSourceName->SetParameter(0, GetText(SENDER_NAMES[info.m_iSender]));
	m_pParkEventMessageMailCount->SetParameter(
	    0, ALocale::FormatTags(TEXT_MESSAGE_COUNT, PPropertyValue(index), PPropertyValue(count)));
	m_pParkEventMessageMessage->SetParameter(0, m_pEvent->GetText());
	TGUIWidget& window = *m_pParkEventMessageWindow;
	window.Layout(-1, -1);
	window.Pack();
	window.SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);

	AParkEvent::ActionType action = AParkEvent::ACTION_NONE;
	const bool canDoAction = m_pEvent->CanDoAction(action);
	m_pParkEventMessageGoto->SetState(TGUIWidget::STATE_VISIBLE, canDoAction);

	PGUISliderBar& slider = *m_pParkEventMessageScrollBar;
	slider.SetRange(0.0f, static_cast<float>(m_pFolder->m_oEvents.Count() - 1));
	slider.SetCurrentValue(static_cast<float>(index - 1));

	const bool canGoTo = canDoAction && action == AParkEvent::ACTION_GO_TO;
	GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_MAIL_DELETE,
	                                 canGoTo ? Commands::COMMAND_MAIL_GOTO : Commands::COMMAND_NONE,
	                                 Commands::COMMAND_NONE);
	PlayMessageVoice();
}

void AMailReadingState::PlayMessageVoice()
{
	static constexpr int VOICES[] = {0, 1, 2, 5, 4, 6, 7, 3}; // by sender
	const AParkEventInfo& info = m_pEvent->GetInfo();
	const int voice = info.m_iSender < static_cast<int>(std::size(VOICES)) ? VOICES[info.m_iSender] : 0;
	AParkEvent::ActionType action = AParkEvent::ACTION_NONE;
	if (!m_pEvent->CanDoAction(action))
		return;
	const int type = info.m_iPriority == AParkEventInfo::PRIORITY_HIGH ? VOICE_URGENT : VOICE_NORMAL;
	ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(voice),
	                                        static_cast<ASoundManager::VOICETYPE>(type));
}

AParkEvent* AMailReadingState::FindItem(AParkEventSystem::Folder* folder, int index)
{
	AParkEvent* event = folder->m_oEvents.Begin();
	for (; index > 0 && event != folder->m_oEvents.End(); --index)
		event = event->Next();
	return event;
}

bool TSTDCALL AMailReadingState::OnFolderChange(AMailReadingState* state, PGUIListBox*, PGUIItemChangeEvent* event)
{
	state->m_pFolder = AParkEventHudElement::GetFolder(event->m_pItem);
	if (state->m_pFolder != nullptr)
	{
		state->m_pEvent = state->m_pFolder->m_oEvents.Begin();
		state->m_pPreviousEvent = state->m_pEvent->Prev();
		state->UpdateMessage();
		m_pParkEventMessageWindow->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	}
	else
	{
		state->m_pEvent = nullptr;
		state->m_pPreviousEvent = nullptr;
		m_pParkEventMessageWindow->SetState(TGUIWidget::STATE_VISIBLE, false);
	}
	return true;
}

bool TSTDCALL AMailReadingState::OnFolderRemoval(AMailReadingState*, AParkEventSystem*, AParkEventSystem::Folder*)
{
	return true;
}

bool TSTDCALL AMailReadingState::OnParkEventRemoval(AMailReadingState* state, AParkEventSystem*, AParkEvent* event)
{
	if (AParkEventSystem::GetParkEventSystem()->IsFolderSetEmpty())
	{
		state->RemoveSelf();
		return true;
	}
	if (event == state->m_pEvent)
	{
		AParkEvent* previous = state->m_pPreviousEvent;
		const bool hasPrevious = previous != nullptr && previous != state->m_pFolder->m_oEvents.End();
		state->m_pEvent = hasPrevious ? previous : state->m_pFolder->m_oEvents.Begin();
		state->m_pPreviousEvent = state->m_pEvent->Prev();
	}
	else if (event == state->m_pPreviousEvent)
	{
		state->m_pPreviousEvent = state->m_pEvent->Prev();
	}
	state->UpdateMessage();
	return true;
}

bool TSTDCALL AMailReadingState::OnParkEventArrival(AMailReadingState* state, AParkEventSystem*, AParkEvent*)
{
	state->UpdateMessage();
	return true;
}

bool TSTDCALL AMailReadingState::OnDeleteButton(AMailReadingState* state, PGUIButton* button, TGUIActionEvent*)
{
	state->ProcessCommand(Commands::COMMAND_MAIL_DELETE, button);
	return true;
}

bool TSTDCALL AMailReadingState::OnGotoButton(AMailReadingState* state, PGUIButton* button, TGUIActionEvent*)
{
	state->ProcessCommand(Commands::COMMAND_MAIL_GOTO, button);
	return true;
}

bool TSTDCALL AMailReadingState::OnScrollBar(AMailReadingState* state, PGUISliderBar*, TGUIValueChangeEvent* event)
{
	state->m_pEvent = state->FindItem(state->m_pFolder, event->GetInteger());
	state->m_pPreviousEvent = state->m_pEvent->Prev();
	state->UpdateMessage();
	return true;
}
