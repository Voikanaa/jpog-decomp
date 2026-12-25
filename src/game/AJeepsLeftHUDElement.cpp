#include "game/AJeepsLeftHUDElement.h"

#include "game/AGUISystem.h"
#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MINI_GAME = 0x20000;

} // namespace

JPOG_DEFINE_CLASS(AJeepsLeftHUDElement, AWidgetHudElement)

AJeepsLeftHUDElement::AJeepsLeftHUDElement() = default;

AJeepsLeftHUDElement::~AJeepsLeftHUDElement() = default;

bool AJeepsLeftHUDElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("JeepsHUD"));
	SetPosition(GetScreenWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - GetWidth(), AGUISystem::SCREEN_MARGIN_TOP);
	for (int i = 0; i < PICTURE_COUNT; ++i)
	{
		m_apEmpty[i] = jpog::FindNumberedChild(*GetWidget(), "Empty%d", i + 1);
		m_apEmpty[i]->SetState(TGUIWidget::STATE_VISIBLE, false);
		m_apFull[i] = jpog::FindNumberedChild(*GetWidget(), "Full%d", i + 1);
		m_apFull[i]->SetState(TGUIWidget::STATE_VISIBLE, false);
	}
	m_bChanged = true;
	return true;
}

void AJeepsLeftHUDElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MINI_GAME) != 0);
}

void AJeepsLeftHUDElement::SetMaxJeeps(int count)
{
	m_iMax = count;
	m_bChanged = true;
}

void AJeepsLeftHUDElement::SetJeepsRemaining(int count)
{
	m_iRemaining = count;
	m_bChanged = true;
}

void AJeepsLeftHUDElement::Imp_UpdateAesthetics(float)
{
	if (!m_bChanged)
		return;
	m_bChanged = false;
	for (int i = 0; i < PICTURE_COUNT; ++i)
		m_apFull[i]->SetState(TGUIWidget::STATE_VISIBLE, i < m_iRemaining);
	if (TGUIWidget* widget = GetWidget())
	{
		widget->Pack();
		widget->Layout(-1, -1);
	}
}
