#include "game/APriceTagHudElement.h"

#include "game/AGUISystem.h"
#include "game/ALocale.h"
#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_PRICE_TAG = 1;
constexpr int MARGIN_LEFT = 0x28;

} // namespace

JPOG_DEFINE_CLASS(APriceTagHudElement, AWidgetHudElement)

APriceTagHudElement::APriceTagHudElement() = default;

APriceTagHudElement::~APriceTagHudElement() = default;

bool APriceTagHudElement::Init()
{
	LoadWidget(TCString("PriceTagHUD"));
	m_pLabel = GetWidget()->FindNamedChild("PriceTagLabel");
	m_pDescription = GetWidget()->FindNamedChild("PriceTagDescription");
	jpog::GiveText(*m_pLabel);
	SetPosition(AGUISystem::SCREEN_MARGIN_LEFT + MARGIN_LEFT, AGUISystem::SCREEN_MARGIN_TOP);
	SetVisible(false);
	return AWidgetHudElement::Init();
}

void APriceTagHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_PRICE_TAG) != 0);
}

void APriceTagHudElement::Imp_Update(float)
{
}

void APriceTagHudElement::Imp_UpdateAesthetics(float)
{
}

void APriceTagHudElement::SetPriceTagText(unsigned int price, const TLString& description)
{
	ALocale::FormatMoney(static_cast<int>(price), jpog::GetOwnText(*m_pLabel));
	m_pDescription->SetParameter(0, description);
	GetWidget()->Layout(-1, -1);
	GetWidget()->Pack();
}

TListener<APriceTagHudElement, APlayerInfo, APlayerInfo::MoneyPreviewEvent>& APriceTagHudElement::
    GetMoneyPreviewListener()
{
	return m_oMoneyPreviewListener;
}

bool TSTDCALL APriceTagHudElement::OnMoneyPreview(APriceTagHudElement* element, APlayerInfo*,
                                                  APlayerInfo::MoneyPreviewEvent* event)
{
	element->SetVisible(event->IsActive());
	if (event->IsActive())
		element->SetPriceTagText(static_cast<unsigned int>(event->GetPreviewValue()), event->GetDescription());
	return true;
}
