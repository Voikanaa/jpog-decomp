#include "game/AUnitLabelHudElement.h"

#include "game/AGUISystem.h"
#include "game/AUnit.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_UNIT_LABEL = 0x4;

} // namespace

JPOG_DEFINE_CLASS(AUnitLabelHudElement, AWidgetHudElement)

AUnitLabelHudElement::AUnitLabelHudElement() = default;

AUnitLabelHudElement::~AUnitLabelHudElement() = default;

bool AUnitLabelHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("UnitLabelHUD"));
	GetWidget()->Layout(-1, -1);
	GetWidget()->Pack();
	EnableInput(false);
	m_pMessage = GetWidget()->FindNamedChild("Message");
	return true;
}

void AUnitLabelHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_UNIT_LABEL) != 0);
}

void AUnitLabelHudElement::Connect(AUnitSelection& selection)
{
	m_oSelectionListener.Connect(&selection.GetUnitSelectionEmitter(), this, OnSelection, 0);
	m_oTargetListener.Connect(&selection.GetUnitTargetEmitter(), this, OnTarget, 0);
}

void AUnitLabelHudElement::Imp_Update(float)
{
	SetVisible(m_oUnit.Get() != nullptr);
}

// Stays at the right edge of the screen.
void AUnitLabelHudElement::ShowName()
{
	AUnit* unit = m_oUnit.Get();
	if (unit == nullptr)
		return;
	m_pMessage->SetParameter(0, unit->GetScreenName());
	TGUIWidget& widget = *GetWidget();
	widget.Layout(-1, -1);
	widget.Pack();
	widget.SetPosition(GetScreenWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - widget.GetWidth(), widget.GetYPos());
}

bool TSTDCALL AUnitLabelHudElement::OnSelection(AUnitLabelHudElement* element, AUnitSelection*,
                                                AUnitSelection::UnitSelectionEvent* event)
{
	element->m_oUnit.SetSelected(event->GetUnit());
	element->ShowName();
	return true;
}

bool TSTDCALL AUnitLabelHudElement::OnTarget(AUnitLabelHudElement* element, AUnitSelection*,
                                             AUnitSelection::UnitSelectionEvent* event)
{
	element->m_oUnit.SetTarget(event->GetUnit());
	element->ShowName();
	return true;
}
