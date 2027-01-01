#include "game/AUnitStatsHudElement.h"

#include "game/AGUISystem.h"
#include "game/AUnit.h"
#include "game/GameKernel.h"
#include "game/WidgetText.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_UNIT_STATS = 0x1;
constexpr float BLINK_TIME = 0.5f; // on for half of it
constexpr unsigned int FLAG_BLINKS = 1;

// By the number of the statistic.
const char* const PICTURES[] = {nullptr,
                                "icon_bubble_health",
                                "icon_bubble_hunger",
                                "icon_bubble_thirst",
                                "icon_bubble_waste",
                                "icon_bubble_security",
                                "icon_bubble_sat2",
                                "icon_bubble_fatigue",
                                "icon_bubble_cleanliness",
                                "icon_bubble_energylevel",
                                "icon_bubble_hunt",
                                "icon_bubble_tree",
                                "UnitStatBar_Crown",
                                "UnitStatBar_Gauge",
                                "icon_bubble_vaccine2",
                                "icon_bubble_vaccine1",
                                "icon_bubble_vaccine3",
                                nullptr};

constexpr const char* BLUE = "UnitStatBar_Blue";
constexpr const char* YELLOW = "UnitStatBar_yellow";
// The original doesn't set the one of the crown, which has no bar.
const char* const COLOURS[] = {nullptr,
                               BLUE,
                               YELLOW,
                               YELLOW,
                               YELLOW,
                               YELLOW,
                               BLUE,
                               YELLOW,
                               YELLOW,
                               YELLOW,
                               YELLOW,
                               YELLOW,
                               nullptr,
                               nullptr,
                               "UnitStatBar_Red",
                               "UnitStatBar_Green",
                               BLUE,
                               nullptr};

TGUITextureSection* FindPicture(const char* name)
{
	return name == nullptr ? nullptr
	                       : AGUISystem::GetGUISystem()->GetGUIInterface()->FindTextureSection(
	                             TSystem::GetCStringPool()->Get(name));
}

} // namespace

JPOG_DEFINE_CLASS(AUnitStatsHudElement, AWidgetHudElement)

AUnitStatsHudElement::AUnitStatsHudElement() = default;

AUnitStatsHudElement::~AUnitStatsHudElement()
{
	m_apExtras[VALUE_SCORE - NUM_BARS]->SetParameter(1, TLString());
}

bool AUnitStatsHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("UnitStatHUD"));
	TGUIWidget& widget = *GetWidget();
	widget.Layout(-1, -1);
	widget.Pack();
	EnableInput(false);
	for (int i = 0; i < NUM_BARS; ++i) // from right to left
	{
		m_apIcons[i] = jpog::FindNumberedChild(widget, "StatIcon%d", NUM_BARS - i);
		m_apBars[i] = static_cast<PGUISliderBar*>(jpog::FindNumberedChild(widget, "StatSlider%d", NUM_BARS - i));
		m_apBars[i]->SetRange(0.0f, 1.0f);
	}
	m_pLeftEnd = widget.FindNamedChild("LeftEnd");
	m_apExtras[VALUE_CROWN - NUM_BARS] = widget.FindNamedChild("Crown");
	m_apExtras[VALUE_GAUGE - NUM_BARS] = widget.FindNamedChild("Gauge");
	TGUIWidget* score = widget.FindNamedChild("Score");
	m_apExtras[VALUE_SCORE - NUM_BARS] = score;
	score->SetParameter(1, TSystem::GetLocale()->GetVolatile(TWString("")));
	for (int i = 0; i < NUM_PICTURES; ++i)
	{
		m_apPictures[i] = FindPicture(PICTURES[i]);
		m_apColours[i] = FindPicture(COLOURS[i]);
	}
	m_oPaintListener.Connect(m_apExtras[VALUE_GAUGE - NUM_BARS]->GetPaintEmitter(), this, OnPaintGauge, 0);
	return true;
}

void AUnitStatsHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_UNIT_STATS) != 0);
}

void AUnitStatsHudElement::Connect(AUnitSelection& selection)
{
	m_oSelectionListener.Connect(&selection.GetUnitSelectionEmitter(), this, OnSelection, 0);
	m_oTargetListener.Connect(&selection.GetUnitTargetEmitter(), this, OnTarget, 0);
}

void AUnitStatsHudElement::Imp_Update(float)
{
	const AUnit* unit = m_oUnit.Get();
	if (unit == nullptr)
	{
		SetVisible(false);
		return;
	}
	AUnit::Statistic statistics[VALUE_COUNT]{};
	float values[VALUE_COUNT]{};
	unsigned int flags[VALUE_COUNT]{};
	unit->GetStats(statistics, values, flags, NUM_BARS);
	unit->GetStatsEx(statistics + NUM_BARS, values + NUM_BARS, flags + NUM_BARS, VALUE_COUNT - NUM_BARS);
	for (int i = 0; i < VALUE_COUNT; ++i)
	{
		m_aValues[i].m_iStatistic = static_cast<int>(statistics[i]);
		m_aValues[i].m_fValue = values[i];
		m_aValues[i].m_uiFlags = flags[i];
		TMath::Clip(m_aValues[i].m_fValue, 0.0f, 1.0f);
	}
	ShowValues();
}

void AUnitStatsHudElement::ShowValues()
{
	const double time = jpog::GetGameKernel()->GetScheduler()->GetTotalTime();
	const bool isBlinkOn = std::fmod(time, static_cast<double>(BLINK_TIME)) < BLINK_TIME / 2.0f;
	bool isEmpty = true;
	for (int i = 0; i < NUM_BARS; ++i)
	{
		const Value& value = m_aValues[i];
		const bool isShown = value.m_iStatistic != 0;
		isEmpty = isEmpty && !isShown;
		TGUIWidget* panel = m_apBars[i]->GetParentWidget();
		panel->SetState(TGUIWidget::STATE_VISIBLE, isShown);
		panel->SetPlaceMode(isShown ? TGUIWidget::PLACE_MANAGED : TGUIWidget::PLACE_FIXED);
		m_apIcons[i]->SetParameter(0, m_apPictures[value.m_iStatistic]);
		m_apBars[i]->SetParameter(0, m_apColours[value.m_iStatistic]);
		m_apBars[i]->SetCurrentValue(value.m_fValue);
		m_apBars[i]->SetState(TGUIWidget::STATE_SELECTED, isBlinkOn && (value.m_uiFlags & FLAG_BLINKS) != 0);
	}
	for (int i = NUM_BARS; i < VALUE_COUNT; ++i)
	{
		const bool isShown = m_aValues[i].m_iStatistic != 0;
		isEmpty = isEmpty && !isShown;
		m_apExtras[i - NUM_BARS]->SetState(TGUIWidget::STATE_VISIBLE, isShown);
	}
	if (m_aValues[VALUE_SCORE].m_iStatistic != 0)
	{
		TWString& text = m_apExtras[VALUE_SCORE - NUM_BARS]->GetParameter(1).GetTLString().GetVolatileString();
		text.Format(TWString("%d%%").GetString(0), TMath::RoundToInt(m_aValues[VALUE_SCORE].m_fValue * 100.0f));
	}
	if (m_aValues[VALUE_CROWN].m_iStatistic != 0)
		m_apExtras[0]->SetParameter(0, m_apPictures[m_aValues[VALUE_CROWN].m_iStatistic]);
	m_pLeftEnd->SetState(TGUIWidget::STATE_SELECTED, m_aValues[VALUE_GAUGE].m_iStatistic != 0);
	SetVisible(!isEmpty);
	GetWidget()->Layout(-1, -1);
	GetWidget()->Pack();
	AGUISystem::GetGUISystem()->PositionHudElement(this, AGUISystem::ABSOLUTE_TOP_RIGHT);
}

bool TSTDCALL AUnitStatsHudElement::OnSelection(AUnitStatsHudElement* element, AUnitSelection*,
                                                AUnitSelection::UnitSelectionEvent* event)
{
	element->m_oUnit.SetSelected(event->GetUnit());
	return true;
}

bool TSTDCALL AUnitStatsHudElement::OnTarget(AUnitStatsHudElement* element, AUnitSelection*,
                                             AUnitSelection::UnitSelectionEvent* event)
{
	element->m_oUnit.SetTarget(event->GetUnit());
	return true;
}

// From the top, clockwise.
bool TSTDCALL AUnitStatsHudElement::OnPaintGauge(AUnitStatsHudElement* element, TGUIWidget*,
                                                 TGUIWidgetPaintEvent* event)
{
	const Value& value = element->m_aValues[VALUE_GAUGE];
	if (value.m_iStatistic == 0)
		return true;
	const TGUIWidget& gauge = *element->m_apExtras[VALUE_GAUGE - NUM_BARS];
	const float start = -TMath::PI / 2.0f;
	const float end =
	    value.m_fValue >= 1.0f ? -(TMath::FLOATEPSILON * 10.0f) + start : value.m_fValue * TMath::PI * 2.0f + start;
	event->m_pContext->DrawTexturePie(element->m_apPictures[value.m_iStatistic], TGUIColour(),
	                                  gauge.GetXPos() + gauge.GetWidth() / 2, gauge.GetYPos() + gauge.GetHeight() / 2,
	                                  start, end);
	return true;
}
