#pragma once

#include "common/abi.h"
#include "game/AGUICommands.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCString.h"

namespace jpog
{
struct HudView;
} // namespace jpog

// What a game state shows around its own dialog (SimJP.exe): messages, the parts of the HUD and the buttons that go
// with the state. Each state has one, and that of the current state is on the screen.
class AGUIGameHUD
{
	friend struct jpog::HudView;

public:
	// The parts of the HUD, one bit each. Our names.
	enum HUDComponents : unsigned int
	{
		HUD_NONE = 0,
		HUD_PARK = 0x5924B // what the states of the park have
	};
	// Our names.
	enum ContextButton : int
	{
		CONTEXT_BUTTON_1, // to go back
		CONTEXT_BUTTON_2,
		CONTEXT_BUTTON_3,
		CONTEXT_BUTTON_4,
		CONTEXT_BUTTON_COUNT
	};

	AGUIGameHUD();
	AGUIGameHUD(const AGUIGameHUD& other);
	AGUIGameHUD& operator=(const AGUIGameHUD& other);
	~AGUIGameHUD();

	void OnActivate();
	void OnDeactivate();

	void SetStatusMessage(Toshi::TLString message);
	// For some seconds, or until there is another one with 0.
	void SetHintMessage(Toshi::TLString message, float seconds);
	Toshi::TLString GetHintMessage();

	void SetHUD(HUDComponents components);
	void AddToHUD(HUDComponents components);
	void RemoveFromHUD(HUDComponents components);
	void ToggleHUD(HUDComponents components);
	HUDComponents GetHUD();

	// What a button does. Its text is that of the command, unless there is another one.
	void SetContextCommand(ContextButton button, AGUICommands::eSimJPCommandEnum command);
	void SetContextCommand(ContextButton button, AGUICommands::eSimJPCommandEnum command, Toshi::TLString text);
	void SetContextCommand(ContextButton button, Toshi::TLString text);
	void SetContextCommands(AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
	                        AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4);

	// The `.tml` of the picture, which AGUISystem shows while the state is the current one.
	void SetBackgroundMatLib(const char* file);
	void ClearBackgroundPicture();

private:
	Toshi::TLString m_oStatusMessage;
	Toshi::TLString m_oHintMessage;
	HUDComponents m_eComponents = HUD_NONE;
	AGUICommands::eSimJPCommandEnum m_aeCommands[CONTEXT_BUTTON_COUNT] = {};
	Toshi::TLString m_aLabels[CONTEXT_BUTTON_COUNT];
	Toshi::TCString m_oBackground;
	float m_fHintEndTime = 0.0f; // of the scheduler's time; 0 for never
};

namespace jpog
{

// What the states and the GUI read of a HUD; the original has no functions for that.
struct HudView
{
	const AGUIGameHUD& hud;

	AGUICommands::eSimJPCommandEnum GetCommand(int button) const { return hud.m_aeCommands[button]; }
	const Toshi::TLString& GetLabel(int button) const { return hud.m_aLabels[button]; }
	const Toshi::TLString& GetStatusMessage() const { return hud.m_oStatusMessage; }
	const Toshi::TCString& GetBackgroundMatLib() const { return hud.m_oBackground; } // of the picture
	float GetHintEndTime() const { return hud.m_fHintEndTime; }
};

} // namespace jpog
