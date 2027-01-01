#include "game/AScoreHudElement.h"

#include "game/AGUISystem.h"
#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MINI_GAME = 0x20000;

} // namespace

JPOG_DEFINE_CLASS(AScoreHudElement, AWidgetHudElement)

AScoreHudElement::~AScoreHudElement() = default;

bool AScoreHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("ScoreHUD"));
	SetPosition(GetScreenWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - GetWidth(), AGUISystem::SCREEN_MARGIN_TOP);
	m_pScore = GetWidget()->FindNamedChild("Score");
	jpog::GiveText(*m_pScore);
	m_pScore->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	return true;
}

void AScoreHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MINI_GAME) != 0);
}

void AScoreHudElement::SetScore(int score)
{
	jpog::FormatText(*m_pScore, TWString("%d"), score);
}
