#include "game/AFrontEndMainMenuState.h"

#include "game/AApplication.h"
#include "game/AFrontEndSplashState.h"
#include "game/AGUISystem.h"
#include "game/AMoviePlayer.h"
#include "game/AMusicManager.h"
#include "game/ARootTask.h"
#include "game/ASoundManager.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TWString.h"

using namespace Toshi;

namespace
{

constexpr int kText = 0;                 // the parameter of labels and buttons with their text
constexpr int kMenuTop = 152;            // on a screen of 480 lines
constexpr float kIdleLimit = 120.0f;     // seconds
constexpr const char* kVersion = "v 24"; // of the original game

} // namespace

TClass AFrontEndMainMenuState::m_sClass("AFrontEndMainMenuState", &AFrontEndDialogState::m_sClass, nullptr, nullptr,
                                        nullptr, nullptr, 0x10000);

AFrontEndMainMenuState::AFrontEndMainMenuState()
    : AFrontEndDialogState("FrontEndMainMenu"), m_pItemSelected(m_pDialog->FindNamedChild("ItemSelected"))
{
	SetAllowExit(false);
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
	siteB->SetState(TGUIWidget::STATE_ENABLED, 0u);
	auto* quit = static_cast<PGUIButton*>(m_pDialog->FindNamedChild("Quit"));
	m_pDialog->SetFocusNeighbour(quit, TGUIWidget::NEIGHBOUR_UP, m_pDialog->FindNamedChild("Missions"));
	m_oQuitListener.Connect(quit->GetActionEmitter(), this, OnQuitAction, 0);
}

void AFrontEndMainMenuState::OnRemoval()
{
	m_oQuitListener.Disconnect();
	AMoviePlayer* player = g_oTheApp.GetRootTask()->GetMoviePlayer();
	player->StopMovie();
	player->ShutdownMoviePlayer();
	AFrontEndDialogState::OnRemoval();
}

void AFrontEndMainMenuState::OnActivate()
{
	ASoundManager::Pause(true);
	AMusicManager* music = AMusicManager::GetInstance();
	if (music->GetCurrentTrack() != AMusic::MUSICID_FLYBY)
		music->PlayTrack(AMusic::MUSICID_FLYBY, 0, 0.25f, true);
	TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
	m_oFocusListener.Connect(screen->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	m_oRolloverListener.Connect(screen->GetRolloverEmitter(), this, OnRollover, 0);
	AFrontEndDialogState::OnActivate();
	ShowVersion();
}

void AFrontEndMainMenuState::OnDeactivate()
{
	ASoundManager::UnPause(true);
	m_oFocusListener.Disconnect();
	m_oRolloverListener.Disconnect();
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
	m_pVersion->SetState(TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE, 0u);
	m_pVersion->SetPosition(screen->GetWidth() - m_pVersion->GetWidth(), screen->GetHeight() - m_pVersion->GetHeight());
	screen->AddWidget(m_pVersion, false);
}

// The original also counts the virtual stick, so the intro never plays again while the game has the
// keyboard. We leave it out; the keys send their own events.
bool AFrontEndMainMenuState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	if (event->GetDoodad() != TInputDeviceKeyboard::VIRTUAL_STICK)
		m_fIdleTime = 0.0f;
	return AFrontEndDialogState::ProcessInput(event, map);
}

bool AFrontEndMainMenuState::OnUpdate(float deltaTime)
{
	m_fIdleTime += deltaTime;
	if (m_fIdleTime > kIdleLimit)
	{
		AMusicManager::GetInstance()->StopAllMusic(0.25f);
		// Deletes this state.
		GetParent()->TransferControl(new AFrontEndSplashState(AFrontEndSplashState::Step::Intro));
		return true;
	}
	AMoviePlayer* player = g_oTheApp.GetRootTask()->GetMoviePlayer();
	if (!player->IsMoviePlaying())
	{
		player->SetDoAudio(false);
		player->InitializeMoviePlayer();
		char movie[] = "JPGtloop";
		if (player->StartMovie(movie, true, nullptr, false))
			GetHUDState().ClearBackgroundPicture();
	}
	return AFrontEndDialogState::OnUpdate(deltaTime);
}

bool AFrontEndMainMenuState::IsMenuButton(const TGUIWidget* widget) const
{
	return widget != nullptr && widget->IsA(PGUIPushButton::m_sClass) && widget->IsDescendantOf(m_pDialog);
}

bool TSTDCALL AFrontEndMainMenuState::OnFocusChange(AFrontEndMainMenuState* state, TGUIScreen*,
                                                    TGUIFocusChangeEvent* event)
{
	if (state->IsMenuButton(event->m_pTo))
	{
		state->m_pItemSelected->SetParameter(kText, event->m_pTo->GetParameter(kText));
		state->m_pDialog->Layout(-1, -1);
		state->m_pDialog->Pack();
	}
	else
		state->m_pItemSelected->SetParameter(kText, TLString());
	return true;
}

bool TSTDCALL AFrontEndMainMenuState::OnRollover(AFrontEndMainMenuState* state, TGUIScreen*, TGUIRolloverEvent* event)
{
	if (state->IsMenuButton(event->m_pTo))
		event->m_pTo->RequestFocus();
	return true;
}

// TODO(#53): the original asks first (AMessagePopupState).
bool TSTDCALL AFrontEndMainMenuState::OnQuitAction(AFrontEndMainMenuState*, PGUIButton*, TGUIActionEvent*)
{
	g_oTheApp.Destroy();
	return true;
}
