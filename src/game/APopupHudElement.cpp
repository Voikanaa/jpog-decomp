#include "game/APopupHudElement.h"

#include "game/AGUISystem.h"
#include "game/ALocale.h"
#include "game/ASoundManager.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCString.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_POPUPS = 1;
constexpr int MARGIN_TOP = 0x28;

} // namespace

TClass APopupHudElement::m_sClass("APopupHudElement", &AWidgetHudElement::m_sClass, CreateObject, CreateObjectInPlace,
                                  InitialiseStatic, DeinitialiseStatic, 0x10000);

APopupHudElement::APopupHudElement() : APopupHudElement("DefaultPopupHUD", ASound::SFX_NONE)
{
}

APopupHudElement::APopupHudElement(const char* dialog, ASound::SFXID sound) : m_szDialog(dialog), m_eSound(sound)
{
}

APopupHudElement::~APopupHudElement() = default;

TClass& APopupHudElement::GetClass() const
{
	return m_sClass;
}

bool APopupHudElement::Init()
{
	const bool isReady = AWidgetHudElement::Init();
	LoadWidget(TCString(m_szDialog));
	SetPosition(GetScreenWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - GetWidth(),
	            AGUISystem::SCREEN_MARGIN_TOP + MARGIN_TOP);
	SetVisible(false);
	return isReady;
}

void APopupHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_POPUPS) != 0);
}

void APopupHudElement::ForceStopTrigger()
{
	m_fTimeLeft = 0.0f;
	Imp_Update(0.0f);
}

void APopupHudElement::Imp_Update(float deltaTime)
{
	if (!IsVisible())
		return;
	m_fTimeLeft -= deltaTime;
	if (!(m_fTimeLeft > 0.0f))
		OnEndTrigger();
}

void APopupHudElement::OnTrigger(float seconds)
{
	SetVisible(true);
	m_fTimeLeft = seconds;
	if (m_eSound != ASound::SFX_NONE)
		ASoundManager::GetInstance()->PlaySound(m_eSound, 0, 1.0f);
}

void APopupHudElement::OnEndTrigger()
{
	SetVisible(false);
}

bool APopupHudElement::SetDefaultPopupFace(const TPCString& textureSection)
{
	TGUIWidget* face = GetWidget()->FindNamedChild("PopupFace");
	face->SetParameter(0, AGUISystem::GetGUISystem()->GetGUIInterface()->FindTextureSection(textureSection));
	return true;
}

bool APopupHudElement::SetDefaultPopupLabel(int text)
{
	TGUIWidget* widget = GetWidget();
	widget->FindNamedChild("PopupLabel")->SetParameter(0, ALocale::FormatTags(text));
	widget->Layout(-1, -1);
	widget->Pack();
	return true;
}

TObject* TSTDCALL APopupHudElement::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL APopupHudElement::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TSTDCALL APopupHudElement::InitialiseStatic()
{
}

void TSTDCALL APopupHudElement::DeinitialiseStatic()
{
}
