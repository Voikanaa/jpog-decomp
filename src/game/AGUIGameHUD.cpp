#include "game/AGUIGameHUD.h"

#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"

using Toshi::TLString;

AGUIGameHUD::AGUIGameHUD() = default;
AGUIGameHUD::AGUIGameHUD(const AGUIGameHUD& other) = default;
AGUIGameHUD::~AGUIGameHUD() = default;

AGUIGameHUD& AGUIGameHUD::operator=(const AGUIGameHUD& other)
{
	m_oStatusMessage = other.m_oStatusMessage;
	m_oHintMessage = other.m_oHintMessage;
	m_eComponents = other.m_eComponents;
	for (int i = 0; i < CONTEXT_BUTTON_COUNT; ++i)
	{
		m_aeCommands[i] = other.m_aeCommands[i];
		m_aLabels[i] = other.m_aLabels[i];
	}
	m_oBackground = other.m_oBackground.GetString(0);
	m_fHintEndTime = other.m_fHintEndTime;
	return *this;
}

void AGUIGameHUD::OnActivate()
{
	if (m_fHintEndTime > 0.0f && jpog::GetGameKernel()->GetScheduler()->GetTotalTime() > m_fHintEndTime)
	{
		m_fHintEndTime = 0.0f;
		m_oHintMessage = TLString();
	}
	if (jpog::IsNewPark())
	{
		jpog::UpdateHintMessage();
		jpog::UpdateHUDComponents();
		jpog::UpdateContextButtonLabels();
	}
}

void AGUIGameHUD::OnDeactivate()
{
}

void AGUIGameHUD::SetStatusMessage(TLString message)
{
	if (m_oStatusMessage == message)
		return;
	m_oStatusMessage = message;
	jpog::UpdateHintMessage();
}

void AGUIGameHUD::SetHintMessage(TLString message, float seconds)
{
	// The same message again doesn't stay longer.
	if (m_oHintMessage == message)
		return;
	m_oHintMessage = message;
	m_fHintEndTime = seconds == 0.0f ? 0.0f : jpog::GetGameKernel()->GetScheduler()->GetTotalTime() + seconds;
	jpog::UpdateHintMessage();
}

TLString AGUIGameHUD::GetHintMessage()
{
	return m_oHintMessage;
}

void AGUIGameHUD::SetHUD(HUDComponents components)
{
	if (components == m_eComponents)
		return;
	m_eComponents = components;
	jpog::UpdateHUDComponents();
}

void AGUIGameHUD::AddToHUD(HUDComponents components)
{
	SetHUD(static_cast<HUDComponents>(m_eComponents | components));
}

void AGUIGameHUD::RemoveFromHUD(HUDComponents components)
{
	SetHUD(static_cast<HUDComponents>(m_eComponents & ~static_cast<unsigned int>(components)));
}

void AGUIGameHUD::ToggleHUD(HUDComponents components)
{
	SetHUD(static_cast<HUDComponents>(m_eComponents ^ components));
}

AGUIGameHUD::HUDComponents AGUIGameHUD::GetHUD()
{
	return m_eComponents;
}

void AGUIGameHUD::SetContextCommand(ContextButton button, AGUICommands::eSimJPCommandEnum command)
{
	SetContextCommand(button, command, AGUICommands::GetCommandString(command));
}

void AGUIGameHUD::SetContextCommand(ContextButton button, AGUICommands::eSimJPCommandEnum command, TLString text)
{
	m_aeCommands[button] = command;
	m_aLabels[button] = text;
	jpog::UpdateContextButtonLabels();
}

void AGUIGameHUD::SetContextCommand(ContextButton button, TLString text)
{
	SetContextCommand(button, AGUICommands::COMMAND_CUSTOM, text);
}

void AGUIGameHUD::SetContextCommands(AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
                                     AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4)
{
	const AGUICommands::eSimJPCommandEnum commands[CONTEXT_BUTTON_COUNT] = {button1, button2, button3, button4};
	for (int i = 0; i < CONTEXT_BUTTON_COUNT; ++i)
	{
		m_aeCommands[i] = commands[i];
		m_aLabels[i] = AGUICommands::GetCommandString(commands[i]);
	}
	jpog::UpdateContextButtonLabels();
}

void AGUIGameHUD::SetBackgroundMatLib(const char* file)
{
	m_oBackground = file;
}

void AGUIGameHUD::ClearBackgroundPicture()
{
	m_oBackground = "";
}
