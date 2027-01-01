#include "game/AMiniGameStatsHudElement.h"

#include "game/AGUISystem.h"
#include "game/WidgetText.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MINI_GAME = 0x20000;

enum Part
{
	PART_FUEL,
	PART_HEALTH,
	PART_VISITORS,
	PART_TARGETS,
	PART_ITEMS
};

void SetNumber(const TGUIWidget& widget, int number)
{
	jpog::FormatText(widget, TWString("%d"), number);
}

TGUIWidget* FindNumber(const TGUIWidget& dialog, const char* name)
{
	TGUIWidget* widget = dialog.FindNamedChild(name);
	jpog::GiveText(*widget);
	return widget;
}

} // namespace

JPOG_DEFINE_CLASS(AMiniGameStatsHudElement, AWidgetHudElement)

AMiniGameStatsHudElement::~AMiniGameStatsHudElement() = default;

bool AMiniGameStatsHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("MiniGameStatsHUD"));
	SetPosition((GetScreenWidth() - GetWidth()) / 2 + AGUISystem::SCREEN_MARGIN_LEFT, AGUISystem::SCREEN_MARGIN_TOP);

	const TManagedPtr<TGUIInterface> gui = AGUISystem::GetGUISystem()->GetGUIInterface();
	TCStringPool* names = TSystem::GetCStringPool();
	m_pRedBlob = gui->FindTextureSection(names->Get("blob_red"));
	m_pBlueBlob = gui->FindTextureSection(names->Get("blob_blue"));

	const TGUIWidget& dialog = *GetWidget();
	m_pFuelIcon = dialog.FindNamedChild("FuelIcon");
	m_pFuelSlider = static_cast<PGUISliderBar*>(dialog.FindNamedChild("FuelSlider"));
	m_pFuelSlider->SetParameter(0, m_pBlueBlob);
	ShowFuel(false);
	m_pHealthIcon = dialog.FindNamedChild("HealthIcon");
	m_pHealthSlider = static_cast<PGUISliderBar*>(dialog.FindNamedChild("HealthSlider"));
	ShowHealth(false);
	m_pTargetPanel = dialog.FindNamedChild("TargetPanel");
	m_pTargetIcon = dialog.FindNamedChild("TargetCountIcon");
	m_pTargetCount = FindNumber(dialog, "TargetCount");
	ShowTargets(false);
	m_pVisitorPanel = dialog.FindNamedChild("VisitorPanel");
	m_pVisitorIcon = dialog.FindNamedChild("VisitorCountIcon");
	m_pVisitorCount = FindNumber(dialog, "VisitorCount");
	ShowVisitors(false);
	m_pItemPanel = dialog.FindNamedChild("ItemCountPanel");
	m_pItemIcon = dialog.FindNamedChild("ItemCountIcon");
	m_pItemCount = FindNumber(dialog, "ItemCount");
	m_pItemMaxCount = FindNumber(dialog, "ItemMaxCount");
	ShowItems(false);
	m_bRed = false;
	return true;
}

void AMiniGameStatsHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MINI_GAME) != 0);
}

void AMiniGameStatsHudElement::Imp_UpdateAesthetics(float deltaTime)
{
	if (m_bFuelLow)
	{
		m_fBlinkTime += deltaTime;
		BlinkFuel();
	}
	if (m_bLayoutNeeded)
	{
		GetWidget()->Pack();
		GetWidget()->Layout(-1, -1);
		m_bLayoutNeeded = false;
	}
}

void AMiniGameStatsHudElement::BlinkFuel()
{
	if (m_fBlinkTime <= m_fBlinkPeriod)
		return;
	m_fBlinkTime = 0.0f;
	m_pFuelSlider->SetParameter(0, m_bRed ? m_pBlueBlob : m_pRedBlob);
	m_bRed = !m_bRed;
}

// The others move into the place of a hidden part.
void AMiniGameStatsHudElement::ShowPart(TGUIWidget& part, bool isShown)
{
	part.SetState(TGUIWidget::STATE_VISIBLE, isShown);
	part.SetPlaceMode(isShown ? TGUIWidget::PLACE_MANAGED : TGUIWidget::PLACE_FIXED);
	m_bLayoutNeeded = true;
}

void AMiniGameStatsHudElement::ShowFuel(bool isShown)
{
	m_abShown[PART_FUEL] = isShown;
	ShowPart(*m_pFuelIcon, isShown);
	ShowPart(*m_pFuelSlider, isShown);
}

void AMiniGameStatsHudElement::SetFuel(float fuel, float capacity)
{
	float level = 1.0f;
	if (capacity >= 0.0f)
	{
		level = 0.0f;
		if (capacity >= TMath::FLOATEPSILON)
		{
			level = fuel / capacity;
			TMath::Clip(level, 0.0f, 1.0f);
		}
	}
	m_bFuelLow = level <= m_fLowFuel;
	if (!m_bFuelLow)
	{
		m_pFuelSlider->SetParameter(0, m_pBlueBlob);
		m_bRed = false;
	}
	m_pFuelSlider->SetCurrentValue(level);
}

void AMiniGameStatsHudElement::ShowHealth(bool isShown)
{
	m_abShown[PART_HEALTH] = isShown;
	ShowPart(*m_pHealthIcon, isShown);
	ShowPart(*m_pHealthSlider, isShown);
}

void AMiniGameStatsHudElement::SetHealth(float health)
{
	m_pHealthSlider->SetCurrentValue(health);
}

void AMiniGameStatsHudElement::ShowTargets(bool isShown)
{
	m_abShown[PART_TARGETS] = isShown;
	ShowPart(*m_pTargetPanel, isShown);
}

void AMiniGameStatsHudElement::SetNumTargets(int count)
{
	SetNumber(*m_pTargetCount, count);
}

void AMiniGameStatsHudElement::ShowVisitors(bool isShown)
{
	m_abShown[PART_VISITORS] = isShown;
	ShowPart(*m_pVisitorPanel, isShown);
}

void AMiniGameStatsHudElement::SetNumVisitors(int count)
{
	SetNumber(*m_pVisitorCount, count);
}

void AMiniGameStatsHudElement::ShowItems(bool isShown)
{
	m_abShown[PART_ITEMS] = isShown;
	ShowPart(*m_pItemPanel, isShown);
}

void AMiniGameStatsHudElement::SetItems(TGUITextureSection* icon, int count, int maximum)
{
	m_pItemIcon->SetParameter(0, icon);
	SetNumber(*m_pItemCount, count);
	SetNumber(*m_pItemMaxCount, maximum);
}
