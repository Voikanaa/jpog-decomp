#include "game/AFrontEndMainMenuState.h"

#include "game/AAnimationSystem.h"
#include "game/ADinopediaState.h"
#include "game/AFrontEndNewGameState.h"
#include "game/AFrontEndOptionsState.h"
#include "game/AFrontEndScenarioState.h"
#include "game/AFrontEndSplashState.h"
#include "game/AGUISystem.h"
#include "game/AGameController.h"
#include "game/ALoadSaveState.h"
#include "game/AMissionController.h"
#include "game/AModelRepos.h"
#include "game/AMoviePlayer.h"
#include "game/AMusicManager.h"
#include "game/AParticleSystem.h"
#include "game/ASoundManager.h"
#include "game/AVersion.h"
#include "game/AWindowsOptionsDialog.h"
#include "game/ParkState.h"
#include "game/PushButtonListener.h"
#include "game/RenderLink.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPushButton.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::AMoviePlayer;
using Toshi::TClass;
using Toshi::TGUIScreen;
using Toshi::TGUIWidget;
using Toshi::TInputDeviceController;
using Toshi::TInputInterface;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AFrontEndMainMenuState, AFrontEndDialogState)

namespace
{

constexpr unsigned int MODE_LOAD = 5; // of ALoadSaveState
constexpr int TEXT_QUIT_HEADING = 0x100A;
constexpr int TEXT_QUIT_QUESTION = 0x105E;
constexpr float QUESTION_TIME = 60.0f; // unused, as the question waits
constexpr float MUSIC_FADE = 0.25f;
constexpr int BUTTON_PARAMETERS = 2; // of a button of the menu, first its text

bool IsStick(int doodad)
{
	return doodad == TInputDeviceController::STICK_LEFT || doodad == TInputDeviceController::STICK_RIGHT ||
	       doodad == TInputDeviceController::STICK_DPAD;
}

// Before another state takes over.
void HideMovie()
{
	if (AMoviePlayer* player = jpog::GetMoviePlayer())
	{
		player->RenderMovie(false);
		player->StopMovie();
	}
}

} // namespace

const char* const AFrontEndMainMenuState::m_szOpenGateMovieName = "JPGtopen";

AFrontEndMainMenuState::AFrontEndMainMenuState()
    : AFrontEndDialogState("FrontEndMainMenu"), m_pItemSelected(m_pDialog->FindNamedChild("ItemSelected"))
{
	SetAllowExit(false);
	m_pItemSelected->SetParameter(0, TLString());
}

AFrontEndMainMenuState::~AFrontEndMainMenuState() = default;

// Quirk `menu-idle-stick`: a stick only counts when it is pushed to the right or down. The keyboard has a virtual stick
// that isn't one of these, so its events always count, and the time never runs out while the game has the keyboard.
bool AFrontEndMainMenuState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	bool isUsed = !IsStick(event->GetDoodad());
	for (int axis = 0; !isUsed && axis < event->GetAxisCount(); ++axis)
		isUsed = event->GetMagnitudeFloat(axis) > 0.0f;
	if (isUsed)
		m_fIdleTime = 0.0f;
	return ARootState::ProcessInput(event, map);
}

void AFrontEndMainMenuState::StartBackgroundMovie(AMoviePlayer& player)
{
	player.SetDoAudio(false);
	char movie[] = "JPGtloop";
	player.StartMovie(movie, true, nullptr, false);
	GetHUDState().ClearBackgroundPicture();
}

bool AFrontEndMainMenuState::OnUpdate(float deltaTime)
{
	if (m_bIsQuestionOpen)
		return true;
	AMoviePlayer* player = jpog::GetMoviePlayer();
	if (player != nullptr && !jpog::HasGameController())
	{
		if (!m_bIsMovieInitialized)
		{
			player->InitializeMoviePlayer();
			m_bIsMovieInitialized = true;
		}
		if (!player->IsMoviePlaying())
			StartBackgroundMovie(*player);
	}
	const float idleTime = m_fIdleTime + deltaTime;
	if (idleTime <= m_fIdleLimit)
	{
		m_fIdleTime = idleTime;
		return AFrontEndDialogState::OnUpdate(deltaTime);
	}
	m_fIdleTime = 0.0f;
	jpog::UseController(nullptr);
	if (player != nullptr)
		player->StopMovie();
	AMusicManager::GetInstance()->StopAllMusic(MUSIC_FADE);
	// Quirk `menu-idle-deleted`: deletes this state; the original still calls its OnUpdate, which does nothing.
	GetParent()->TransferControl(new AFrontEndSplashState(false, 120.0f));
	return true;
}

void AFrontEndMainMenuState::OnInsertion()
{
	m_bIsMovieInitialized = false;
	AFrontEndDialogState::OnInsertion();
	const TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
	m_pDialog->SetPosition((screen->GetWidth() - m_pDialog->GetWidth()) / 2,
	                       static_cast<int>(static_cast<float>(screen->GetHeight()) / 480.0f * 152.0f));
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
	jpog::ListenToPushButton(m_oNewGameListener, *m_pDialog, "NewGame", this, OnNewGameAction);
	jpog::ListenToPushButton(m_oExercisesListener, *m_pDialog, "Exercises", this, OnExercisesAction);
	jpog::ListenToPushButton(m_oMissionsListener, *m_pDialog, "Missions", this, OnMissionsAction);
	jpog::ListenToPushButton(m_oLoadGameListener, *m_pDialog, "LoadGame", this, OnLoadGameAction);
	jpog::ListenToPushButton(m_oOptionsListener, *m_pDialog, "Options", this, OnOptionsAction);
	jpog::ListenToPushButton(m_oSiteBListener, *m_pDialog, "SiteB", this, OnSiteBAction);
	jpog::ListenToPushButton(m_oDinopediaListener, *m_pDialog, "Dinopedia", this, OnDinopediaAction);
	jpog::ListenToPushButton(m_oQuitListener, *m_pDialog, "Quit", this, OnQuitAction);
	GetHUDState().SetBackgroundMatLib("Data/Matlibs/bkg_fe_menu.tml");

	// Site B opens with the last mission.
	TGUIWidget* siteB = m_pDialog->FindNamedChild("SiteB");
	TGUIWidget* missions = m_pDialog->FindNamedChild("Missions");
	TGUIWidget* quit = m_pDialog->FindNamedChild("Quit");
	const AMissionController& controller = *AMissionController::GetInstance();
	const bool isOpen = controller.IsMissionOpen(controller.GetNumMissions() - 1);
	siteB->SetState(TGUIWidget::STATE_ENABLED, isOpen);
	m_pDialog->SetFocusNeighbour(quit, TGUIWidget::NEIGHBOUR_UP, isOpen ? siteB : missions);
	if (isOpen)
		m_pDialog->SetFocusNeighbour(siteB, TGUIWidget::NEIGHBOUR_DOWN, quit);
}

void AFrontEndMainMenuState::OnRemoval()
{
	for (ButtonListener* listener :
	     {&m_oNewGameListener, &m_oExercisesListener, &m_oMissionsListener, &m_oLoadGameListener, &m_oOptionsListener,
	      &m_oSiteBListener, &m_oDinopediaListener, &m_oQuitListener})
		listener->Disconnect();
	m_bIsMovieInitialized = true;
	if (AMoviePlayer* player = jpog::GetMoviePlayer())
		player->ShutdownMoviePlayer();
	AFrontEndDialogState::OnRemoval();
}

void AFrontEndMainMenuState::OnActivate()
{
	ASoundManager::Pause(false);
	AMoviePlayer* player = jpog::GetMoviePlayer();
	if (player != nullptr && !player->IsMoviePlaying() && player->IsInitialized())
		StartBackgroundMovie(*player);
	AMusicManager* music = AMusicManager::GetInstance();
	if (music->GetCurrentTrack() != AMusic::MUSICID_FLYBY)
		music->PlayTrack(AMusic::MUSICID_FLYBY, 0, MUSIC_FADE, true);
	TGUIScreen* screen = m_pDialog->GetScreen();
	m_oRolloverListener.Connect(screen->GetRolloverEmitter(), this, OnRollover, 0);
	m_oFocusListener.Connect(screen->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	AFrontEndDialogState::OnActivate();
	ShowVersion();
	m_fIdleTime = 0.0f;
}

// In the bottom right corner. Quirk `menu-version-hidden`: it is hidden, so nobody sees the version.
void AFrontEndMainMenuState::ShowVersion()
{
	AGUISystem* system = AGUISystem::GetGUISystem();
	TGUIScreen* screen = system->GetScreen();
	m_pVersion = system->GetSkuDialog("VersionHUD");
	m_pVersion->FindNamedChild("Message")->SetParameter(
	    0, TSystem::GetLocale()->GetTemporary(Toshi::TWString(AVersion::GetVersionString())));
	m_pVersion->Layout(-1, -1);
	m_pVersion->Pack();
	m_pVersion->SetState(TGUIWidget::STATE_ENABLED, 0u);
	m_pVersion->SetState(TGUIWidget::STATE_VISIBLE, 0u);
	m_pVersion->SetPosition(screen->GetWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - m_pVersion->GetWidth(),
	                        screen->GetHeight() - AGUISystem::SCREEN_MARGIN_BOTTOM - m_pVersion->GetHeight());
	screen->AddWidget(m_pVersion, false);
}

void AFrontEndMainMenuState::OnDeactivate()
{
	ASoundManager::UnPause(false);
	m_oRolloverListener.Disconnect();
	m_oFocusListener.Disconnect();
	AGUISystem::GetGUISystem()->GetScreen()->RemoveWidget(m_pVersion);
	AFrontEndDialogState::OnDeactivate();
}

bool TSTDCALL AFrontEndMainMenuState::OnNewGameAction(AFrontEndMainMenuState*, PGUIPushButton*, Toshi::TGUIActionEvent*)
{
	AMusicManager::GetInstance()->StopAllMusic(MUSIC_FADE);
	jpog::GetParticleSystem()->CreateModels();
	HideMovie();
	AGameController::PlayMovieExplicit(m_szOpenGateMovieName, new AFrontEndNewGameState(false));
	return true;
}

bool TSTDCALL AFrontEndMainMenuState::OnExercisesAction(AFrontEndMainMenuState*, PGUIPushButton*,
                                                        Toshi::TGUIActionEvent*)
{
	HideMovie();
	AFrontEndScenarioState::SetMissionMode(false);
	AGameController::PlayMovieExplicit(m_szOpenGateMovieName, new AFrontEndScenarioState());
	return true;
}

bool TSTDCALL AFrontEndMainMenuState::OnMissionsAction(AFrontEndMainMenuState*, PGUIPushButton*,
                                                       Toshi::TGUIActionEvent*)
{
	HideMovie();
	AFrontEndScenarioState::SetMissionMode(true);
	AGameController::PlayMovieExplicit(m_szOpenGateMovieName, new AFrontEndScenarioState());
	return true;
}

bool TSTDCALL AFrontEndMainMenuState::OnLoadGameAction(AFrontEndMainMenuState* state, PGUIPushButton*,
                                                       Toshi::TGUIActionEvent*)
{
	HideMovie();
	state->TransferControl(ALoadSaveState::CreateState(MODE_LOAD));
	return true;
}

// The movie goes on, out of sight.
bool TSTDCALL AFrontEndMainMenuState::OnOptionsAction(AFrontEndMainMenuState* state, PGUIPushButton*,
                                                      Toshi::TGUIActionEvent*)
{
	if (AMoviePlayer* player = jpog::GetMoviePlayer())
		player->RenderMovie(false);
	state->TransferControl(new AFrontEndOptionsState(&AWindowsOptionsDialog::m_sClass));
	return true;
}

// Quirk `menu-site-b-particles`: without the models of the particles, which a new game without Site B creates here.
bool TSTDCALL AFrontEndMainMenuState::OnSiteBAction(AFrontEndMainMenuState*, PGUIPushButton*, Toshi::TGUIActionEvent*)
{
	AMusicManager::GetInstance()->StopAllMusic(MUSIC_FADE);
	HideMovie();
	AGameController::PlayMovieExplicit(m_szOpenGateMovieName, new AFrontEndNewGameState(true));
	return true;
}

bool TSTDCALL AFrontEndMainMenuState::OnDinopediaAction(AFrontEndMainMenuState* state, PGUIPushButton*,
                                                        Toshi::TGUIActionEvent*)
{
	HideMovie();
	state->TransferControl(new ADinopediaState());
	return true;
}

bool TSTDCALL AFrontEndMainMenuState::OnQuitAction(AFrontEndMainMenuState* state, PGUIPushButton*,
                                                   Toshi::TGUIActionEvent*)
{
	Toshi::TLocale* locale = TSystem::GetLocale();
	auto* popup =
	    new AMessagePopupState(locale->Get(TEXT_QUIT_HEADING), locale->Get(TEXT_QUIT_QUESTION),
	                           AGUICommands::COMMAND_NO, false, AGUICommands::COMMAND_YES, AGUICommands::COMMAND_NO,
	                           AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, QUESTION_TIME);
	state->m_oResponseListener.Connect(&popup->GetResponseEmitter(), state, OnQuitResponse, 0);
	state->m_bIsQuestionOpen = true;
	state->TransferControl(popup);
	return true;
}

bool TSTDCALL AFrontEndMainMenuState::OnQuitResponse(AFrontEndMainMenuState* state, AMessagePopupState* popup,
                                                     AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand != AGUICommands::COMMAND_YES)
	{
		popup->RemoveSelf();
		state->m_bIsQuestionOpen = false;
		return false;
	}
	if (AMoviePlayer* player = jpog::GetMoviePlayer())
	{
		player->StopMovie();
		player->ShutdownMoviePlayer();
	}
	jpog::GetParticleSystem()->DestroyModels();
	jpog::GetAnimationSystem()->GetModelRepos()->UnloadAllModels();
	state->RemoveChild();
	jpog::QuitGame();
	return false;
}

// Quirk `menu-null-widget`: the original doesn't expect null, which is what the event has when the pointer or the focus
// leaves all widgets.
bool AFrontEndMainMenuState::IsMenuButton(const TGUIWidget* widget) const
{
	if (widget == nullptr || !widget->IsA(PGUIPushButton::m_sClass))
		return false;
	const Toshi::TGUIStyle* style = widget->GetStyle();
	return style != nullptr && style->GetParameterCount() == BUTTON_PARAMETERS &&
	       style->GetParameterInfo(0)->GetType() == PPropertyValue::TYPE_TLSTRING && widget->IsDescendantOf(m_pDialog);
}

bool TSTDCALL AFrontEndMainMenuState::OnRollover(AFrontEndMainMenuState* state, TGUIScreen*,
                                                 Toshi::TGUIRolloverEvent* event)
{
	if (state->IsMenuButton(event->m_pTo))
		event->m_pTo->RequestFocus();
	return true;
}

bool TSTDCALL AFrontEndMainMenuState::OnFocusChange(AFrontEndMainMenuState* state, TGUIScreen*,
                                                    Toshi::TGUIFocusChangeEvent* event)
{
	if (!state->IsMenuButton(event->m_pTo))
	{
		state->m_pItemSelected->SetParameter(0, TLString());
		return true;
	}
	state->m_pItemSelected->SetParameter(0, event->m_pTo->GetParameter(0));
	state->m_pDialog->Layout(-1, -1);
	state->m_pDialog->Pack();
	return true;
}
