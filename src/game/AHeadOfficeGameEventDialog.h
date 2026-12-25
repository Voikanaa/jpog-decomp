#pragma once

#include "game/AFullScreenDialog.h"
#include "game/AMessagePopupState.h"
#include "game/FeatureLock.h"
#include "game/PushButtonListener.h"

namespace Toshi
{
class TGUIScreen;
class TGUIScreenPaintEvent;
} // namespace Toshi

// The head office's messages that fill the screen (SimJP.exe).
class AHeadOfficeGameEventDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum EventType : int // our names
	{
		EVENT_VISITOR_DIED = 0,
		EVENT_MONEY_WARNING = 1, // which comes with some money
		EVENT_FIVE_STARS = 2,
		EVENT_MONEY_GAME_OVER = 3,
		EVENT_4 = 4,
		EVENT_NONE = 5
	};

	AHeadOfficeGameEventDialog();
	~AHeadOfficeGameEventDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;

	void SetEventType(const EventType& type); // also does what belongs to it
	void ActivateSoundEvent();                // what the advisor says, and the music
	void SetupWinUIButtons();
	void SetShouldFadeIn(bool shouldFadeIn);

	// Shows the message after an ADissolveState, but not in missions with action.
	static void TSTDCALL FadeInEvent(EventType type);

private:
	void SetFace(const Toshi::TCString& picture);
	void SetHeadingText(const int& textID);
	void SetDialogText(const int& textID);
	void SetDialogText(const Toshi::TLString& text);

	static bool TSTDCALL OnOKAction(AHeadOfficeGameEventDialog* dialog, PGUIPushButton* button,
	                                Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnLeaveAction(AHeadOfficeGameEventDialog* dialog, PGUIPushButton* button,
	                                   Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnContinueAction(AHeadOfficeGameEventDialog* dialog, PGUIPushButton* button,
	                                      Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnSaveAction(AHeadOfficeGameEventDialog* dialog, PGUIPushButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnLeaveActionResponse(AHeadOfficeGameEventDialog* dialog, AMessagePopupState* popup,
	                                           AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnGUIPaintHandler(AHeadOfficeGameEventDialog* dialog, Toshi::TGUIScreen* screen,
	                                       Toshi::TGUIScreenPaintEvent* event);

	int m_iVoiceChannel = -1;
	EventType m_eEventType = EVENT_NONE;
	bool m_bIsFadingIn = false;
	float m_fFadeTime = 1.0f; // left
	jpog::FeatureLock m_oFeatureLock;
	jpog::PushButtonListener<AHeadOfficeGameEventDialog> m_oOKListener;
	jpog::PushButtonListener<AHeadOfficeGameEventDialog> m_oLeaveListener;
	jpog::PushButtonListener<AHeadOfficeGameEventDialog> m_oSaveListener;
	jpog::PushButtonListener<AHeadOfficeGameEventDialog> m_oContinueListener;
	Toshi::TListener<AHeadOfficeGameEventDialog, AMessagePopupState, AMessagePopupState::ResponseEvent>
	    m_oResponseListener;
	// Nothing connects it, so the message doesn't fade in: ADissolveState does that.
	Toshi::TListener<AHeadOfficeGameEventDialog, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oPaintListener;
};
