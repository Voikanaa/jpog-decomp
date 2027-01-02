#pragma once

#include "game/AModalDialogState.h"
#include "toshi/kernel/TEvent.h"

class PGUIDialog;

namespace Toshi
{
class TLString;
} // namespace Toshi

namespace jpog::test
{
struct PopupAccess;
}

// Shows an AMessagePopup over the game, which is paused meanwhile (SimJP.exe).
class AMessagePopupState : public AModalDialogState
{
	friend struct jpog::test::PopupAccess;

public:
	struct ResponseEvent
	{
		AGUICommands::eSimJPCommandEnum m_eCommand; // of the button that was pressed
	};

	// With `closes` any button closes the message, and with `isTimed` it closes by itself after `seconds`. The button
	// "Yes", if there is one, has the focus at first.
	AMessagePopupState(const Toshi::TLString& heading, const Toshi::TLString& message, bool closes,
	                   AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
	                   AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4, bool isTimed,
	                   float seconds);
	// With another kind of AMessagePopup.
	AMessagePopupState(const Toshi::TLString& heading, const Toshi::TLString& message, bool closes,
	                   const Toshi::TClass* dialogClass, AGUICommands::eSimJPCommandEnum button1,
	                   AGUICommands::eSimJPCommandEnum button2, AGUICommands::eSimJPCommandEnum button3,
	                   AGUICommands::eSimJPCommandEnum button4, bool isTimed, float seconds);
	// With the focus on the button of `defaultCommand`, or the first one if it is COMMAND_NOT_FOUND.
	AMessagePopupState(const Toshi::TLString& heading, const Toshi::TLString& message,
	                   AGUICommands::eSimJPCommandEnum defaultCommand, bool closes,
	                   AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
	                   AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4, bool isTimed,
	                   float seconds);
	~AMessagePopupState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	// The player pressed a button. Can delete the state.
	virtual void OnSelection(AGUICommands::eSimJPCommandEnum command);

	Toshi::TEmitter<AMessagePopupState, ResponseEvent>& GetResponseEmitter() { return m_oResponseEmitter; }

protected:
	void SetHeading(const Toshi::TLString& text);
	void SetMessage(const Toshi::TLString& text);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TEmitter<AMessagePopupState, ResponseEvent> m_oResponseEmitter{this};
	bool m_bCloses;
	AGUICommands::eSimJPCommandEnum m_aeCommands[4]; // of the buttons 2, 4, 1 and 3
	PGUIDialog* m_pMask;                             // darkens what is behind; the GUI interface owns it
	float m_fTime;                                   // left
	bool m_bIsTimed;
};
