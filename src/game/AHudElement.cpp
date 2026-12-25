#include "game/AHudElement.h"

#include "game/AGUISystem.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/strings/TCString.h"

using namespace Toshi;

TClass AHudElement::m_sClass("AHudElement", &TObject::m_sClass, nullptr, nullptr, nullptr, nullptr, 0x10000);

TClass& AHudElement::GetClass() const
{
	return m_sClass;
}

bool AHudElement::Init()
{
	return true;
}

void AHudElement::SetVisible(bool isVisible)
{
	const bool wasShown = IsShown();
	m_bVisible = isVisible;
	if (IsShown() != wasShown)
		OnChangeVisibility(IsShown());
}

void AHudElement::SetEnabled(bool isEnabled)
{
	const bool wasShown = IsShown();
	m_bEnabled = isEnabled;
	if (IsShown() != wasShown)
		OnChangeVisibility(IsShown());
}

void AHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents)
{
}

void AHudElement::Update(float deltaTime)
{
	Imp_Update(deltaTime);
	if (IsShown())
		Imp_UpdateAesthetics(deltaTime);
}

void AHudElement::Imp_Update(float)
{
}

void AHudElement::Imp_UpdateAesthetics(float)
{
}

TClass AWidgetHudElement::m_sClass("AWidgetHudElement", &AHudElement::m_sClass, nullptr, nullptr, nullptr, nullptr,
                                   0x10000);

AWidgetHudElement::~AWidgetHudElement()
{
	ReleaseWidget();
}

TClass& AWidgetHudElement::GetClass() const
{
	return m_sClass;
}

int AWidgetHudElement::GetWidth() const
{
	return m_pWidget->GetWidth();
}

int AWidgetHudElement::GetHeight() const
{
	return m_pWidget->GetHeight();
}

void AWidgetHudElement::GetPosition(int& x, int& y) const
{
	x = m_pWidget->GetXPos();
	y = m_pWidget->GetYPos();
}

void AWidgetHudElement::GetBBox(TGUIRectangle& rectangle) const
{
	rectangle.iX = m_pWidget->GetXPos();
	rectangle.iY = m_pWidget->GetYPos();
	rectangle.iWidth = m_pWidget->GetWidth();
	rectangle.iHeight = m_pWidget->GetHeight();
}

void AWidgetHudElement::SetPosition(int x, int y)
{
	m_pWidget->SetPosition(x, y);
}

void AWidgetHudElement::SetSize(int width, int height)
{
	m_pWidget->SetFixedSize(width, height);
}

void AWidgetHudElement::OnChangeVisibility(bool isShown)
{
	m_pWidget->SetState(TGUIWidget::STATE_VISIBLE, isShown);
}

void AWidgetHudElement::EnableInput(bool isEnabled)
{
	m_pWidget->SetState(TGUIWidget::STATE_ENABLED, isEnabled);
}

void AWidgetHudElement::LoadWidget(const TCString& name)
{
	TGUIWidget* widget = AGUISystem::GetGUISystem()->GetSkuDialog(name.GetString(0))->Clone();
	widget->Layout(-1, -1);
	widget->Pack();
	widget->SetState(TGUIWidget::STATE_ENABLED, false);
	SetWidget(widget, true);
	m_pWidget->SetState(TGUIWidget::STATE_VISIBLE, false);
}

void AWidgetHudElement::SetWidget(TGUIWidget* widget, bool isOwner)
{
	if (widget == m_pWidget)
		return;
	ReleaseWidget();
	m_pWidget = widget;
	if (widget->GetParentWidget() == nullptr)
		AGUISystem::GetGUISystem()->GetScreen()->AddWidget(widget, false);
	m_bOwner = isOwner;
}

void AWidgetHudElement::ReleaseWidget()
{
	if (m_pWidget == nullptr)
		return;
	AGUISystem::GetGUISystem()->GetScreen()->RemoveWidget(m_pWidget);
	if (m_bOwner)
		m_pWidget->Delete();
	else
		m_pWidget->InvalidateComponentCache(true);
	m_pWidget = nullptr;
}

int AWidgetHudElement::GetScreenWidth()
{
	return AGUISystem::GetGUISystem()->GetScreen()->GetWidth();
}

int AWidgetHudElement::GetScreenHeight()
{
	return AGUISystem::GetGUISystem()->GetScreen()->GetHeight();
}
