#include "game/AMiniGameModeHudElement.h"

#include "game/AGUISystem.h"
#include "game/AInputMap.h"
#include "game/WidgetText.h"
#include "pguicore/PGUIGridLayout.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MINI_GAME = 0x20000;
constexpr float SHOW_TIME = 7.0f;

// Of the pictures.
constexpr int PARAMETER_ICON = 1;

} // namespace

JPOG_DEFINE_CLASS(AMiniGameModeHudElement, AWidgetHudElement)

AMiniGameModeHudElement::AMiniGameModeHudElement() = default;

AMiniGameModeHudElement::~AMiniGameModeHudElement() = default;

bool AMiniGameModeHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("MiniGameModeHUD"));
	TGUIWidget& widget = *GetWidget();
	SetPosition((GetScreenWidth() - GetWidth()) / 2 + AGUISystem::SCREEN_MARGIN_LEFT,
	            GetScreenHeight() - AGUISystem::SCREEN_MARGIN_BOTTOM - 2 * GetHeight());
	m_pAllPanel = widget.FindNamedChild("AvailModePanel");
	m_pCurrentPanel = widget.FindNamedChild("CurrModePanel");
	m_pName = widget.FindNamedChild("ModeName");
	jpog::GiveText(*m_pName);
	for (const char* name : {"Panel_XBoxLeft", "Panel_XBoxRight", "Panel_Ps2Left", "Panel_Ps2Right"})
		SetHidden(*widget.FindNamedChild(name), true);
	m_pCurrentKey = widget.FindNamedChild("CurrModeBindKey");
	m_pCurrentIcon = widget.FindNamedChild("CurrModeIcon");
	SetHidden(*m_pCurrentKey, true);
	SetHidden(*m_pCurrentIcon, true);
	for (int i = 0; i < MAX_MODES; ++i)
	{
		m_apIcons[i] = jpog::FindNumberedChild(widget, "Mode%d", i + 1);
		m_apIcons[i]->SetState(TGUIWidget::STATE_VISIBLE, false);
		m_apIcons[i]->SetState(TGUIWidget::STATE_ENABLED, false);
		m_apIcons[i]->SetState(TGUIWidget::STATE_FOCUSED, false);
		m_apKeys[i] = jpog::FindNumberedChild(widget, "BindKey%d", i + 1);
		jpog::GiveText(*m_apKeys[i]);
	}
	widget.Layout(-1, -1);
	widget.Pack();
	return true;
}

void AMiniGameModeHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MINI_GAME) != 0);
}

void AMiniGameModeHudElement::AddMode(int mode, const TLString& name, TGUITextureSection* icon, bool isEnabled,
                                      AGUICommands::eSimJPCommandEnum command)
{
	Mode& added = m_aModes[m_iCount];
	added.m_iMode = mode;
	added.m_bUsed = true;
	added.m_sName = name;
	added.m_pIcon = icon;
	added.m_bEnabled = isEnabled;
	added.m_eCommand = command;
	++m_iCount;
	m_bChanged = true;
}

void AMiniGameModeHudElement::SetModeEnabled(int mode, bool isEnabled)
{
	const int index = FindMode(mode);
	if (index < 0)
		return;
	m_aModes[index].m_bEnabled = isEnabled;
	m_bChanged = true;
}

void AMiniGameModeHudElement::SetCurrentMode(int mode)
{
	const int index = FindMode(mode);
	if (index == m_iCurrent)
		return;
	m_iCurrent = index;
	ShowAllModes(-1.0f);
}

void AMiniGameModeHudElement::ShowAllModes(float seconds)
{
	m_fTime = seconds >= 0.0f ? seconds : SHOW_TIME;
}

void AMiniGameModeHudElement::ShowCurrentMode()
{
	m_fTime = -1.0f;
	m_bChanged = true;
}

void AMiniGameModeHudElement::Imp_UpdateAesthetics(float deltaTime)
{
	if (m_fTime > 0.0f)
	{
		m_fTime -= deltaTime;
		if (m_fTime < 0.0f)
			m_bChanged = true;
	}
	if (m_bChanged)
		Refresh();
	AWidgetHudElement::Imp_UpdateAesthetics(deltaTime);
}

int AMiniGameModeHudElement::FindMode(int mode) const
{
	for (int i = 0; i < m_iCount; ++i)
		if (m_aModes[i].m_iMode == mode)
			return i;
	return -1;
}

bool AMiniGameModeHudElement::IsShown(int index) const
{
	return index != -1 && m_aModes[index].m_bUsed && m_aModes[index].m_bEnabled;
}

// Hidden widgets don't take any space.
void AMiniGameModeHudElement::SetHidden(TGUIWidget& widget, bool isHidden)
{
	widget.SetState(TGUIWidget::STATE_VISIBLE, !isHidden);
	widget.SetPlaceMode(isHidden ? TGUIWidget::PLACE_FIXED : TGUIWidget::PLACE_MANAGED);
	m_bChanged = true;
}

void AMiniGameModeHudElement::ShowMode(TGUIWidget& icon, TGUIWidget& key, int index)
{
	const bool isShown = IsShown(index);
	SetHidden(icon, !isShown);
	if (isShown)
	{
		const Mode& mode = m_aModes[index];
		icon.SetState(TGUIWidget::STATE_ENABLED, mode.m_bEnabled);
		icon.SetParameter(PARAMETER_ICON, mode.m_pIcon);
		icon.SetState(TGUIWidget::STATE_FOCUSED, index == m_iCurrent);
		key.SetParameter(0, AInputMap::GetInputMap()->GetMappedName(mode.m_eCommand));
	}
	SetHidden(key, !isShown);
}

// Quirk `mode-changed`: what this hides and shows counts as a change, so it is done in each frame.
void AMiniGameModeHudElement::Refresh()
{
	m_bChanged = false;
	const bool areAllShown = AreAllModesShown();
	SetHidden(*m_pAllPanel, !areAllShown);
	SetHidden(*m_pCurrentPanel, areAllShown);
	m_pName->SetState(TGUIWidget::STATE_VISIBLE, areAllShown);
	if (areAllShown)
	{
		int count = 0;
		for (int i = 0; i < m_iCount; ++i)
		{
			ShowMode(*m_apIcons[i], *m_apKeys[i], i);
			count += IsShown(i) ? 1 : 0;
		}
		static_cast<PGUIGridLayout*>(m_pAllPanel->GetLayoutManager())->SetNumCols(count);
	}
	else
	{
		ShowMode(*m_pCurrentIcon, *m_pCurrentKey, m_iCurrent);
	}
	m_pName->SetParameter(0, m_iCurrent != -1 ? m_aModes[m_iCurrent].m_sName
	                                          : TSystem::GetLocale()->GetVolatile(TWString("")));
	GetWidget()->Layout(-1, -1);
	GetWidget()->Pack();
}
