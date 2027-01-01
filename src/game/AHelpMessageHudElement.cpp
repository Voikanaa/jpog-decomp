#include "game/AHelpMessageHudElement.h"

#include "game/AGUISystem.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"

#include <new>

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MESSAGE = 2;
constexpr unsigned int COMPONENT_NEIGHBOUR = 0x40;
constexpr int MARGIN_BOTTOM = 12;
constexpr int MARGIN_RIGHT = 8;

} // namespace

TClass AHelpMessageHudElement::m_sClass("AHelpMessageHudElement", &AWidgetHudElement::m_sClass, CreateObject,
                                        CreateObjectInPlace, nullptr, nullptr, 0x10000);

AHelpMessageHudElement::~AHelpMessageHudElement() = default;

TClass& AHelpMessageHudElement::GetClass() const
{
	return m_sClass;
}

bool AHelpMessageHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("MessageHUD"));
	m_pMessage = GetWidget()->FindNamedChild("Message");
	m_pMessage->SetParameter(0, TLString());
	SetVisible(false);
	return true;
}

// Quirk `help-width`: the neighbour that the original looks for is this element itself, so the width becomes 0 then.
void AHelpMessageHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MESSAGE) != 0);
	if (m_pNeighbour == nullptr)
		m_pNeighbour = AGUISystem::GetGUISystem()->FindHudElement(&m_sClass);
	TGUIWidget* widget = GetWidget();
	if ((components & COMPONENT_NEIGHBOUR) != 0)
	{
		int x = 0;
		int y = 0;
		m_pNeighbour->GetPosition(x, y);
		widget->SetWidth(x - widget->GetXPos());
	}
	else
		widget->SetWidth(GetScreenWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - widget->GetXPos() - MARGIN_RIGHT);
}

void AHelpMessageHudElement::SetText(const TLString& text)
{
	m_pMessage->SetParameter(0, text);
	TGUIWidget* widget = GetWidget();
	widget->Layout(-1, -1);
	widget->Pack();
	widget->SetPosition(widget->GetXPos(),
	                    GetScreenHeight() - widget->GetHeight() - MARGIN_BOTTOM - AGUISystem::SCREEN_MARGIN_BOTTOM);
	SetVisible(!text.GetLocalisedString().IsEmpty());
}

TObject* TSTDCALL AHelpMessageHudElement::CreateObject()
{
	return new AHelpMessageHudElement();
}

TObject* TSTDCALL AHelpMessageHudElement::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AHelpMessageHudElement();
}
