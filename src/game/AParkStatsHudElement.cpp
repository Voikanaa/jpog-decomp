#include "game/AParkStatsHudElement.h"

#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_PARK_STATS = 0x20;

int GetTotal(AParkStatistics::StatisticType type)
{
	return static_cast<int>(AParkManager::GetParkStats()->GetStatistic(type).GetTotal());
}

} // namespace

JPOG_DEFINE_CLASS(AParkStatsHudElement, AWidgetHudElement)

AParkStatsHudElement::AParkStatsHudElement() = default;

AParkStatsHudElement::~AParkStatsHudElement() = default;

bool AParkStatsHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("ParkStatHUD"));
	GetWidget()->Layout(-1, -1);
	GetWidget()->Pack();
	EnableInput(false);
	SetVisible(true);
	m_pDinosaurs = GetWidget()->FindNamedChild("StatValue1");
	m_pVisitors = GetWidget()->FindNamedChild("StatValue2");
	for (TGUIWidget* value : {m_pDinosaurs, m_pVisitors})
	{
		jpog::GiveText(*value);
		value->SetState(TGUIWidget::STATE_VISIBLE, true);
	}
	return true;
}

void AParkStatsHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_PARK_STATS) != 0);
}

void AParkStatsHudElement::Imp_UpdateAesthetics(float)
{
	const TWString format("%d");
	jpog::FormatText(*m_pDinosaurs, format, GetTotal(AParkStatistics::STATISTIC_DINO_POPULATION));
	jpog::FormatText(*m_pVisitors, format, GetTotal(AParkStatistics::STATISTIC_VISITOR_POPULATION));
}
