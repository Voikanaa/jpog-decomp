#include "game/ATimeLeftHudElement.h"

#include "game/AGUISystem.h"
#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MINI_GAME = 0x20000;
constexpr int TEXT_NO_TIME = 0x105D;

} // namespace

JPOG_DEFINE_CLASS(ATimeLeftHudElement, AWidgetHudElement)

ATimeLeftHudElement::~ATimeLeftHudElement() = default;

bool ATimeLeftHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("TimeLeftHUD"));
	TGUIWidget* widget = GetWidget();
	SetPosition((GetScreenWidth() - GetWidth()) / 2 + AGUISystem::SCREEN_MARGIN_LEFT, AGUISystem::SCREEN_MARGIN_TOP);
	m_pTime = widget->FindNamedChild("TimeLeft");
	jpog::GiveText(*m_pTime);
	m_pTime->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	m_pTime->Pack();
	m_pTime->Layout(-1, -1);
	return true;
}

void ATimeLeftHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MINI_GAME) != 0);
}

void ATimeLeftHudElement::SetTime(float seconds)
{
	TWString& text = jpog::GetOwnText(*m_pTime);
	if (seconds < 0.0f)
	{
		text = TSystem::GetLocale()->Get(TEXT_NO_TIME).GetLocalisedString();
	}
	else if (m_eFormat == FORMAT_MINUTES_HUNDREDTHS)
	{
		const int minutes = static_cast<int>(seconds / 60.0f);
		const int wholeSeconds = static_cast<int>(seconds - static_cast<float>(minutes * 60));
		const int hundredths = static_cast<int>(seconds * 100.0f) - wholeSeconds * 100 - minutes * 6000;
		text.Format(TWString("%d:%.2d.%.2d").GetString(0), minutes, wholeSeconds, hundredths);
	}
	else if (m_eFormat == FORMAT_MINUTES)
	{
		const int minutes = static_cast<int>(seconds / 60.0f);
		text.Format(TWString("%d:%.2d").GetString(0), minutes, static_cast<int>(seconds) - minutes * 60);
	}
	else
	{
		text.Format(TWString("%.2f").GetString(0), static_cast<double>(seconds));
	}
	m_pTime->Pack();
	m_pTime->Layout(-1, -1);
}
