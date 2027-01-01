#include "game/AMiniGameMsgHudElement.h"

#include "game/AGUISystem.h"
#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

#include <cstddef>

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MINI_GAME = 0x20000;

template <std::size_t Count> void HideAll(TGUIWidget* const (&widgets)[Count])
{
	for (TGUIWidget* widget : widgets)
		widget->SetState(TGUIWidget::STATE_VISIBLE, false);
}

} // namespace

JPOG_DEFINE_CLASS(AMiniGameMsgHudElement, AWidgetHudElement)

AMiniGameMsgHudElement::AMiniGameMsgHudElement() = default;

AMiniGameMsgHudElement::~AMiniGameMsgHudElement()
{
	for (TGUIWidget* line : m_apLines)
	{
		if (line == nullptr)
			continue;
		jpog::GiveText(*line);
		line->InvalidateComponentCache(true);
	}
}

bool AMiniGameMsgHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("MiniGameMsgHUD"));
	TGUIWidget* widget = GetWidget();
	SetPosition(GetScreenWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - GetWidth(), AGUISystem::SCREEN_MARGIN_TOP);
	for (int i = 0; i < LINE_COUNT; ++i)
	{
		m_apLines[i] = jpog::FindNumberedChild(*widget, "MessageLine%d", i + 1);
		m_apLines[i]->SetState(TGUIWidget::STATE_VISIBLE, false);
		jpog::GiveText(*m_apLines[i]);
	}
	m_bChanged = true;
	widget->Pack();
	widget->Layout(-1, -1);
	return true;
}

void AMiniGameMsgHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MINI_GAME) != 0);
}

void AMiniGameMsgHudElement::SetLocalisedMessage(const TLString& text, int line)
{
	m_apLines[line]->SetParameter(0, text);
	m_apLines[line]->SetState(TGUIWidget::STATE_VISIBLE, true);
	m_bChanged = true;
}

void AMiniGameMsgHudElement::ClearMessage()
{
	HideAll(m_apLines);
	m_bChanged = true;
}

void AMiniGameMsgHudElement::SetHideDelay(float seconds)
{
	m_fHideDelay = seconds;
}

// Quirk `message-changed`: nothing resets m_bChanged, so the lines are arranged on every update.
void AMiniGameMsgHudElement::Imp_UpdateAesthetics(float deltaTime)
{
	if (m_fHideDelay > 0.0f)
	{
		m_fHideDelay -= deltaTime;
		if (m_fHideDelay < 0.0f)
			HideAll(m_apLines);
	}
	TGUIWidget* widget = GetWidget();
	if (!m_bChanged || widget == nullptr)
		return;
	widget->Pack();
	widget->Layout(-1, -1);
}
