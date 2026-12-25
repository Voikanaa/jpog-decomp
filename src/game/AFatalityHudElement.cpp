#include "game/AFatalityHudElement.h"

#include "game/AConstants.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/ParkState.h"
#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr auto SOUND_FATALITY = static_cast<ASound::SFXID>(4);

} // namespace

JPOG_DEFINE_CLASS(AFatalityHudElement, APopupHudElement)

AFatalityHudElement::AFatalityHudElement() : APopupHudElement("FatalityHUD", SOUND_FATALITY)
{
}

AFatalityHudElement::~AFatalityHudElement()
{
	if (m_pMoney != nullptr)
		m_pMoney->SetParameter(0, TLString());
	if (m_pCount != nullptr)
		m_pCount->SetParameter(0, TLString());
}

bool AFatalityHudElement::Init()
{
	const bool isReady = APopupHudElement::Init();
	m_pMoney = GetWidget()->FindNamedChild("Money");
	jpog::GiveText(*m_pMoney);
	m_pCount = GetWidget()->FindNamedChild("Count");
	jpog::GiveText(*m_pCount);
	return isReady;
}

void AFatalityHudElement::Trigger()
{
}

// Then the first time, the head office has something to say.
void AFatalityHudElement::OnEndTrigger()
{
	APopupHudElement::OnEndTrigger();
	m_iCost = 0;
	m_iCount = 0;
	if (!AParkManager::GetParkManager()->HasRecievedVisitorWarning())
		jpog::QueueGameEvent(jpog::GAME_EVENT_FATALITY);
}

void AFatalityHudElement::AddFatalityData(int count, int cost)
{
	m_iCount += count;
	m_iCost += cost;
	ALocale::FormatMoney(m_iCost, jpog::GetOwnText(*m_pMoney));
	jpog::FormatText(*m_pCount, "%i", m_iCount);
	GetWidget()->Layout(-1, -1);
	GetWidget()->Pack();
}

TListener<AFatalityHudElement, AParkInfo, AParkInfo::HumanFatalityEvent>& AFatalityHudElement::GetFatalityListener()
{
	return m_oFatalityListener;
}

bool TSTDCALL AFatalityHudElement::OnHumanFatality(AFatalityHudElement* element, AParkInfo*,
                                                   AParkInfo::HumanFatalityEvent* event)
{
	element->AddFatalityData(1, event->GetMoneyCost());
	element->OnTrigger(AConstants::GetFloatConstant(AConstantTypes::FatalityHudElementAppearTime));
	return true;
}
