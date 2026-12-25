#include "game/AMiniGameMouseHudElement.h"

#include "game/AGUISystem.h"
#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MINI_GAME = 0x20000;

} // namespace

JPOG_DEFINE_CLASS(AMiniGameMouseHudElement, AWidgetHudElement)

AMiniGameMouseHudElement::AMiniGameMouseHudElement() = default;

AMiniGameMouseHudElement::~AMiniGameMouseHudElement() = default;

bool AMiniGameMouseHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("MiniGameMouseContextHUD"));
	TGUIWidget* widget = GetWidget();
	SetPosition(AGUISystem::SCREEN_MARGIN_LEFT,
	            GetScreenHeight() - AGUISystem::SCREEN_MARGIN_BOTTOM - widget->GetHeight());
	m_apLabels[BUTTON_LEFT] = widget->FindNamedChild("LeftButtonContext");
	m_apLabels[BUTTON_RIGHT] = widget->FindNamedChild("RightButtonContext");
	for (TGUIWidget* label : m_apLabels)
		jpog::GiveText(*label);
	return true;
}

void AMiniGameMouseHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MINI_GAME) != 0);
}

void AMiniGameMouseHudElement::SetContextCommand(Button button, AGUICommands::eSimJPCommandEnum command)
{
	m_apLabels[button]->SetParameter(0, AGUICommands::GetCommandString(command));
	m_apLabels[button]->SetState(TGUIWidget::STATE_VISIBLE, true);
}
