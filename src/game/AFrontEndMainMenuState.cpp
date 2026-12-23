#include "game/AFrontEndMainMenuState.h"

#include "game/AApplication.h"
#include "game/AGUISystem.h"
#include "game/AMoviePlayer.h"
#include "game/AMusicManager.h"
#include "game/ARootTask.h"
#include "game/ASoundManager.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPushButton.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TWString.h"

using namespace Toshi;

namespace
{

constexpr int kText = 0;                 // the parameter of labels and buttons with their text
constexpr int kMenuTop = 152;            // on a screen of 480 lines
constexpr int kMenuMusic = 28;           // the number of "Flyby" in Music.ini
constexpr const char* kVersion = "v 24"; // of the original game

} // namespace

TClass AFrontEndMainMenuState::m_sClass("AFrontEndMainMenuState", &AFrontEndDialogState::m_sClass, nullptr, nullptr,
                                        nullptr, nullptr, 0x10000);

AFrontEndMainMenuState::AFrontEndMainMenuState()
    : AFrontEndDialogState("FrontEndMainMenu"), m_pItemSelected(m_pDialog->FindNamedChild("ItemSelected"))
{
	m_pItemSelected->SetParameter(kText, TLString());
}

TClass& AFrontEndMainMenuState::GetClass() const
{
	return m_sClass;
}

void AFrontEndMainMenuState::OnInsertion()
{
	AFrontEndDialogState::OnInsertion();
	const TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
	m_pDialog->SetPosition((screen->GetWidth() - m_pDialog->GetWidth()) / 2, screen->GetHeight() * kMenuTop / 480);
	GetHUDState().SetBackgroundMatLib("Data/Matlibs/bkg_fe_menu.tml");
	// Site B opens after the last mission; there are no missions yet (#21).
	TGUIWidget* siteB = m_pDialog->FindNamedChild("SiteB");
	siteB->SetState(TGUIWidget::STATE_ENABLED, 0);
	m_pDialog->SetFocusNeighbour(m_pDialog->FindNamedChild("Quit"), TGUIWidget::NEIGHBOUR_UP,
	                             m_pDialog->FindNamedChild("Missions"));
}

void AFrontEndMainMenuState::OnRemoval()
{
	g_oTheApp.GetRootTask()->GetMoviePlayer()->ShutdownMoviePlayer();
	AFrontEndDialogState::OnRemoval();
}

void AFrontEndMainMenuState::OnActivate()
{
	ASoundManager::Pause();
	AMusicManager* music = AMusicManager::GetInstance();
	if (music->GetCurrentTrack() != kMenuMusic)
		music->PlayTrack(kMenuMusic, AMusicManager::FADE_LENGTH);
	m_oFocusListener.Connect(AGUISystem::GetGUISystem()->GetScreen()->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	AFrontEndDialogState::OnActivate();
	ShowVersion();
}

void AFrontEndMainMenuState::OnDeactivate()
{
	ASoundManager::UnPause();
	m_oFocusListener.Disconnect();
	AGUISystem::GetGUISystem()->GetScreen()->RemoveWidget(m_pVersion);
	AFrontEndDialogState::OnDeactivate();
}

// In the bottom right corner. The original hides it.
void AFrontEndMainMenuState::ShowVersion()
{
	TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
	m_pVersion = AGUISystem::GetGUISystem()->GetSkuDialog("VersionHUD");
	m_pVersion->FindNamedChild("Message")->SetParameter(kText, TWString(kVersion));
	m_pVersion->Layout(-1, -1);
	m_pVersion->Pack();
	m_pVersion->SetState(TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE, 0);
	m_pVersion->SetPosition(screen->GetWidth() - m_pVersion->GetWidth(), screen->GetHeight() - m_pVersion->GetHeight());
	screen->AddWidget(m_pVersion, false);
}

bool AFrontEndMainMenuState::OnUpdate(float deltaTime)
{
	AMoviePlayer* player = g_oTheApp.GetRootTask()->GetMoviePlayer();
	if (!player->IsMoviePlaying())
	{
		player->SetDoAudio(false);
		if (player->StartMovie("JPGtloop", true))
			GetHUDState().ClearBackgroundPicture();
	}
	return AFrontEndDialogState::OnUpdate(deltaTime);
}

bool TSTDCALL AFrontEndMainMenuState::OnFocusChange(AFrontEndMainMenuState* state, TGUIScreen*,
                                                    TGUIFocusChangeEvent* event)
{
	const TGUIWidget* widget = event->m_pTo;
	if (widget != nullptr && widget->IsA(PGUIPushButton::m_sClass) && widget->IsDescendantOf(state->m_pDialog))
	{
		state->m_pItemSelected->SetParameter(kText, widget->GetParameter(kText));
		state->m_pDialog->Layout(-1, -1);
		state->m_pDialog->Pack();
	}
	else
		state->m_pItemSelected->SetParameter(kText, TLString());
	return true;
}
