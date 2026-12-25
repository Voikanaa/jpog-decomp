#pragma once

#include "game/AGameState.h"
#include "game/AParkEventSystem.h"
#include "toshi/gui/TGUIActionEvent.h"
#include "toshi/kernel/TEvent.h"

class AParkEventHudElement;
class PGUIButton;
class PGUIListBox;
class PGUISliderBar;

namespace jpog::test
{
struct MailWindowAccess;
} // namespace jpog::test

namespace Toshi
{
class PGUIItemChangeEvent;
class TGUIValueChangeEvent;
} // namespace Toshi

// The player reads the messages of the park (SimJP.exe): a window above the senders (AParkEventHudElement) shows one of
// the chosen sender's.
class AMailReadingState : public AGameState
{
	friend struct jpog::test::MailWindowAccess;

public:
	AMailReadingState();
	~AMailReadingState() override;

	Toshi::TClass& GetClass() const override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void UpdateMessage();
	void PlayMessageVoice();                                           // "Doctor Grant here"
	AParkEvent* FindItem(AParkEventSystem::Folder* folder, int index); // the list's end if there is none
	static bool TSTDCALL OnFolderChange(AMailReadingState* state, PGUIListBox* list, Toshi::PGUIItemChangeEvent* event);
	static bool TSTDCALL OnFolderRemoval(AMailReadingState* state, AParkEventSystem* system,
	                                     AParkEventSystem::Folder* folder);
	static bool TSTDCALL OnParkEventRemoval(AMailReadingState* state, AParkEventSystem* system, AParkEvent* event);
	static bool TSTDCALL OnParkEventArrival(AMailReadingState* state, AParkEventSystem* system, AParkEvent* event);
	static bool TSTDCALL OnDeleteButton(AMailReadingState* state, PGUIButton* button, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnGotoButton(AMailReadingState* state, PGUIButton* button, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnScrollBar(AMailReadingState* state, PGUISliderBar* slider,
	                                 Toshi::TGUIValueChangeEvent* event);

	// The window, which is made once.
	static Toshi::TGUIWidget* m_pParkEventMessageWindow;
	static Toshi::TGUIWidget* m_pParkEventMessageSourceTitle;
	static Toshi::TGUIWidget* m_pParkEventMessageSourceName;
	static Toshi::TGUIWidget* m_pParkEventMessageUrgency;
	static Toshi::TGUIWidget* m_pParkEventMessageMailCount;
	static Toshi::TGUIWidget* m_pParkEventMessageMessage;
	static PGUIButton* m_pParkEventMessageGoto;
	static PGUIButton* m_pParkEventMessageDelete;
	static PGUISliderBar* m_pParkEventMessageScrollBar;

	AParkEventSystem::Folder* m_pFolder = nullptr;
	AParkEvent* m_pEvent = nullptr;
	AParkEvent* m_pPreviousEvent = nullptr; // the one before it, or the list's end
	Toshi::TListener<AMailReadingState, PGUIListBox, Toshi::PGUIItemChangeEvent> m_oFolderChangeListener;
	Toshi::TListener<AMailReadingState, AParkEventSystem, AParkEventSystem::Folder> m_oFolderRemovalListener; // unused
	Toshi::TListener<AMailReadingState, AParkEventSystem, AParkEvent> m_oEventRemovalListener;
	Toshi::TListener<AMailReadingState, AParkEventSystem, AParkEvent> m_oEventArrivalListener;
	Toshi::TListener<AMailReadingState, PGUIButton, Toshi::TGUIActionEvent> m_oDeleteListener;
	Toshi::TListener<AMailReadingState, PGUIButton, Toshi::TGUIActionEvent> m_oGotoListener;
	Toshi::TListener<AMailReadingState, PGUISliderBar, Toshi::TGUIValueChangeEvent> m_oScrollListener;
	AParkEventHudElement* m_pHudElement;
};

JPOG_ASSERT_SIZE(AMailReadingState, 0xE4);
