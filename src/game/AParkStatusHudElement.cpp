#include "game/AParkStatusHudElement.h"

#include "game/AGUISystem.h"
#include "game/WidgetText.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_PARK_STATUS = 0x10000;

} // namespace

JPOG_DEFINE_CLASS(AParkStatusHudElement, AWidgetHudElement)

AParkStatusHudElement::AParkStatusHudElement() = default;

AParkStatusHudElement::~AParkStatusHudElement() = default;

bool AParkStatusHudElement::Init()
{
	const bool isReady = AWidgetHudElement::Init();
	LoadWidget(TCString("ParkStatusHUD"));
	m_apPictures[AParkManager::PARK_EMERGENCY] = AGUISystem::GetGUISystem()->GetGUIInterface()->FindTextureSection(
	    TSystem::GetCStringPool()->Get("ParkStatus_Emergency"));
	m_pIcon = GetWidget()->FindNamedChild("StatusIcon");
	m_pIcon->SetParameter(0, m_apPictures[AParkManager::PARK_CLOSED]);
	SetVisible(true);
	return isReady;
}

void AParkStatusHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_PARK_STATUS) != 0);
}

void AParkStatusHudElement::Imp_Update(float)
{
}

void AParkStatusHudElement::Imp_UpdateAesthetics(float)
{
}

TListener<AParkStatusHudElement, AParkManager, AParkManager::ParkStateEvent>& AParkStatusHudElement::
    GetStateChangeListener()
{
	return m_oStateChangeListener;
}

bool TSTDCALL AParkStatusHudElement::OnStateChange(AParkStatusHudElement* element, AParkManager*,
                                                   AParkManager::ParkStateEvent* event)
{
	element->SetVisible(true);
	element->m_pIcon->SetParameter(0, element->m_apPictures[event->m_eNewState]);
	element->GetWidget()->Layout(-1, -1);
	element->GetWidget()->Pack();
	return true;
}
